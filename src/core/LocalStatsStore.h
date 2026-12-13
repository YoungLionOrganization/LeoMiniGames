// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once

#include <QCborValue>
#include <QSaveFile>
#include <QVariantMap>

namespace LocalStatsStore {
inline bool commit(const QString &path, const QVariantMap &data, qint64 limit)
{
    if (path.isEmpty()) return false;
    const QByteArray payload = QCborValue::fromVariant(data).toCbor();
    if (payload.isEmpty() || payload.size() > limit) return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}
}
