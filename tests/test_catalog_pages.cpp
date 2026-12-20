// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/ModManager.h"
#include "core/SettingsManager.h"
#include "core/ThemeCatalogManager.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QUrlQuery>

static QByteArray page(int number, int pages, int start, int count, int total = 101)
{
    QJsonArray data;
    for (int i = start; i < start + count; ++i)
        data.append(QJsonObject{{"id", QStringLiteral("fixture_%1").arg(i)}});
    return QJsonDocument(QJsonObject{{"data", data}, {"meta", QJsonObject{
        {"page", number}, {"pages", pages}, {"limit", 100}, {"total", total}}}}).toJson();
}

template<class Manager>
void exercise(Manager &catalog, FakeNetwork &network)
{
    const auto id = [&](int row) { return catalog.data(catalog.index(row, 0), Manager::IdRole).toString(); };
    catalog.refresh();
    network.last->complete(R"({"data":[{"id":"original"}]})");
    if (catalog.count() != 1) qFatal("legacy response failed");
    // A loading observer may dismiss the catalog before refresh() returns.
    const auto cancel = QObject::connect(&catalog, &Manager::loadingChanged, &catalog, [&] {
        if (catalog.loading()) catalog.cancelRefresh();
    });
    catalog.refresh();
    QObject::disconnect(cancel);
    if (catalog.loading() || !network.last->aborted || id(0) != "original")
        qFatal("immediate cancellation left the first page active");
    auto *cancelled = network.last;
    const auto first = page(1, 2, 0, 100);
    const auto second = page(2, 2, 100, 1);
    catalog.refresh();
    cancelled->lateComplete(R"({"data":[{"id":"stale"}]})");
    if (!catalog.loading() || id(0) != "original") qFatal("cancelled refresh replaced retry");
    network.last->complete(first);
    if (!catalog.loading() || id(0) != "original" ||
        QUrlQuery(network.last->url()).queryItemValue("page") != "2")
        qFatal("page two not requested atomically");
    network.last->complete(second);
    if (catalog.loading() || catalog.count() != 101 || id(100) != "fixture_100")
        qFatal("last entry missing");
    catalog.refresh();
    network.last->complete(first);
    network.last->complete(page(2, 2, 99, 2));
    if (!catalog.error().isEmpty() || catalog.count() != 101 || id(99) != "fixture_99")
        qFatal("overlapping pages were not deduplicated in order");
    for (const auto &bad : {first, QByteArray("{broken"), page(2, 3, 100, 1), page(2, 2, 0, 1)}) {
        catalog.refresh();
        network.last->complete(first);
        network.last->complete(bad);
        if (catalog.loading() || catalog.error().isEmpty() || id(100) != "fixture_100")
            qFatal("partial or cyclic catalog replaced the last good model");
    }
    catalog.refresh();
    network.last->complete(first);
    network.last->complete(second, 503);
    if (catalog.loading() || catalog.error().isEmpty() || id(100) != "fixture_100")
        qFatal("HTTP error published a partial response");
    catalog.refresh();
    for (int n = 1; n <= 5; ++n) {
        if (!catalog.loading()) qFatal("aggregate budget stopped early");
        network.last->complete(page(n, 6, n, 1) + QByteArray(1800000, ' '));
    }
    if (catalog.loading() || catalog.error().isEmpty() || id(100) != "fixture_100")
        qFatal("aggregate response budget not enforced");
    catalog.refresh();
    network.last->complete(page(1, 999, 0, 100));
    if (catalog.loading() || catalog.error().isEmpty()) qFatal("page cap ignored");
    catalog.refresh();
    network.last->complete(first);
    auto *pending = network.last;
    catalog.cancelRefresh();
    if (catalog.loading() || !pending->aborted) qFatal("refresh not cancelled");
    catalog.refresh();
    pending->lateComplete(second);
    if (!catalog.loading() || id(100) != "fixture_100") qFatal("stale completion accepted");
    network.last->complete(R"({"data":[{"id":"new_catalog"}]})");
    if (catalog.loading() || catalog.count() != 1 || id(0) != "new_catalog") qFatal("retry failed");

    catalog.refresh();
    for (int n = 1; n <= 20; ++n) {
        if (!catalog.loading() || id(0) != "new_catalog") qFatal("limit refresh published early");
        network.last->complete(page(n, 20, (n - 1) * 100, 100, 2000));
    }
    if (catalog.loading() || !catalog.error().isEmpty() || catalog.count() != 2000)
        qFatal("exact catalog limit rejected");
    for (int i = 0; i < 2000; ++i)
        if (id(i) != QStringLiteral("fixture_%1").arg(i)) qFatal("provider order lost");
    catalog.refresh();
    network.last->complete(page(1, 20, 0, 100, 2001));
    if (catalog.loading() || catalog.error().isEmpty() || catalog.count() != 2000
        || id(1999) != "fixture_1999") qFatal("oversized total replaced the complete model");
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    AppPaths paths(temp.filePath("data"), temp.filePath("cache"));
    SettingsManager settings(temp.filePath("settings.ini"));
    FakeNetwork network;
    ModManager mods(&paths, &settings, nullptr, &network);
    ThemeCatalogManager themes(&paths, &settings, nullptr, nullptr, &network);
    exercise(mods, network);
    exercise(themes, network);
    qInfo("PASS: mod and theme pagination, atomic retry, deduplication and cancellation");
}
