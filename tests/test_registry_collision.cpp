// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/GameRegistry.h"
#include "core/ModManager.h"
#include "core/PluginManager.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QTemporaryDir>

Q_IMPORT_PLUGIN(XoxPlugin)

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
    const int conflictRole = mods.roleNames().key("modIdConflict", -1);
    if (conflictRole < 0) qFatal("missing conflict state for card actions");
    const auto conflict = [&] { return mods.data(mods.index(0, 0), conflictRole).toBool(); };
    int notifications = 0;
    QObject::connect(&mods, &QAbstractItemModel::dataChanged,
                     [&](const QModelIndex &, const QModelIndex &, const QList<int> &roles) {
        if (roles.contains(conflictRole)) ++notifications;
    });
    mods.setReservedGameIds({id});
    if (!conflict() || notifications != 1) qFatal("reservation not published");
    const int before = network.requests;
    mods.install(id);
    if (network.requests != before || error().isEmpty()) qFatal("reserved ID reached download");
    mods.setReservedGameIds({});
    if (conflict() || notifications != 2) qFatal("reservation not released");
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
    if (!conflict() || error().isEmpty() || !mods.isInstalled(id)) qFatal("legacy conflict hidden or deleted");
    mods.uninstall(id);
    if (mods.isInstalled(id)) qFatal("cannot remove conflicting RCC");

    // Exercise real registry reservations without manually setting the reserved IDs.
    PluginManager plugins(&paths);
    GameRegistry games(&plugins, &mods);
    auto collision = row;
    collision.insert("id", "xox");
    mods.refresh();
    network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{collision, row}}}).toJson());
    const auto checkBuiltin = [&] {
        if (mods.data(mods.index(0, 0), ModManager::IdRole).toString() != "xox" || !conflict() || error().isEmpty())
            qFatal("catalog did not mark the colliding row before installation");
        if (games.sourceFor("xox") != "BuiltIn" || games.entryUrl("xox").isEmpty()
            || games.entryUrl("xox") != plugins.entryUrl("xox"))
            qFatal("catalog shadowed built-in game");
        const int requests = network.requests;
        mods.install("xox");
        if (network.requests != requests || mods.isInstalled("xox"))
            qFatal("built-in ID was not reserved by the registry");
    };
    checkBuiltin();
    mods.install(id);
    network.last->complete(bytes);
    if (games.totalCount() != 2 || games.sourceFor(id) != "ExternalRcc"
        || games.entryUrl(id) != mods.entryUrl(id))
        qFatal("non-conflicting installation missing from the registry");
    plugins.reload();
    checkBuiltin();
    mods.uninstall(id);
    if (games.totalCount() != 1 || !games.sourceFor(id).isEmpty())
        qFatal("removed RCC still present in the registry");
    checkBuiltin();
    qInfo("PASS: reserved ID rejected before download and commit, existing RCC removable");
}
