// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "GameI18n.h"
#include <QPointer>

// Use the host's bounded locale cache while the external engine is active.
class GameI18nSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString gameId READ gameId NOTIFY changed)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString defaultLocale READ defaultLocale NOTIFY changed)
    Q_PROPERTY(bool ready READ ready CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QStringList locales READ locales NOTIFY changed)
public:
    GameI18nSession(GameI18n *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameI18n::changed, this, &GameI18nSession::changed);
        connect(host, &GameI18n::languageChanged, this, &GameI18nSession::languageChanged);
        connect(host, &GameI18n::missingKey, this, &GameI18nSession::missingKey);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }
    QString gameId() const { return m_host ? m_host->gameId() : QString{}; }
    QString language() const { return m_host ? m_host->language() : QString{}; }
    QString defaultLocale() const { return m_host ? m_host->defaultLocale() : QString{}; }
    bool ready() const { return m_host && m_host->ready(); }
    QString version() const { return m_host ? m_host->version() : QString{}; }
    QStringList locales() const { return m_host ? m_host->locales() : QStringList{}; }
    Q_INVOKABLE QStringList capabilities() const { return m_host ? m_host->capabilities() : QStringList{}; }
    Q_INVOKABLE bool hasKey(const QString &key) const { return m_host && m_host->hasKey(key); }
    Q_INVOKABLE QString text(const QString &key, const QString &fallback = QString{})
    {
        return m_host ? m_host->text(key, fallback) : (fallback.isEmpty() ? key : fallback);
    }
    Q_INVOKABLE QString format(const QString &key, const QVariantMap &arguments, const QString &fallback = QString{})
    {
        return m_host ? m_host->format(key, arguments, fallback) : text(key, fallback);
    }
    Q_INVOKABLE QString plural(const QString &key, qint64 count, const QString &fallback = QString{})
    {
        return m_host ? m_host->plural(key, count, fallback) : text(key, fallback);
    }
public slots:
    void setLanguage(const QString &language) { if (m_host) m_host->setLanguage(language); }
signals:
    void changed();
    void languageChanged();
    void missingKey(const QString &key, const QString &locale);
private:
    QPointer<GameI18n> m_host;
};
