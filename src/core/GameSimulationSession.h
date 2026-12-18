// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "GameClock.h"
#include "GameRandom.h"
#include <QPointer>

class GameClockSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(double timeScale READ timeScale WRITE setTimeScale NOTIFY timeScaleChanged)
public:
    GameClockSession(GameClock *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameClock::pausedChanged, this, &GameClockSession::pausedChanged);
        connect(host, &GameClock::timeScaleChanged, this, &GameClockSession::timeScaleChanged);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    bool paused() const { return !m_host || m_host->paused(); }
    double timeScale() const { return m_host ? m_host->timeScale() : 0.0; }
    void setTimeScale(double scale) { if (m_host) m_host->setTimeScale(scale); }
    Q_INVOKABLE void reset() { if (m_host) m_host->reset(); }
    Q_INVOKABLE void pause() { if (m_host) m_host->pause(); }
    Q_INVOKABLE void resume() { if (m_host) m_host->resume(); }
    Q_INVOKABLE qint64 elapsedMs() const { return m_host ? m_host->elapsedMs() : 0; }
    Q_INVOKABLE double elapsedSeconds() const { return m_host ? m_host->elapsedSeconds() : 0.0; }
signals:
    void pausedChanged();
    void timeScaleChanged();
private:
    QPointer<GameClock> m_host;
};

class GameRandomSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString state READ state WRITE setState NOTIFY stateChanged)
public:
    GameRandomSession(GameRandom *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameRandom::stateChanged, this, &GameRandomSession::stateChanged);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    QString state() const { return m_host ? m_host->state() : QString{}; }
    void setState(const QString &state) { if (m_host) m_host->setState(state); }
    Q_INVOKABLE void seed(const QString &text) { if (m_host) m_host->seed(text); }
    Q_INVOKABLE int nextInt(int minimumInclusive, int maximumInclusive)
    {
        return m_host ? m_host->nextInt(minimumInclusive, maximumInclusive) : 0;
    }
    Q_INVOKABLE double nextReal() { return m_host ? m_host->nextReal() : 0.0; }
    Q_INVOKABLE bool chance(double probability) { return m_host && m_host->chance(probability); }
    Q_INVOKABLE int pickIndex(int count) { return m_host ? m_host->pickIndex(count) : -1; }
    Q_INVOKABLE QVariantList shuffled(const QVariantList &values)
    {
        // A stateChanged handler can close the game between draws.
        QVariantList result = values;
        QPointer<GameRandomSession> guard(this);
        for (int i = result.size() - 1; i > 0 && guard && m_host; --i)
            result.swapItemsAt(i, m_host->nextInt(0, i));
        return result;
    }
signals:
    void stateChanged();
private:
    QPointer<GameRandom> m_host;
};
