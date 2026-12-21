// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <functional>

class GameLifecycle;

class GameClock final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(double timeScale READ timeScale WRITE setTimeScale NOTIFY timeScaleChanged)
public:
    explicit GameClock(QObject *parent = nullptr);
    // Optional monotonic nanosecond source for deterministic testing.
    GameClock(QObject *parent, std::function<qint64()> nowNs);
    void bindLifecycle(GameLifecycle &lifecycle);
    bool paused() const;
    double timeScale() const;
    void setTimeScale(double scale);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE qint64 elapsedMs() const;
    Q_INVOKABLE double elapsedSeconds() const;
signals:
    void pausedChanged();
    void timeScaleChanged();
private:
    QElapsedTimer m_timer;
    qint64 nowNs() const;
    void accumulate();
    std::function<qint64()> m_nowNs;
    qint64 m_segmentStartNs = 0;
    double m_accumulatedMs = 0;
    bool m_paused = false;
    double m_timeScale = 1.0;
};
