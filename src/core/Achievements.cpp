// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "Achievements.h"
#include "AppPaths.h"
#include <QCborValue>
#include <QDir>
#include <QFile>
#include "LocalStatsStore.h"
#include <QtGlobal>
#include <cmath>
#include <utility>

namespace {
constexpr qint64 kMaxAchievementBytes = 2LL * 1024LL * 1024LL;
constexpr qsizetype kMaxAchievementEntries = 4096;
constexpr qsizetype kMaxAchievementId = 256;

bool safeAchievementId(const QString &id)
{
    return !id.isEmpty() && id.size() <= kMaxAchievementId && !id.contains(QChar(u'\0'));
}

bool canInsertAchievement(const QVariantMap &data, const QString &id)
{
    const QString unlockedKey=QStringLiteral("u/%1").arg(id);
    const QString progressKey=QStringLiteral("p/%1").arg(id);
    qsizetype needed=0;
    if(!data.contains(unlockedKey))++needed;
    if(!data.contains(progressKey))++needed;
    return data.size()+needed<=kMaxAchievementEntries;
}
}

Achievements::Achievements(AppPaths *paths,QObject *parent):QObject(parent),m_paths(paths){}
QString Achievements::gameId() const{return m_gameId;}
QString Achievements::path() const{if(!m_paths||m_gameId.isEmpty())return QString{};const QString d=m_paths->saves()+QLatin1Char('/')+m_gameId;QDir().mkpath(d);return d+QStringLiteral("/achievements.cbor");}
void Achievements::load(){m_data.clear();const QString p=path();if(p.isEmpty())return;QFile f(p);if(!f.open(QIODevice::ReadOnly)||f.size()<=0||f.size()>kMaxAchievementBytes)return;QCborParserError e;auto v=QCborValue::fromCbor(f.read(kMaxAchievementBytes+1),&e);if(e.error==QCborError::NoError&&v.isMap()){const QVariantMap loaded=v.toVariant().toMap();if(loaded.size()<=kMaxAchievementEntries)m_data=loaded;}}
bool Achievements::retryPending()
{
    if (m_pending.isSharedWith(m_data)) return true;
    if (!LocalStatsStore::commit(path(), m_pending, kMaxAchievementBytes)) {
        emit persistenceFailed();
        return false;
    }
    m_data = m_pending;
    const auto unlockedIds = std::exchange(m_pendingUnlocks, QStringList());
    // A synchronous listener can switch away and back to the same game.
    const auto generation = m_generation;
    emit changed();
    for (const auto &id : unlockedIds) {
        if (generation != m_generation || !isUnlocked(id)) break;
        emit unlocked(id);
    }
    return true;
}
void Achievements::activate(const QString &gameId)
{
    if (m_gameId == gameId) return;
    ++m_generation;
    m_gameId = gameId;
    load();
    m_pending = m_data;
    m_pendingUnlocks.clear();
    emit changed();
}
bool Achievements::isUnlocked(const QString &id) const{if(!safeAchievementId(id))return false;return m_data.value(QStringLiteral("u/%1").arg(id),false).toBool();}
bool Achievements::unlock(const QString &id)
{
    if (m_gameId.isEmpty() || !safeAchievementId(id) || isUnlocked(id)
        || !canInsertAchievement(m_pending, id)) return false;
    const QString key = QStringLiteral("u/%1").arg(id);
    if (!m_pending.value(key).toBool()) m_pendingUnlocks.append(id);
    m_pending.insert(key, true);
    m_pending.insert(QStringLiteral("p/%1").arg(id), 1.0);
    return retryPending();
}
qreal Achievements::progress(const QString &id) const{if(!safeAchievementId(id))return 0.0;const qreal value=m_data.value(QStringLiteral("p/%1").arg(id),0.0).toReal();return std::isfinite(value)?qBound<qreal>(0.0,value,1.0):0.0;}
void Achievements::setProgress(const QString &id,qreal p)
{
    if (m_gameId.isEmpty() || !std::isfinite(p) || !safeAchievementId(id)
        || !canInsertAchievement(m_pending, id)) return;
    if (p >= 1.0 || m_pending.value(QStringLiteral("u/%1").arg(id)).toBool()) {
        if (!isUnlocked(id)) unlock(id);
        return;
    }
    m_pending.insert(QStringLiteral("p/%1").arg(id), qMax<qreal>(0.0, p));
    retryPending();
}
