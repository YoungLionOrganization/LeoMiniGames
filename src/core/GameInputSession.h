// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "GameInput.h"

// Only the host installs an application event filter and owns physical keys.
class GameInputSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
public:
    GameInputSession(GameInput *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameInput::actionPressed, this, &GameInputSession::actionPressed);
        connect(host, &GameInput::actionReleased, this, &GameInputSession::actionReleased);
        connect(host, &GameInput::actionValueChanged, this, &GameInputSession::actionValueChanged);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    bool ready() const { return m_host && m_host->ready(); }
    QString version() const { return m_host ? m_host->version() : QString{}; }
    Q_INVOKABLE void press(const QString &action, qreal value = 1.0) { if (m_host) m_host->press(action, value); }
    Q_INVOKABLE void release(const QString &action) { if (m_host) m_host->release(action); }
    Q_INVOKABLE void setValue(const QString &action, qreal value) { if (m_host) m_host->setValue(action, value); }
    Q_INVOKABLE void setSourceValue(QObject *source, const QString &action, qreal value)
    {
        if (m_host) m_host->setSourceValue(source, action, value);
    }
    Q_INVOKABLE void releaseSource(QObject *source) { if (m_host) m_host->releaseSource(source); }
    Q_INVOKABLE bool isPressed(const QString &action) const { return m_host && m_host->isPressed(action); }
    Q_INVOKABLE qreal value(const QString &action) const { return m_host ? m_host->value(action) : 0.0; }
    Q_INVOKABLE bool handleKey(int key, quint32 nativeScanCode, const QString &text, bool pressed, bool autoRepeat = false)
    {
        return m_host && m_host->handleKey(key, nativeScanCode, text, pressed, autoRepeat);
    }
    Q_INVOKABLE QString actionForKey(int key, quint32 nativeScanCode, const QString &text) const
    {
        return m_host ? m_host->actionForKey(key, nativeScanCode, text) : QString{};
    }
    Q_INVOKABLE QStringList capabilities() const { return m_host ? m_host->capabilities() : QStringList{}; }
    Q_INVOKABLE void reset() { if (m_host) m_host->reset(); }
    Q_INVOKABLE void setFocusRoot(QObject *root) { if (m_host) m_host->setFocusRoot(root); }
signals:
    void actionPressed(const QString &action, qreal value);
    void actionReleased(const QString &action);
    void actionValueChanged(const QString &action, qreal value);
private:
    QPointer<GameInput> m_host;
};
