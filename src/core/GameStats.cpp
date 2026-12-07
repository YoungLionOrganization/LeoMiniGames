// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameStats.h"
#include "AppPaths.h"
#include <QCborValue>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QtGlobal>
#include <limits>

namespace {
constexpr qint64 kMaxStatsBytes = 2LL * 1024LL * 1024LL;
constexpr qsizetype kMaxStatsEntries = 4096;
constexpr qsizetype kMaxMetricName = 256;

bool safeMetricName(const QString &name)
{
    return !name.isEmpty() && name.size() <= kMaxMetricName && !name.contains(QChar(u'\0'));
}

bool canInsertMetric(const QVariantMap &data, const QString &key)
{
    if (data.contains(key)) return true;
    // Leave room for the host's session fields before user metrics fill up.
    const qsizetype reserved = !data.contains(QStringLiteral("gamesPlayed")) + !data.contains(QStringLiteral("totalTimeMs"));
    return data.size() + reserved < kMaxStatsEntries;
}

bool canInsertSessionField(const QVariantMap &data, const QString &key)
{
    return data.contains(key) || data.size() < kMaxStatsEntries;
}

qint64 saturatingAdd(qint64 left, qint64 right)
{
    constexpr qint64 maximum=std::numeric_limits<qint64>::max(), minimum=std::numeric_limits<qint64>::min();
    if (right>0 && left>maximum-right) return maximum;
    if (right<0 && left<minimum-right) return minimum;
    return left+right;
}
}

GameStats::GameStats(AppPaths *paths, QObject *parent) : QObject(parent), m_paths(paths) {}
QString GameStats::gameId() const { return m_gameId; }
QString GameStats::path() const { if (!m_paths || m_gameId.isEmpty()) return QString{}; const QString dir = m_paths->saves()+QLatin1Char('/')+m_gameId; QDir().mkpath(dir); return dir+QStringLiteral("/stats.cbor"); }
void GameStats::load(){ m_data.clear(); const QString p=path(); if(p.isEmpty())return; QFile f(p); if (!f.open(QIODevice::ReadOnly) || f.size() <= 0 || f.size() > kMaxStatsBytes) return; QCborParserError e; const QCborValue v=QCborValue::fromCbor(f.read(kMaxStatsBytes+1),&e); if(e.error==QCborError::NoError&&v.isMap()){const QVariantMap loaded=v.toVariant().toMap();if(loaded.size()<=kMaxStatsEntries)m_data=loaded;} }
void GameStats::persist() const { const QString p=path(); if(p.isEmpty())return; const QByteArray payload=QCborValue::fromVariant(m_data).toCbor(); if(payload.isEmpty()||payload.size()>kMaxStatsBytes)return; QSaveFile f(p); if(!f.open(QIODevice::WriteOnly))return; if(f.write(payload)!=payload.size()){f.cancelWriting();return;} f.commit(); }
void GameStats::activate(const QString &gameId){ if(m_gameId==gameId)return; endSession(); m_gameId=gameId; load(); emit changed(); }
qint64 GameStats::highScore() const{return highScore(QStringLiteral("default"));}
qint64 GameStats::highScore(const QString &name) const { if(!safeMetricName(name))return 0; return m_data.value(QStringLiteral("high/%1").arg(name),0).toLongLong(); }
bool GameStats::submitHighScore(qint64 score){return submitHighScore(score,QStringLiteral("default"));}
bool GameStats::submitHighScore(qint64 score,const QString &name){ if(!safeMetricName(name)||score<=highScore(name))return false; const QString key=QStringLiteral("high/%1").arg(name); if(!canInsertMetric(m_data,key))return false; m_data.insert(key,score);persist();emit changed();return true; }
qint64 GameStats::counter(const QString &name) const{if(!safeMetricName(name))return 0;return m_data.value(QStringLiteral("counter/%1").arg(name),0).toLongLong();}
void GameStats::setCounter(const QString &name,qint64 value){if(!safeMetricName(name))return;const QString key=QStringLiteral("counter/%1").arg(name);if(!canInsertMetric(m_data,key))return;m_data.insert(key,value);persist();emit changed();}
qint64 GameStats::increment(const QString &name){return increment(name,1);}
qint64 GameStats::increment(const QString &name,qint64 amount){if(!safeMetricName(name))return 0;const qint64 v=saturatingAdd(counter(name),amount);setCounter(name,v);return counter(name);}
qint64 GameStats::gamesPlayed() const{return m_data.value(QStringLiteral("gamesPlayed"),0).toLongLong();}
qint64 GameStats::totalTimeMs() const{return m_data.value(QStringLiteral("totalTimeMs"),0).toLongLong();}
void GameStats::stopActiveSegment()
{
    if (!m_session.isValid()) return;
    m_activeNs = saturatingAdd(m_activeNs, m_session.nsecsElapsed());
    m_session.invalidate();
}
void GameStats::updateSessionTimer()
{
    if (!m_sessionActive || m_paused || m_backgrounded) {
        stopActiveSegment();
    } else if (!m_session.isValid()) {
        m_session.start();
    }
}
void GameStats::startSession()
{
    if (m_gameId.isEmpty() || m_sessionActive) return;
    m_sessionActive = true;
    m_activeNs = 0;
    if (canInsertSessionField(m_data, QStringLiteral("gamesPlayed")))
        m_data.insert(QStringLiteral("gamesPlayed"), saturatingAdd(gamesPlayed(), 1));
    updateSessionTimer();
    persist();
    emit changed();
}
void GameStats::pauseSession() { m_paused = true; updateSessionTimer(); }
void GameStats::resumeSession() { m_paused = false; updateSessionTimer(); }
void GameStats::backgroundSession() { m_backgrounded = true; updateSessionTimer(); }
void GameStats::foregroundSession() { m_backgrounded = false; updateSessionTimer(); }
void GameStats::endSession()
{
    stopActiveSegment();
    const bool counted = m_sessionActive && !m_gameId.isEmpty();
    m_sessionActive = false;
    m_paused = false;
    m_backgrounded = false;
    if (counted && canInsertSessionField(m_data, QStringLiteral("totalTimeMs")))
        m_data.insert(QStringLiteral("totalTimeMs"), saturatingAdd(totalTimeMs(), m_activeNs / 1000000));
    m_activeNs = 0;
    if (counted) { persist(); emit changed(); }
}
