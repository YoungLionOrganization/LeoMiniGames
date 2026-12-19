// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameSettings.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <limits>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    if (!dir.isValid()) qFatal("temporary settings");
    const QString file = dir.filePath("schema.ini");
    const QVariantMap schema{
        {"difficulty", QVariantMap{{"type", "enum"}, {"values", QVariantList{"easy", "hard"}}, {"default", "easy"}}},
        {"hints", QVariantMap{{"type", "bool"}}},
        {"level", QVariantMap{{"type", "integer"}, {"min", 1}, {"max", 5}}},
        {"speed", QVariantMap{{"type", "number"}, {"minimum", 0}, {"maximum", 1}}},
        {"broken", QVariantMap{{"type", "bool"}, {"default", "false"}}}
    };
    {
        SettingsManager settings(file);
        GameSettings game(&settings);
        game.activate("fixture", schema);
        int changes = 0, rejected = 0;
        QObject::connect(&game, &GameSettings::writeRejected, [&]{ ++rejected; });
        QObject::connect(&game, &GameSettings::valueChanged, [&]{ ++changes; });
        game.setValue("difficulty", "hard");
        game.setValue("hints", true);
        game.setValue("level", 5.0);
        game.setValue("speed", 0.25);
        if (changes != 4) qFatal("valid schema values rejected");
        game.setValue("difficulty", "unknown");
        game.setValue("hints", "false");
        game.setValue("level", 1.5);
        game.setValue("level", 6);
        game.setValue("speed", std::numeric_limits<double>::infinity());
        game.setValue("speed", -1);
        game.setValue("unknown", true);
        game.setValue("broken", true);
        if (rejected != 8 || changes != 4 || game.contains("unknown") || game.contains("broken"))
            qFatal("invalid writes reached storage or observers");
    }
    SettingsManager reopened(file);
    GameSettings game(&reopened);
    game.activate("fixture", schema);
    if (game.value("difficulty") != "hard" || !game.value("hints").toBool()
        || game.value("level").toInt() != 5 || game.value("speed").toDouble() != 0.25)
        qFatal("valid values did not survive reopen");
    QVariantMap versioned = schema;
    versioned.insert("$schema", QVariantMap{{"version", 2}});
    game.activate("versioned", versioned);
    game.setValue("hints", true);
    if (game.contains("hints")) qFatal("unknown schema version");
    versioned.insert("$schema", QVariantMap{{"version", 1}});
    game.activate("versioned", versioned);
    game.setValue("hints", true);
    if (!game.contains("hints")) qFatal("supported schema version");
    // A schema update for the same game can change only the types of its
    // values. The new rule must replace the old one even for equal-looking data.
    const auto choiceSchema = [](const QVariant &choice) {
        return QVariantMap{{"mode", QVariantMap{{"type", "enum"}, {"values", QVariantList{choice}}}}};
    };
    game.activate("updated", choiceSchema(1));
    game.setValue("mode", 1);
    int schemaChanges = 0;
    QObject::connect(&game, &GameSettings::gameChanged, [&]{ ++schemaChanges; });
    game.activate("updated", choiceSchema(QStringLiteral("1")));
    game.activate("updated", choiceSchema(QStringLiteral("1")));
    if (schemaChanges != 1) qFatal("expected one type change and no redundant notification");
    int accepted = 0, refused = 0;
    QObject::connect(&game, &GameSettings::valueChanged, [&]{ ++accepted; });
    QObject::connect(&game, &GameSettings::writeRejected, [&]{ ++refused; });
    game.setValue("mode", 1);
    game.setValue("mode", QStringLiteral("1"));
    if (accepted != 1 || refused != 1 || game.value("mode").typeId() != QMetaType::QString)
        qFatal("same-game update kept the previous enum type");
    game.activate("metadata", versioned);
    versioned.insert("$schema", QVariantMap{{"version", "1"}});
    game.activate("metadata", versioned);
    game.setValue("hints", true);
    if (game.contains("hints")) qFatal("string schema version treated as numeric after update");
    game.activate("legacy");
    game.setValue("custom/key", 7);
    if (game.value("custom/key").toInt() != 7) qFatal("legacy settings");
    qInfo("PASS: settings schema and legacy writes");
}
