// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QList>
#include <QObject>
#include <QTimer>
#include <algorithm>
#include <functional>
#include <utility>

// Host thread only. Rows stay stable while either catalog has pending work.
class PackageDownloadQueue final : public QObject
{
public:
    explicit PackageDownloadQueue(int parallel = 2, qint64 bytes = 64LL * 1024 * 1024)
        : m_parallel(qMax(1, parallel)), m_available(bytes) {}

    bool submit(QObject *owner, int row, qint64 bytes, std::function<void()> start)
    {
        if (bytes <= 0 || bytes > m_capacity) return false;
        m_waiting.append({owner, row, bytes, std::move(start)});
        drain();
        return true;
    }

    bool waiting(QObject *owner, int row) const
    {
        return std::any_of(m_waiting.cbegin(), m_waiting.cend(), [owner, row](const Request &r) {
            return r.owner == owner && r.row == row;
        });
    }

    // Defer the next admission until cleanup and model notifications finish.
    void release(QObject *owner, int row = -1)
    {
        const auto matches = [owner, row](const Request &r) {
            return r.owner == owner && (row < 0 || r.row == row);
        };
        m_waiting.removeIf(matches);
        m_active.removeIf([&](const Request &r) {
            if (!matches(r)) return false;
            m_available += r.bytes;
            return true;
        });
        if (!m_waiting.isEmpty() && !m_scheduled) {
            m_scheduled = true;
            QTimer::singleShot(0, this, [this] { m_scheduled = false; drain(); });
        }
    }

private:
    struct Request {
        QObject *owner;
        int row;
        qint64 bytes;
        std::function<void()> start;
    };

    void drain()
    {
        while (!m_scheduled && !m_waiting.isEmpty() && m_active.size() < m_parallel
               && m_waiting.first().bytes <= m_available) {
            auto request = m_waiting.takeFirst();
            m_available -= request.bytes;
            auto start = std::move(request.start);
            m_active.append(std::move(request));
            start();
        }
    }

    const int m_parallel;
    qint64 m_available;
    const qint64 m_capacity = m_available;
    bool m_scheduled = false;
    QList<Request> m_waiting, m_active;
};
