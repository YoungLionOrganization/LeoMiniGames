// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "GameViewport.h"

class GameViewportSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal safeWidth READ safeWidth NOTIFY changed)
    Q_PROPERTY(qreal safeHeight READ safeHeight NOTIFY changed)
    Q_PROPERTY(qreal safeTop READ safeTop NOTIFY changed)
    Q_PROPERTY(qreal safeBottom READ safeBottom NOTIFY changed)
    Q_PROPERTY(qreal safeLeft READ safeLeft NOTIFY changed)
    Q_PROPERTY(qreal safeRight READ safeRight NOTIFY changed)
    Q_PROPERTY(qreal density READ density NOTIFY changed)
    Q_PROPERTY(bool portrait READ portrait NOTIFY changed)
    Q_PROPERTY(bool landscape READ landscape NOTIFY changed)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
public:
    GameViewportSession(GameViewport *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameViewport::changed, this, &GameViewportSession::changed);
        connect(host, &GameViewport::nativeInsetsChanged, this, &GameViewportSession::nativeInsetsChanged);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    qreal safeWidth() const { return m_host ? m_host->safeWidth() : 1.0; }
    qreal safeHeight() const { return m_host ? m_host->safeHeight() : 1.0; }
    qreal safeTop() const { return m_host ? m_host->safeTop() : 0.0; }
    qreal safeBottom() const { return m_host ? m_host->safeBottom() : 0.0; }
    qreal safeLeft() const { return m_host ? m_host->safeLeft() : 0.0; }
    qreal safeRight() const { return m_host ? m_host->safeRight() : 0.0; }
    qreal density() const { return m_host ? m_host->density() : 1.0; }
    bool portrait() const { return m_host && m_host->portrait(); }
    bool landscape() const { return m_host && m_host->landscape(); }
    bool valid() const { return m_host && m_host->valid(); }
    Q_INVOKABLE QVariantMap windowInsets(QObject *item)
    {
        return m_host ? m_host->windowInsets(item) : QVariantMap{};
    }
    Q_INVOKABLE void update(qreal width, qreal height, qreal top = 0.0, qreal bottom = 0.0, qreal density = 1.0, qreal left = 0.0, qreal right = 0.0)
    {
        if (m_host) m_host->update(width, height, top, bottom, density, left, right);
    }
signals:
    void changed();
    void nativeInsetsChanged();
private:
    QPointer<GameViewport> m_host;
};
