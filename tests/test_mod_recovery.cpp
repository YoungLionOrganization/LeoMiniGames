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
        const auto checkLegacy = [&] {
            for (int i = 0; i < mods.count(); ++i) {
                const auto row = mods.index(i, 0);
                if (mods.data(row, ModManager::IdRole) != legacy) continue;
                if (mods.data(row, ModManager::NameRole) != "Legacy v0.6 Services Fixture"
                    || mods.data(row, ModManager::LocalizedNameRole) != "Legacy v0.6 Services Fixture"
                    || mods.data(row, ModManager::IconRole) != "V6")
                    qFatal("missing catalog fields hid legacy manifest metadata");
                if (mods.installedVersion(legacy) != "0.6.2"
                    || mods.entryUrl(legacy) != QUrl("qrc:/mods/legacy_v06_services/Main.qml"))
                    qFatal("legacy package identity changed");
                return;
            }
            qFatal("missing legacy catalog entry");
        };
        if (args[3] == "seed") {
            install(legacy, "0.6.2", "v0_6_services.rcc");
            checkLegacy();
            mods.refresh();
            network.last->complete(R"({"data":[{"id":"legacy_v06_services","version":"0.6.2","name":"Catalog","localized_name":"Katalog","icon":"CAT"}]})");
            const auto row = mods.index(0, 0);
            if (mods.data(row, ModManager::NameRole) != "Catalog"
                || mods.data(row, ModManager::LocalizedNameRole) != "Katalog"
                || mods.data(row, ModManager::IconRole) != "CAT")
                qFatal("explicit catalog labels replaced by manifest");
            mods.refresh();
            network.last->complete(R"({"data":[{"id":"legacy_v06_services","version":"0.6.2"}]})");
            checkLegacy();
            install(id, "0.7.0", "v0_7_modern.rcc");
        } else if (args[3] == "version-drift") {
            const auto checkIdentity = [&] {
                if (!mods.isInstalled(id) || mods.installedVersion(id) != "0.7.0"
                    || mods.entryUrl(id) != QUrl("qrc:/mods/modern_v07_fixture/Main.qml")
                    || mods.saveVersionFor(id) != 1)
                    qFatal("installed identity disagrees with mounted RCC");
            };
            if (network.requests) qFatal("offline identity requires a network request");
            checkIdentity();
            mods.refresh();
            network.last->complete(R"({"data":[{"id":"modern_v07_fixture","version":"0.9.0","entry":"Other.qml","save_version":7}]})");
            checkIdentity();
            if (mods.data(mods.index(0, 0), ModManager::VersionRole) != "0.9.0")
                qFatal("catalog update version was lost");
            const int updateRole = mods.roleNames().key("modUpdateAvailable", -1);
            if (updateRole < 0 || !mods.data(mods.index(0, 0), updateRole).toBool())
                qFatal("newer catalog version not offered");
            const auto checkUpdate = [&](const QString &version, bool expected) {
                mods.refresh();
                const QJsonObject item{{"id", id}, {"version", version}};
                network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{item}}}).toJson());
                checkIdentity();
                if (!mods.error().isEmpty() || mods.data(mods.index(0, 0), updateRole).toBool() != expected)
                    qFatal("incorrect update indication for %s", qPrintable(version));
            };
            for (const auto *version : {"0.6.9", "0.7.0-rc.1", "0.7.0", "0.7.0+build", "invalid", ""})
                checkUpdate(version, false);
            checkUpdate("0.10.0", true);
            mods.refresh();
            network.last->complete(R"({"data":[]})");
            checkIdentity();
            if (mods.data(mods.index(0, 0), ModManager::IdRole) != id
                || mods.data(mods.index(0, 0), updateRole).toBool())
                qFatal("removed catalog entry still offers an update");
        } else if (args[3] == "republish") {
            install(id, "0.7.0", "republished.rcc");
        } else if (args[3] == "tampered") {
            if (mods.isInstalled(id) || !mods.isInstalled(legacy)) qFatal("digest mismatch accepted");
        } else {
            if (!mods.isInstalled(id) || !mods.isInstalled(legacy) || network.requests)
                qFatal("offline restart lost an installed package");
            checkLegacy();
            if (args[3] == "recover" && mods.error().isEmpty()) qFatal("missing recovery diagnostic");
            for (int i = 0; i < mods.count(); ++i) {
                const auto row = mods.index(i, 0);
                if (mods.data(row, ModManager::InCatalogRole).toBool()
                    || mods.data(row, ModManager::UpdateAvailableRole).toBool())
                    qFatal("offline index advertised an unavailable download");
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
    const auto originalIndex = readFile(index);
    auto stale = QJsonDocument::fromJson(originalIndex).array();
    for (int i = 0; i < stale.size(); ++i) {
        auto row = stale.at(i).toObject();
        if (row["id"].toString() != id) continue;
        row["installed_version"] = "0.9.0";
        row["entry"] = "Other.qml";
        row["save_version"] = 7;
        stale.replace(i, row);
    }
    writeFile(index, QJsonDocument(stale).toJson());
    restart("version-drift");
    writeFile(index, originalIndex);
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
    const auto installedPath = [&] {
        for (const auto &value : QJsonDocument::fromJson(readFile(index)).array()) {
            const auto row = value.toObject();
            if (row["id"].toString() == id) return row["file"].toString();
        }
        return QString{};
    };
    const auto oldIndex = readFile(index);
    const auto oldPath = installedPath();
    const auto oldBytes = readFile(oldPath);
    restart("republish");
    const auto newIndex = readFile(index);
    const auto newPath = installedPath();
    const auto newBytes = readFile(newPath);
    if (newPath == oldPath || oldBytes == newBytes || newBytes != readFile(args[1] + "/republished.rcc"))
        qFatal("same-version replacement reused the committed path");

    // Recreate each durable boundary and start a fresh process without destructor cleanup.
    QDir().mkpath(QFileInfo(oldPath).absolutePath());
    writeFile(oldPath, oldBytes);
    writeFile(index, oldIndex);
    writeFile(index + ".bak", oldIndex);
    if (!QFile::rename(newPath, newPath + ".part")) qFatal("cannot simulate staging");
    restart("normal");
    if (installedPath() != oldPath || readFile(oldPath) != oldBytes) qFatal("staging displaced old package");
    if (!QFile::rename(newPath + ".part", newPath)) qFatal("cannot simulate finalization");
    restart("normal");
    if (installedPath() != oldPath || readFile(oldPath) != oldBytes) qFatal("uncommitted package selected");
    writeFile(index, newIndex);
    restart("normal");
    if (installedPath() != newPath || readFile(index + ".bak") != newIndex)
        qFatal("committed package did not supersede the previous generation");
    writeFile(newPath, oldBytes);
    restart("tampered");
    qInfo("PASS: same-version replacement across stage, finalize, commit and digest mismatch");
    qInfo("PASS: two offline packages recovered after missing, malformed and oversized indexes");
}
