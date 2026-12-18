// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "GameSettings.h"
#include <QPointer>

class GameSettingsSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString gameId READ gameId NOTIFY gameChanged)
    Q_PROPERTY(QVariantMap schema READ schema NOTIFY gameChanged)
public:
    GameSettingsSession(GameSettings *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameSettings::gameChanged, this, &GameSettingsSession::gameChanged);
        connect(host, &GameSettings::valueChanged, this, &GameSettingsSession::valueChanged);
        connect(host, &GameSettings::persistenceFailed, this, &GameSettingsSession::persistenceFailed);
        connect(host, &GameSettings::writeRejected, this, &GameSettingsSession::writeRejected);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    QString gameId() const { return m_host ? m_host->gameId() : QString{}; }
    QVariantMap schema() const { return m_host ? m_host->schema() : QVariantMap{}; }
    Q_INVOKABLE QVariant value(const QString &key) const { return m_host ? m_host->value(key) : QVariant{}; }
    Q_INVOKABLE QVariant value(const QString &key, const QVariant &fallback) const
    {
        return m_host ? m_host->value(key, fallback) : fallback;
    }
    Q_INVOKABLE void setValue(const QString &key, const QVariant &value) { if (m_host) m_host->setValue(key, value); }
    Q_INVOKABLE bool contains(const QString &key) const { return m_host && m_host->contains(key); }
    Q_INVOKABLE void remove(const QString &key) { if (m_host) m_host->remove(key); }
    Q_INVOKABLE void clear() { if (m_host) m_host->clear(); }
signals:
    void gameChanged();
    void valueChanged(const QString &key, const QVariant &value);
    void persistenceFailed();
    void writeRejected(const QString &key, const QString &reason);
private:
    QPointer<GameSettings> m_host;
};
