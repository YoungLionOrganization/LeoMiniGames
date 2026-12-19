// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/ModManager.h"
#include "core/PackageDownloadQueue.h"
#include "core/SettingsManager.h"
#include "core/ThemeCatalogManager.h"
#include "core/ThemeManager.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationVersion("0.7.5");
    QTemporaryDir temp;
    if (!temp.isValid()) qFatal("temp directory");
    AppPaths paths(temp.filePath("data"), temp.filePath("cache"));
    SettingsManager settings(temp.filePath("settings.ini"));
    ThemeManager installed(&paths);
    FakeNetwork network;
    auto downloads = std::make_shared<PackageDownloadQueue>();
    ModManager mods(&paths, &settings, nullptr, &network, downloads);
    ThemeCatalogManager themes(&paths, &settings, &installed, nullptr, &network, downloads);
    const auto item = [](QString id, int mib) {
        return QJsonObject{{"id", id}, {"version", "1.0.0"}, {"size_bytes", mib * 1024 * 1024},
                           {"sha256", QString(64, 'a')}, {"download_url", "https://example.invalid/" + id}};
    };
    mods.refresh();
    network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{
        item("large", 60), item("small", 1), item("later", 1), item("skip", 1)}}}).toJson());
    themes.refresh();
    network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{item("theme", 8)}}}).toJson());
    const int before = network.requests;
    mods.install("large");
    themes.install("theme");
    mods.install("small");
    mods.install("skip");
    mods.install("later");
    if (network.requests != before + 1) qFatal("aggregate byte limit or FIFO violated");
    mods.cancelDownload("skip");
    mods.cancelDownload("large");
    QCoreApplication::processEvents();
    if (network.requests != before + 3 || network.last->url().path() != "/small")
        qFatal("two active transfers expected after cancellation");
    network.last->abort();
    QCoreApplication::processEvents();
    if (network.requests != before + 4 || network.last->url().path() != "/later")
        qFatal("failed transfer did not release slot or queued cancellation ignored");
    PackageDownloadQueue tiny(1, 10);
    int starts = 0;
    const auto record = [&] { ++starts; };
    if (tiny.submit(&mods, 0, 11, record)) qFatal("unfulfillable reservation");
    tiny.submit(&mods, 0, 10, record);
    tiny.submit(&mods, 1, 1, record);
    tiny.submit(&themes, 0, 10, record);
    if (starts != 1) qFatal("custom limit");
    tiny.release(&mods);
    QCoreApplication::processEvents();
    if (starts != 2 || tiny.waiting(&themes, 0)) qFatal("owner release");
    qInfo("PASS: shared byte limit, FIFO, parallel limit, queued cancellation and failure recovery");
}
