// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QLockFile>
#include <QString>

class StorageLock final
{
public:
    explicit StorageLock(const QString &dataRoot);
    bool acquire();
    QString error() const;
private:
    QLockFile m_lock;
};
