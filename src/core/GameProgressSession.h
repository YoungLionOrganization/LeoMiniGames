// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "Achievements.h"
#include "GameEvents.h"
#include "GameStats.h"
#include <QPointer>

// The host remains the single writer and owns the lifecycle timer and pending retries.
class GameStatsSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString gameId READ gameId NOTIFY changed)
public:
    GameStatsSession(GameStats *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameStats::changed, this, &GameStatsSession::changed);
        connect(host, &GameStats::persistenceFailed, this, &GameStatsSession::persistenceFailed);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    QString gameId() const { return m_host ? m_host->gameId() : QString{}; }
    Q_INVOKABLE qint64 highScore() const { return m_host ? m_host->highScore() : 0; }
    Q_INVOKABLE qint64 highScore(const QString &name) const { return m_host ? m_host->highScore(name) : 0; }
    Q_INVOKABLE bool submitHighScore(qint64 score) { return m_host && m_host->submitHighScore(score); }
    Q_INVOKABLE bool submitHighScore(qint64 score, const QString &name)
    {
        return m_host && m_host->submitHighScore(score, name);
    }
    Q_INVOKABLE qint64 counter(const QString &name) const { return m_host ? m_host->counter(name) : 0; }
    Q_INVOKABLE void setCounter(const QString &name, qint64 value) { if (m_host) m_host->setCounter(name, value); }
    Q_INVOKABLE qint64 increment(const QString &name, qint64 amount = 1)
    {
        return m_host ? m_host->increment(name, amount) : 0;
    }
    Q_INVOKABLE qint64 gamesPlayed() const { return m_host ? m_host->gamesPlayed() : 0; }
    Q_INVOKABLE qint64 totalTimeMs() const { return m_host ? m_host->totalTimeMs() : 0; }
    Q_INVOKABLE bool retryPending() { return m_host && m_host->retryPending(); }
signals:
    void persistenceFailed();
    void changed();
private:
    QPointer<GameStats> m_host;
};

class AchievementsSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString gameId READ gameId NOTIFY changed)
public:
    AchievementsSession(Achievements *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &Achievements::changed, this, &AchievementsSession::changed);
        connect(host, &Achievements::unlocked, this, &AchievementsSession::unlocked);
        connect(host, &Achievements::persistenceFailed, this, &AchievementsSession::persistenceFailed);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    QString gameId() const { return m_host ? m_host->gameId() : QString{}; }
    Q_INVOKABLE bool unlock(const QString &id) { return m_host && m_host->unlock(id); }
    Q_INVOKABLE bool isUnlocked(const QString &id) const { return m_host && m_host->isUnlocked(id); }
    Q_INVOKABLE qreal progress(const QString &id) const { return m_host ? m_host->progress(id) : 0.0; }
    Q_INVOKABLE void setProgress(const QString &id, qreal progress) { if (m_host) m_host->setProgress(id, progress); }
    Q_INVOKABLE bool retryPending() { return m_host && m_host->retryPending(); }
signals:
    void persistenceFailed();
    void changed();
    void unlocked(const QString &id);
private:
    QPointer<Achievements> m_host;
};

class GameEventsSession final : public QObject
{
    Q_OBJECT
public:
    GameEventsSession(GameEvents *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameEvents::eventEmitted, this, &GameEventsSession::eventEmitted);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    Q_INVOKABLE void emitEvent(const QString &name, const QVariant &payload = QVariant{})
    {
        if (m_host) m_host->emitEvent(name, payload);
    }
signals:
    void eventEmitted(const QString &name, const QVariant &payload);
private:
    QPointer<GameEvents> m_host;
};
