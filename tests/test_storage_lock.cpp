// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/StorageLock.h"
#include "core/AppPaths.h"
#include "core/GameSave.h"
#include <QSaveFile>
#include <cstdlib>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QProcess>
#include <QDebug>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() == 3 && args.at(1) == QStringLiteral("--probe")) {
        StorageLock lock(args.at(2));
        return lock.acquire() ? 0 : 9;
    }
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
            qFatal("unexpected child lock result");
    };
    {
        StorageLock owner(root.path());
        if (!owner.acquire() || !owner.acquire()) qFatal("owner cannot acquire lock");
        probe(root.path(), 9);
        probe(separate.path(), 0);
        probe(root.path(), 9);
    }
    probe(root.path(), 0);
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
