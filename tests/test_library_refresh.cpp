// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/GameRegistry.h"
#include "core/ModManager.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QItemSelectionModel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationVersion("0.7.3");
    QTemporaryDir dir;
    if (argc != 2 || !dir.isValid()) return 1;
    AppPaths paths(dir.filePath("data"), dir.filePath("cache"));
    SettingsManager settings(dir.filePath("settings.ini"));
    FakeNetwork network;
    ModManager mods(&paths, &settings, nullptr, &network);
    GameRegistry games(nullptr, &mods);
    QItemSelectionModel selection(&games);
    const auto read = [&](const QString &name) {
        QFile file(app.arguments().at(1) + "/" + name + ".rcc");
        if (!file.open(QIODevice::ReadOnly)) qFatal("missing RCC fixture");
        return file.readAll();
    };
    const auto row = [](const QString &id, const QString &name, const QString &version, const QByteArray &bytes) {
        const auto hash = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
        return QJsonObject{{"id", id}, {"name", name}, {"version", version}, {"size_bytes", bytes.size()},
                           {"sha256", QString::fromLatin1(hash.toHex())}, {"download_url", "https://example.invalid/game.rcc"}};
    };
    const QString modern = "modern_v07_fixture", legacy = "legacy_v06_services";
    const auto first = read("v0_7_modern"), second = read("v0_6_services");
    const auto a = row(modern, "Modern Fixture", "0.7.0", first);
    const auto b = row(legacy, "Legacy Fixture", "0.6.2", second);
    const auto refresh = [&](const QJsonArray &rows) {
        mods.refresh();
        network.last->complete(QJsonDocument(QJsonObject{{"data", rows}}).toJson());
    };
    const auto install = [&](const QString &id, const QByteArray &bytes) {
        const int before = network.requests;
        mods.install(id);
        if (network.requests != before + 1) qFatal("expected one download");
        network.last->complete(bytes);
    };
    games.setQuery("fixture");
    refresh({b, a});
    install(modern, first);
    if (games.count() != 1 || games.totalCount() != 1) qFatal("install did not refresh library");
    selection.setCurrentIndex(games.index(0, 0), QItemSelectionModel::ClearAndSelect);
    const auto check = [&](int expected) {
        if (games.count() != expected || selection.currentIndex().data(GameRegistry::IdRole) != modern
            || !selection.isSelected(selection.currentIndex()))
            qFatal("selected game lost during library refresh");
    };
    install(legacy, second);
    check(2);
    refresh({a, b});
    check(2);
    games.setQuery("Modern");
    check(1);
    games.setQuery("fixture");
    check(2);
    const auto localEntry = games.entryUrl(modern);
    refresh({b});
    check(2);
    const int beforeDelistedInstall = network.requests;
    mods.install(modern);
    if (network.requests != beforeDelistedInstall)
        qFatal("delisted package used a stale download URL");
    if (localEntry.isEmpty() || games.entryUrl(modern) != localEntry
        || games.versionFor(modern) != "0.7.0" || !mods.isInstalled(modern))
        qFatal("delisting changed the mounted game");
    refresh({a, b});
    check(2);
    install(modern, "invalid");
    check(2);
    if (mods.data(mods.index(0, 0), ModManager::ErrorRole).toString().isEmpty()
        || games.versionFor(modern) != "0.7.0") qFatal("failed update lost error or installed game");
    install(modern, first);
    check(2);
    games.setQuery("no matches");
    if (games.count() || games.totalCount() != 2 || selection.hasSelection())
        qFatal("hidden games retained a stale selection");
    games.setQuery("fixture");
    selection.setCurrentIndex(games.index(0, 0), QItemSelectionModel::ClearAndSelect);
    check(2);
    mods.uninstall(legacy);
    check(1);
    mods.uninstall(modern);
    if (games.count() || games.totalCount() || selection.hasSelection() || games.query() != "fixture")
        qFatal("removed game or stale selection retained");
    qInfo("PASS: selection and search survive install, reorder, filtering, failed update, reinstall and removal");
}
