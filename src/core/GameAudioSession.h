// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "GameAudio.h"
#include <QPointer>

// Playback stays on the host so lifecycle signals and diagnostics use one mixer.
class GameAudioSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready CONSTANT)
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
public:
    GameAudioSession(GameAudio *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameAudio::audioError, this, &GameAudioSession::audioError);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    bool ready() const { return m_host && m_host->ready(); }
    bool available() const { return m_host && m_host->available(); }
    QString version() const { return m_host ? m_host->version() : QString{}; }
    Q_INVOKABLE QStringList capabilities() const { return m_host ? m_host->capabilities() : QStringList{}; }
    Q_INVOKABLE void playEffect(const QUrl &url, qreal gain = 1.0, const QString &group = QStringLiteral("sfx"))
    {
        if (m_host) m_host->playEffect(url, gain, group);
    }
    Q_INVOKABLE void preload(const QUrl &url, qreal gain = 1.0) { if (m_host) m_host->preload(url, gain); }
    Q_INVOKABLE void playMusic(const QUrl &url, bool loop = true, const QString &group = QStringLiteral("music"))
    {
        if (m_host) m_host->playMusic(url, loop, group);
    }
    Q_INVOKABLE void stopMusic() { if (m_host) m_host->stopMusic(); }
    Q_INVOKABLE void pauseAll() { if (m_host) m_host->pauseAll(); }
    Q_INVOKABLE void resumeAll() { if (m_host) m_host->resumeAll(); }
    Q_INVOKABLE qreal volume(const QString &group) const { return m_host ? m_host->volume(group) : 0.0; }
    Q_INVOKABLE void setVolume(const QString &group, qreal value) { if (m_host) m_host->setVolume(group, value); }
signals:
    void audioError(const QString &message, const QString &source);
private:
    QPointer<GameAudio> m_host;
};
