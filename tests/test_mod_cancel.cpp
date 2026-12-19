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
#include <QDirIterator>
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
    const auto role = [&](int key) { return mods.data(mods.index(0, 0), key); };
    const auto cancel = [&] {
        if (!QMetaObject::invokeMethod(&mods, "cancelDownload", Q_ARG(QString, id)))
            qFatal("cancel action unavailable");
    };
    int cancelled = 0;
    QObject::connect(&mods, &ModManager::dataChanged, [&] {
        if (role(ModManager::StateRole) == "cancelled") ++cancelled;
    });
    mods.install(id);
    network.last->complete(bytes);
    if (!mods.isInstalled(id)) qFatal("seed install");
    for (int length : {1, int(bytes.size())}) {
        mods.install(id);
        auto *transfer = network.last;
        transfer->body = bytes.left(length);
        transfer->readyRead();
        if (role(ModManager::ProgressRole).toDouble() <= 0) qFatal("missing progress");
        const int before = cancelled;
        cancel();
        cancel();
        QDirIterator parts(paths.mods(), {"*.part"}, QDir::Files, QDirIterator::Subdirectories);
        if (!transfer->aborted || parts.hasNext() || cancelled != before + 1 ||
            !mods.isInstalled(id) || !role(ModManager::ErrorRole).toString().isEmpty() ||
            role(ModManager::ProgressRole).toDouble() != 0) qFatal("transfer cancellation");
        mods.install(id);
        auto *retry = network.last;
        transfer->lateComplete(bytes);
        if (retry == transfer || role(ModManager::StateRole) != "downloading") qFatal("stale transfer");
        retry->complete(bytes);
        if (role(ModManager::StateRole) != "installed") qFatal("retry did not install");
    }
    QJsonObject ticketRow = row;
    ticketRow.remove("download_url");
    mods.refresh();
    network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{ticketRow}}}).toJson());
    mods.install(id);
    auto *ticket = network.last;
    cancel();
    mods.install(id);
    auto *next = network.last;
    ticket->lateComplete(R"({"data":{"url":"https://example.invalid/late"}})");
    if (!ticket->aborted || ticket == next || network.last != next ||
        role(ModManager::StateRole) != "resolving") qFatal("stale ticket");
    cancel();
    if (cancelled != 4 || !mods.isInstalled(id)) qFatal("ticket cancellation");
    qInfo("PASS: mod ticket, transfer, final chunk, duplicate cancel, stale completion and retry");
}
