// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameSettings.h"
#include "core/SettingsManager.h"
#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>
#include <QFile>
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
#include <csignal>
#include <sys/resource.h>
#endif

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    if (!dir.isValid()) qFatal("temporary directory");
    app.setOrganizationName("LMGTests");
    app.setApplicationName("SettingsCommit");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
    {
        SettingsManager defaults;
        if (!defaults.setValue("fixture/key", 42)) qFatal("default settings write");
    }
    if (QSettings().value("fixture/key").toInt() != 42) qFatal("default settings reopen");

    const QString folder = dir.filePath("store");
    const QString file = folder + "/settings.ini";
    SettingsManager host(file);
    GameSettings game(&host);
    game.activate("fixture");
    int failures = 0;
    QObject::connect(&game, &GameSettings::persistenceFailed, [&]{ ++failures; });
    int gameChanges = 0, soundChanges = 0;
    QObject::connect(&game, &GameSettings::valueChanged, [&]{ ++gameChanges; });
    QObject::connect(&host, &SettingsManager::soundEnabledChanged, [&]{ ++soundChanges; });
    QFile obstacle(folder);
    if (!obstacle.open(QIODevice::WriteOnly)) qFatal("create storage blocker");
    obstacle.close();
    game.setValue("theme", "dark");
    host.setSoundEnabled(false);
    if (!host.commitFailed() || failures != 1 || gameChanges || soundChanges || game.contains("theme") || !host.soundEnabled())
        qFatal("failed writes were presented as durable");
    if (!obstacle.remove()) qFatal("unblock storage");
    game.setValue("theme", "dark");
    host.setSoundEnabled(false);
    if (host.commitFailed() || gameChanges != 1 || soundChanges != 1 || !QFile::exists(file))
        qFatal("retry failed");
    QSettings reopened(file, QSettings::IniFormat);
    if (reopened.value("games/fixture/settings/theme") != "dark"
        || reopened.value("audio/enabled", true).toBool()) qFatal("reopen failed");
    game.setValue("audio/fx", 3);
    const QString backup = dir.filePath("backup");
    if (!QDir().rename(folder, backup) || !obstacle.open(QIODevice::WriteOnly))
        qFatal("block existing settings");
    obstacle.close();
    game.setValue("audio", 7);
    game.remove("theme");
    game.clear();
    if (failures != 4 || gameChanges != 2 || game.contains("audio")
        || game.value("audio/fx").toInt() != 3 || game.value("theme") != "dark")
        qFatal("failed replace/remove/clear damaged cached settings");
    if (!obstacle.remove() || !QDir().rename(backup, folder)) qFatal("restore directory");
    game.clear();
    if (host.commitFailed() || game.contains("theme") || game.contains("audio/fx")
        || host.soundEnabled()) qFatal("retry clear or namespace isolation");
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    struct rlimit original{};
    if (getrlimit(RLIMIT_FSIZE, &original)) qFatal("read file limit");
    const struct rlimit blocked{0, original.rlim_max};
    const auto handler = std::signal(SIGXFSZ, SIG_IGN);
    if (setrlimit(RLIMIT_FSIZE, &blocked)) qFatal("inject disk limit");
    const bool saved = host.setValue("audio/enabled", true);
    if (setrlimit(RLIMIT_FSIZE, &original)) qFatal("restore file limit");
    std::signal(SIGXFSZ, handler);
    if (saved || host.soundEnabled() || !host.commitFailed()) qFatal("failed sync leaked preference");
    if (!host.setValue("audio/enabled", true) || host.commitFailed() || !host.soundEnabled())
        qFatal("retry after failed sync");
#endif
    enum class Operation { Write, Remove, Clear };
    for (auto operation : {Operation::Write, Operation::Remove, Operation::Clear}) {
        const auto blockedDir = dir.filePath(QStringLiteral("switch%1").arg(int(operation)));
        SettingsManager settings(blockedDir + "/prefs.ini");
        GameSettings scoped(&settings);
        scoped.activate("first");
        scoped.setValue("volume", 4);
        const auto commit = [&] {
            switch (operation) {
            case Operation::Write: scoped.setValue("volume", 5); break;
            case Operation::Remove: scoped.remove("volume"); break;
            case Operation::Clear: scoped.clear(); break;
            }
        };
        int errors = 0, changes = 0, switches = 0;
        QObject::connect(&scoped, &GameSettings::persistenceFailed, [&] { ++errors; });
        QObject::connect(&scoped, &GameSettings::valueChanged, [&] { ++changes; });
        QObject::connect(&settings, &SettingsManager::commitStatusChanged, [&] {
            ++switches;
            scoped.activate(QString{});
            scoped.activate(settings.commitFailed() ? "first" : "next");
        });
        QFile blocker(blockedDir);
        const auto originalDir = blockedDir + ".original";
        if (!QDir().rename(blockedDir, originalDir) || !blocker.open(QIODevice::WriteOnly))
            qFatal("create session switch blocker");
        blocker.close();
        commit();
        if (!settings.commitFailed() || switches != 1 || scoped.value("volume").toInt() != 4)
            qFatal("expected failure and same-game reopen");
        if (!blocker.remove() || !QDir().rename(originalDir, blockedDir))
            qFatal("remove session switch blocker");
        commit();
        const auto stored = settings.value("games/first/settings/volume");
        if (settings.commitFailed() || switches != 2 || scoped.gameId() != "next"
            || scoped.contains("volume")
            || (operation == Operation::Write ? stored.toInt() != 5 : stored.isValid()))
            qFatal("retry targeted the wrong game");
        if (errors || changes) qFatal("retired write notified a replacement session");
        scoped.setValue("volume", 6);
        if (changes != 1 || scoped.value("volume").toInt() != 6)
            qFatal("replacement must receive its own notification");
    }
    qInfo("PASS: settings durability and retry");
}
