// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/DeveloperManager.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationVersion("0.7.3");
    QTemporaryDir temp;
    if (argc != 2 || !temp.isValid()) qFatal("missing fixture");
    AppPaths paths(temp.filePath("data"), temp.filePath("cache"));
    FakeNetwork network;
    DeveloperManager manager(&paths, nullptr, nullptr, nullptr, &network);
    manager.verifyApiKey(QStringLiteral("lmg_") + QString(12, 'a') + "_" + QString(43, 'b'));
    network.last->complete(R"({"data":{"authenticated":true,"key":{},"developer":{}}})");
    const auto source = QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1]));
    const QDir cache(paths.cache() + "/developer-lab");
    int launches = 0;
    QObject::connect(&manager, &DeveloperManager::launchRequested,
        [&](const QString &id, const QUrl &url, const QString &) {
            QFile entry(":" + url.path());
            if (id != "modern_v07_fixture" || !entry.open(QIODevice::ReadOnly) || entry.readAll().isEmpty())
                qFatal("launch resource unavailable");
            ++launches;
        });
    if (!manager.importRcc(source)) qFatal("initial import failed");
    const auto original = manager.packageInfo();
    QFile bad(temp.filePath("invalid.rcc"));
    if (!bad.open(QIODevice::WriteOnly)) qFatal("cannot create bad fixture");
    bad.write("invalid");
    bad.close();
    if (manager.importRcc(QUrl::fromLocalFile(bad.fileName())) || manager.packageInfo() != original
        || !manager.launchImported()) qFatal("malformed replacement retired the active import");
    if (cache.entryList(QDir::Files).size() != 1) qFatal("malformed candidate left a cache file");
    manager.setPackageCloseGuard([](const QString &) { return false; });
    if (manager.importRcc(source) || !manager.launchImported()) qFatal("close veto lost the import");
    manager.setPackageCloseGuard({});
    if (!manager.importRcc(source)) qFatal("same-file reimport failed");
    manager.clearImported();
    if (!manager.importRcc(source)) qFatal("immediate reimport after clear failed");
    app.processEvents();
    if (cache.entryList(QDir::Files).size() != 1) qFatal("wrong cache ownership after cleanup");
    if (!manager.launchImported() || !manager.launchImported() || launches != 4) qFatal("launch failed");
    manager.clearImported();
    app.processEvents();
    if (!cache.entryList(QDir::Files).isEmpty() || QFile::exists(":/mods/modern_v07_fixture/Main.qml"))
        qFatal("retired import leaked");
    qInfo("PASS: failed replacement, close veto, immediate reimport and queued cleanup");
}
