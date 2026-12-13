// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/ModManager.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QTemporaryDir>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationVersion("0.7.3");
    QTemporaryDir temp;
    if (argc != 2 || !temp.isValid()) qFatal("missing test fixture");
    AppPaths paths(temp.filePath("data"), temp.filePath("cache"));
    SettingsManager settings(temp.filePath("settings.ini"));
    FakeNetwork network;
    ModManager mods(&paths, &settings, nullptr, &network);
    QFile fixture(QString::fromLocal8Bit(argv[1]));
    if (!fixture.open(QIODevice::ReadOnly)) qFatal("missing RCC");
    const QByteArray bytes = fixture.readAll();
    const QString id = "modern_v07_fixture";
    const QJsonObject row{{"id", id}, {"version", "0.7.0"}, {"size_bytes", bytes.size()},
        {"sha256", QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex())},
        {"download_url", "https://example.invalid/game.rcc"}};
    mods.refresh();
    network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{row}}}).toJson());
    const auto error = [&] { return mods.data(mods.index(0, 0), ModManager::ErrorRole).toString(); };
    mods.setReservedGameIds({id});
    const int before = network.requests;
    mods.install(id);
    if (network.requests != before || error().isEmpty()) qFatal("reserved ID reached download");
    mods.setReservedGameIds({});
    mods.install(id);
    if (network.requests != before + 1) qFatal("released ID unavailable");
    mods.setReservedGameIds({id});
    network.last->complete(bytes);
    if (mods.isInstalled(id) || error().isEmpty()) qFatal("late collision committed");
    mods.setReservedGameIds({});
    mods.install(id);
    network.last->complete(bytes);
    if (!mods.isInstalled(id)) qFatal("normal install failed");
    mods.setReservedGameIds({id});
    if (error().isEmpty() || !mods.isInstalled(id)) qFatal("legacy conflict hidden or deleted");
    mods.uninstall(id);
    if (mods.isInstalled(id)) qFatal("cannot remove conflicting RCC");
    qInfo("PASS: reserved ID rejected before download and commit, existing RCC removable");
}
