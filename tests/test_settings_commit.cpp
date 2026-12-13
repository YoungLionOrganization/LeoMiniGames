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
    qInfo("PASS: settings durability and retry");
}
