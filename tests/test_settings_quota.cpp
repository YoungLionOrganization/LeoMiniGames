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
    int changes = 0;
    QObject::connect(&game, &GameSettings::valueChanged, [&]{ ++changes; });
    for (int i = 0; i < 256; ++i) game.setValue(QString::number(i), i);
    game.setValue("extra", 1);
    if (changes != 256 || game.contains("extra")) qFatal("entry limit");
    LegacySettingsFacade legacy(&host);
    legacy.activate("full");
    legacy.setValue("games/full/settings/extra", true);
    legacy.setValue("games/full//settings/extra", true);
    if (game.contains("extra")) qFatal("legacy alias bypassed quota");
    game.setValue("10", 42);
    if (game.value("10").toInt() != 42) qFatal("replace at capacity");
    game.remove("12");
    game.setValue("extra", 1);
    if (!game.contains("extra")) qFatal("reclaim removed entry");

    game.activate("bytes");
    const QByteArray block(15000, 'x');
    for (int i = 0; i < 20; ++i) game.setValue(QString::number(i), block);
    if (!game.contains("0") || game.contains("19")) qFatal("aggregate byte budget");
    game.setValue("0", QByteArray(16385, 'a'));
    if (game.value("0").toByteArray() != block) qFatal("oversized replacement");
    game.activate("old");
    host.setValue("games/old/settings/oversized", QByteArray(18000, 'x'));
    game.setValue("extra", 1);
    if (game.contains("extra")) qFatal("existing oversized settings");
    game.setValue("oversized", 1);
    if (game.value("oversized") != 1) qFatal("repair malformed settings");
    game.activate("other");
    game.setValue("valid", QVariantMap{{"list", QVariantList{1, 2, 3}}});
    game.setValue("wide", QVariantList(2000, 0));
    game.setValue(QString(193, 'k'), true);
    game.setValue("invalid\n", true);
    QVariant nested = 0;
    for (int i = 0; i < 20; ++i) nested = QVariantList{nested};
    game.setValue("deep", nested);
    host.setSoundVolume(0.4);
    if (game.contains("wide") || game.contains("deep") || game.contains("invalid\n")
        || host.contains("games/other/settings/" + QString(193, 'k'))
        || !game.contains("valid") || !qFuzzyCompare(host.soundVolume(), qreal(0.4)))
        qFatal("key, depth, width or namespace isolation");
    game.activate("full");
    if (game.value("10").toInt() != 42) qFatal("other writes affected full game");
    qInfo("PASS: settings quotas, replacement and isolation");
}
