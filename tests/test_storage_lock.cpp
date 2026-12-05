// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/StorageLock.h"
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
    QTemporaryDir root, separate;
    if (!root.isValid() || !separate.isValid()) qFatal("temporary directory unavailable");
    auto probe = [&](const QString &path, int expected) {
        QProcess process;
        process.start(app.applicationFilePath(), {QStringLiteral("--probe"), path});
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
    StorageLock missing(root.path() + QStringLiteral("/missing/subdirectory"));
    if (missing.acquire()) qFatal("missing storage directory must fail closed");
    qInfo("PASS: live cross-process exclusion, isolated profiles, release and failure");
}
