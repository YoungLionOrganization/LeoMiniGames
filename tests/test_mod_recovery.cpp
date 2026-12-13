// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/ModManager.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>

static QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) qFatal("cannot read test file");
    return file.readAll();
}

static void writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) qFatal("cannot seed test file");
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationVersion("0.7.3");
    const auto args = app.arguments();
    if (argc < 2) return 1;
    const QString id = "modern_v07_fixture";
    const QString legacy = "legacy_v06_services";
    if (argc == 4) {
        AppPaths paths(args[2], args[2] + "/cache");
        SettingsManager settings(args[2] + "/settings.ini");
        FakeNetwork network;
        ModManager mods(&paths, &settings, nullptr, &network);
        const auto install = [&](const QString &game, const QString &version, const QString &file) {
            const auto bytes = readFile(args[1] + "/" + file);
            const QJsonObject row{{"id", game}, {"version", version}, {"size_bytes", bytes.size()},
                {"sha256", QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex())},
                {"download_url", "https://example.invalid/game.rcc"}};
            mods.refresh();
            network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{row}}}).toJson());
            mods.install(game);
            network.last->complete(bytes);
            if (!mods.isInstalled(game)) qFatal("fixture install failed");
        };
        if (args[3] == "seed") {
            install(legacy, "0.6.2", "v0_6_services.rcc");
            install(id, "0.7.0", "v0_7_modern.rcc");
        } else {
            if (!mods.isInstalled(id) || !mods.isInstalled(legacy) || network.requests)
                qFatal("offline restart lost an installed package");
            if (args[3] == "recover" && mods.error().isEmpty()) qFatal("missing recovery diagnostic");
            for (int i = 0; i < mods.count(); ++i) {
                const auto row = mods.index(i, 0);
                if (mods.data(row, ModManager::PublisherVerifiedRole).toBool()
                    || mods.data(row, ModManager::NativeRole).toBool()) qFatal("trust elevated");
            }
        }
        return 0;
    }

    QTemporaryDir temp;
    if (!temp.isValid()) return 2;
    const auto restart = [&](const QString &mode) {
        if (QProcess::execute(app.applicationFilePath(), {args[1], temp.path(), mode}) != 0)
            qFatal("restart failed: %s", qPrintable(mode));
    };
    restart("seed");
    const QString index = temp.filePath("mods/installed.json");
    if (!QFile::remove(index)) qFatal("cannot remove fixture index");
    restart("recover");
    restart("normal");
    writeFile(index, "{broken");
    restart("recover");
    const QDir dir(temp.filePath("mods"));
    const auto saved = dir.entryList({"installed.json.corrupt-*"}, QDir::Files);
    if (saved.size() != 1 || readFile(dir.filePath(saved.first())) != "{broken")
        qFatal("corrupt index not preserved");
    writeFile(index, QByteArray(2 * 1024 * 1024 + 1, 'x'));
    restart("recover");
    restart("normal");
    qInfo("PASS: two offline packages recovered after missing, malformed and oversized indexes");
}
