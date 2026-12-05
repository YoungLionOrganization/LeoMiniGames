// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "StorageLock.h"
#include <QDir>

StorageLock::StorageLock(const QString &dataRoot)
    : m_lock(QDir(dataRoot).filePath(QStringLiteral(".leominigames-storage.lock")))
{
    // Long-lived application lock: age alone must never retire a live owner.
    // QLockFile can still identify dead processes on supported local filesystems.
    m_lock.setStaleLockTime(0);
}

bool StorageLock::acquire()
{
    return m_lock.isLocked() || m_lock.tryLock(0);
}

QString StorageLock::error() const
{
    switch (m_lock.error()) {
    case QLockFile::NoError: return QString{};
    case QLockFile::LockFailedError: return QStringLiteral("Storage is already locked.");
    case QLockFile::PermissionError: return QStringLiteral("Storage lock permission denied.");
    default: return QStringLiteral("Storage lock could not be created.");
    }
}
