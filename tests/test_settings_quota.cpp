// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameSettings.h"
#include "core/LegacySettingsFacade.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    if (!dir.isValid()) qFatal("temporary directory");
    SettingsManager host(dir.filePath("quota.ini"));
    GameSettings game(&host);
    game.activate("full");
    LegacySettingsFacade legacy(&host);
    legacy.activate("full");
    int changes = 0;
    QObject::connect(&game, &GameSettings::valueChanged, [&]{ ++changes; });
    for (int i = 0; i < 256; ++i) game.setValue(QString::number(i), i);
    game.setValue("extra", 1);
    if (changes != 256 || game.contains("extra")) qFatal("rejected insert notified observers");

    legacy.setValue("games/full/settings/extra", true);
    if (game.contains("extra")) qFatal("legacy write exceeded entry quota");
    legacy.setValue("games/full//settings/extra", true);
    if (game.contains("extra")) qFatal("legacy alias exceeded entry quota");
    legacy.setValue("games/full/settings/10", 42);
    if (game.value("10").toInt() != 42) qFatal("legacy replacement at capacity");
    game.remove("12");
    legacy.setValue("games/full/settings/extra", true);
    if (!game.contains("extra")) qFatal("removed entry did not free capacity");

    game.activate("old");
    const QByteArray oversized(65537, 'x');
    if (!host.setValue("games/old/settings/oversized", oversized)) qFatal("seed old settings");
    game.setValue("extra", 1);
    if (game.contains("extra") || game.value("oversized").toByteArray() != oversized)
        qFatal("existing oversized settings");
    game.setValue("oversized", 1);
    game.setValue("extra", 2);
    if (game.value("oversized") != 1 || game.value("extra") != 2) qFatal("repair oversized setting");

    game.activate("other");
    const QVariantMap valid{{"list", QVariantList{1, 2, 3}}};
    game.setValue("valid", valid);
    // Booleans keep the encoded list under 64 KiB, isolating the node limit.
    game.setValue("wide", QVariantList(8192, false));
    QVariant nested = 0;
    for (int i = 0; i < 33; ++i) nested = QVariantList{nested};
    game.setValue("deep", nested);
    if (game.contains("wide") || game.contains("deep") || game.value("valid").toMap() != valid)
        qFatal("settings complexity limits");
    game.activate("bytes");
    int rejected = 0;
    QObject::connect(&game, &GameSettings::writeRejected, [&]{ ++rejected; });
    const QString longest(128, 'k');
    game.setValue(longest, true);
    game.setValue(longest + "x", true);
    if (!game.contains(longest) || game.contains(longest + "x") || rejected != 1)
        qFatal("settings key length boundary");

    // 17 * 60 KiB leaves less than 4 KiB after keys and stream overhead.
    const QByteArray block(60 * 1024, 'x');
    const QByteArray growth(8 * 1024, 'y');
    for (int i = 0; i < 17; ++i) game.setValue(QString::number(i), block);
    game.setValue("last", "keep");
    const int before = changes;
    game.setValue("last", growth);
    game.setValue("extra", growth);
    if (rejected != 3 || changes != before || game.value("last") != "keep" || game.contains("extra"))
        qFatal("aggregate budget must preserve stored values and suppress change signals");

    // Read a separate file so a shared QSettings cache cannot mask disk state.
    const QString copy = dir.filePath("reopen.ini");
    if (!QFile::copy(dir.filePath("quota.ini"), copy)) qFatal("copy durable settings");
    SettingsManager reopened(copy);
    GameSettings reader(&reopened);
    reader.activate("bytes");
    if (reader.value("16").toByteArray() != block || reader.value("last") != "keep"
        || reader.contains("extra")) qFatal("rejected writes reached disk");
    game.activate("another");
    game.setValue("extra", growth);
    if (game.value("extra").toByteArray() != growth) qFatal("aggregate budget leaked across games");
    game.activate("bytes");
    game.setValue("0", 0);
    game.setValue("last", growth);
    if (rejected != 3 || game.value("last").toByteArray() != growth)
        qFatal("shrinking a setting did not return capacity");
    qInfo("PASS: settings quota aliases, recovery, complexity, key length and aggregate bytes");
}
