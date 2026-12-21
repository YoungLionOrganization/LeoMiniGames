// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameClock.h"
#include "GameLifecycle.h"
#include <QtGlobal>
#include <cmath>
#include <limits>
#include <utility>

GameClock::GameClock(QObject *parent) : GameClock(parent, {}) {}
GameClock::GameClock(QObject *parent, std::function<qint64()> now)
    : QObject(parent), m_nowNs(std::move(now))
{
    m_timer.start();
    m_segmentStartNs = nowNs();
}
void GameClock::bindLifecycle(GameLifecycle &lifecycle)
{
    QObject::connect(&lifecycle, &GameLifecycle::started, this, &GameClock::reset);
    QObject::connect(&lifecycle, &GameLifecycle::paused, this, &GameClock::pause);
    QObject::connect(&lifecycle, &GameLifecycle::resumed, this, &GameClock::resume);
    QObject::connect(&lifecycle, &GameLifecycle::closed, this, &GameClock::pause);
    QObject::connect(&lifecycle, &GameLifecycle::unloaded, this, &GameClock::pause);
}
qint64 GameClock::nowNs() const { return m_nowNs ? m_nowNs() : m_timer.nsecsElapsed(); }
void GameClock::accumulate()
{
    const qint64 now = nowNs();
    m_accumulatedMs += (now - m_segmentStartNs) / 1000000.0 * m_timeScale;
    m_segmentStartNs = now;
}
bool GameClock::paused() const { return m_paused; }
double GameClock::timeScale() const { return m_timeScale; }
void GameClock::setTimeScale(double scale)
{
    if (!std::isfinite(scale)) return;
    scale = qBound(0.0, scale, 8.0);
    if (qFuzzyCompare(m_timeScale, scale)) return;
    if (!m_paused) accumulate();
    m_timeScale = scale;
    emit timeScaleChanged();
}
void GameClock::reset()
{
    m_accumulatedMs = 0;
    m_segmentStartNs = nowNs();
    if (m_paused) { m_paused = false; emit pausedChanged(); }
    if (m_timeScale != 1.0) { m_timeScale = 1.0; emit timeScaleChanged(); }
}
void GameClock::pause()
{
    if (m_paused) return;
    accumulate();
    m_paused = true;
    emit pausedChanged();
}
void GameClock::resume()
{
    if (!m_paused) return;
    m_segmentStartNs = nowNs();
    m_paused = false;
    emit pausedChanged();
}
qint64 GameClock::elapsedMs() const
{
    const double total = m_accumulatedMs + (m_paused ? 0.0
        : (nowNs() - m_segmentStartNs) / 1000000.0 * m_timeScale);
    if (total >= static_cast<double>(std::numeric_limits<qint64>::max()))
        return std::numeric_limits<qint64>::max();
    return static_cast<qint64>(total);
}
double GameClock::elapsedSeconds() const { return elapsedMs() / 1000.0; }
