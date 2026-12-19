// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/StorageLock.h"
#include "core/AppPaths.h"
#include "core/GameSave.h"
#include <QFile>
#include <QSaveFile>
#include <cstdlib>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QProcess>
#include <QDebug>
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
#include <csignal>
#include <sys/resource.h>
#endif

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() == 3 && args.at(1) == QStringLiteral("--probe")) {
        StorageLock lock(args.at(2));
        return lock.acquire() ? 0 : 9;
    }
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    if (args.size() == 3 && args.at(1) == "--limited") {
        AppPaths paths(args.at(2), args.at(2) + "/cache");
        StorageLock owner(paths.appData());
        if (!owner.acquire()) return 20;
        GameSave writer(&paths);
        writer.activate("limited", "1", 1);
        writer.set("score", 41);
        if (!writer.save()) return 21;
        writer.set("score", 42);
        if (!writer.save()) return 22;
        const auto read = [&](const QString &suffix) {
            QFile file(paths.saves() + "/limited/autosave.lmgsave" + suffix);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
        };
        const auto primary = read("");
        const auto backup = read(".bak");
        if (primary.isEmpty() || backup.isEmpty() || primary == backup) return 30;
        writer.set("score", 43);
        writer.set("extra", QByteArray(8192, 'x'));
        struct rlimit original{};
        if (getrlimit(RLIMIT_FSIZE, &original)) return 23;
        std::signal(SIGXFSZ, SIG_IGN);
        // First prevent even backup staging. Then let the backup commit,
        // but prevent the larger primary from being committed.
        for (rlim_t limit : {0, 4096}) {
            const struct rlimit restricted{limit, original.rlim_max};
            if (setrlimit(RLIMIT_FSIZE, &restricted)) return 24;
            const bool saved = writer.save();
            if (setrlimit(RLIMIT_FSIZE, &original)) return 25;
            if (saved || writer.lastError().isEmpty()) return 26;
            if (read("") != primary || read(".bak") != (limit == 0 ? backup : primary)) return 31;
            GameSave reader(&paths);
            reader.activate("limited", "1", 1);
            if (!reader.load() || reader.get("score").toInt() != 42 || reader.contains("extra"))
                return 27;
        }
        if (!writer.save() || !writer.load() || writer.get("score").toInt() != 43
            || writer.get("extra").toByteArray().size() != 8192) return 28;
        if (!writer.restoreBackup("autosave") || writer.get("score").toInt() != 42) return 29;
        return 0;
    }
#endif
    if (args.size() == 3 && args.at(1) == "--interrupted") {
        AppPaths paths(args.at(2), args.at(2) + "/cache");
        StorageLock owner(paths.appData());
        if (!owner.acquire()) return 10;
        GameSave store(&paths);
        store.activate("fixture", "1", 1);
        store.set("score", 10);
        if (!store.save()) return 11;
        store.set("score", 20);
        if (!store.save()) return 12;
        // Stage a third frame with the same atomic file primitive as GameSave.
        // Exit without calling commit(), cancelWriting() or the lock destructor.
        QSaveFile pending(paths.saves() + "/fixture/autosave.lmgsave");
        if (!pending.open(QIODevice::WriteOnly) || pending.write("LMGSAVE", 7) != 7
            || !pending.flush()) return 13;
        std::_Exit(17);
    }
    QTemporaryDir root, separate;
    if (!root.isValid() || !separate.isValid()) qFatal("temporary directory unavailable");
    auto probe = [&](const QString &path, int expected, const QString &mode = QStringLiteral("--probe")) {
        QProcess process;
        process.start(app.applicationFilePath(), {mode, path});
        if (!process.waitForStarted(3000) || !process.waitForFinished(5000))
            qFatal("child lock probe timed out");
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != expected)
            qFatal("storage probe %s returned %d, expected %d", qPrintable(mode), process.exitCode(), expected);
    };
    {
        StorageLock owner(root.path());
        if (!owner.acquire() || !owner.acquire()) qFatal("owner cannot acquire lock");
        probe(root.path(), 9);
        probe(separate.path(), 0);
        probe(root.path(), 9);
    }
    probe(root.path(), 0);
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    probe(root.path(), 0, "--limited");
#endif
    probe(root.path(), 17, "--interrupted");
    {
        StorageLock recovered(root.path());
        if (!recovered.acquire()) qFatal("dead owner prevented profile recovery");
        probe(root.path(), 9);
        AppPaths paths(root.path(), root.filePath("cache"));
        GameSave store(&paths);
        store.activate("fixture", "1", 1);
        if (!store.load() || store.get("score").toInt() != 20)
            qFatal("unfinished frame replaced the committed primary");
        if (!store.restoreBackup("autosave") || store.get("score").toInt() != 10)
            qFatal("interruption damaged the previous backup");
        store.set("score", 30);
        if (!store.save() || !store.load() || store.get("score").toInt() != 30)
            qFatal("cannot checkpoint after lock recovery");
    }
    probe(root.path(), 0);
    StorageLock missing(root.path() + QStringLiteral("/missing/subdirectory"));
    if (missing.acquire()) qFatal("missing storage directory must fail closed");
    qInfo("PASS: live cross-process exclusion, isolated profiles, interrupted save recovery and release");
}
