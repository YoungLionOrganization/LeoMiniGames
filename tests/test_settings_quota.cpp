// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameSettings.h"
#include "core/LegacySettingsFacade.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QTemporaryDir>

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
    qInfo("PASS: settings quota aliases, recovery and complexity");
}
