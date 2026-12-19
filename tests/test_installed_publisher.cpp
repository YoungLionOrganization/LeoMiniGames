// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/GameRegistry.h"
#include "core/ModManager.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationVersion("0.7.3");
    const auto args = app.arguments();
    if (argc == 2) {
        QTemporaryDir dir;
        if (!dir.isValid()) return 1;
        for (const QString &phase : {"install", "restart", "legacy"}) {
            if (QProcess::execute(app.applicationFilePath(), {args[1], dir.path(), phase}) != 0)
                qFatal("publisher check failed: %s", qPrintable(phase));
        }
        qInfo("PASS: installed publisher evidence survives refresh and offline restart without granting trust");
        return 0;
    }
    if (argc != 4) return 2;
    AppPaths paths(args[2] + "/data", args[2] + "/cache");
    SettingsManager settings(args[2] + "/settings.ini");
    FakeNetwork network;
    ModManager mods(&paths, &settings, nullptr, &network);
    GameRegistry games(nullptr, &mods);
    QFile package(args[1]);
    if (!package.open(QIODevice::ReadOnly)) return 3;
    const auto bytes = package.readAll();
    const QString id = "modern_v07_fixture";
    const auto digest = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    const QJsonObject publisher{{"id", "publisher-a"}, {"display_name", "Studio A"}, {"type", "verified"}};
    const QJsonObject row{{"id", id}, {"version", "0.7.0"}, {"size_bytes", bytes.size()},
                          {"sha256", digest}, {"publisher", publisher},
                          {"trust", QJsonObject{{"reviewed", true}, {"plugin_level", 2}}},
                          {"download_url", "https://example.invalid/package.rcc"}};
    const auto refresh = [&](QJsonObject item) {
        mods.refresh();
        network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{item}}}).toJson());
    };
    const auto check = [&](bool verified) {
        const auto index = games.index(0, 0);
        if (games.count() != 1 || index.data(GameRegistry::IdRole) != id
            || index.data(GameRegistry::VerifiedRole).toBool() != verified
            || index.data(GameRegistry::NativeRole).toBool())
            qFatal("expected verified=%d at request %d, observed %d", int(verified), network.requests, int(index.data(GameRegistry::VerifiedRole).toBool()));
    };
    if (args[3] == "install") {
        refresh(row);
        mods.install(id);
        network.last->complete(bytes);
        check(true);
    } else {
        check(false);
        if (network.requests) qFatal("offline startup contacted catalog");
        refresh(row);
        if (args[3] == "legacy") {
            check(false);
            return 0;
        }
        check(true);
    }
    auto changed = row;
    changed["sha256"] = QString(64, 'a');
    refresh(changed);
    if (!mods.data(mods.index(0, 0), ModManager::PublisherVerifiedRole).toBool())
        qFatal("catalog publisher should remain verified");
    check(false);
    changed = row;
    changed["version"] = "0.8.0";
    refresh(changed);
    check(false);
    changed = row;
    changed["trust"] = QJsonObject{{"reviewed", false}, {"plugin_level", 2}};
    refresh(changed);
    check(false);
    changed = row;
    changed["publisher"] = QJsonObject{{"id", "publisher-a"}, {"type", "official"}, {"display_name", "Studio A"}};
    refresh(changed);
    check(false);
    if (games.index(0, 0).data(GameRegistry::PublisherStatusRole).toString().contains("Official"))
        qFatal("catalog label changed installed badge");
    changed["publisher"] = QJsonObject{{"id", "publisher-b"}, {"type", "official"}, {"display_name", "Studio B"}};
    refresh(changed);
    check(false);
    if (games.index(0, 0).data(GameRegistry::PublisherRole) != "Studio A")
        qFatal("refresh replaced installed publisher");
    refresh(row);
    check(true);
    if (args[3] == "restart") {
        QFile index(paths.mods() + "/installed.json");
        if (!index.open(QIODevice::ReadOnly)) return 4;
        auto record = QJsonDocument::fromJson(index.readAll()).array().first().toObject();
        index.close();
        const auto evidence = record.take("installed_provenance").toObject();
        if (evidence.value("publisher_id") != "publisher-a" || evidence.value("sha256") != digest
            || evidence.value("level").toInt() != 2 || !evidence.value("reviewed").toBool())
            qFatal("incomplete installed evidence");
        record["publisher_verified"] = true;
        if (!index.open(QIODevice::WriteOnly | QIODevice::Truncate)) return 5;
        index.write(QJsonDocument(QJsonArray{record}).toJson());
    }
}
