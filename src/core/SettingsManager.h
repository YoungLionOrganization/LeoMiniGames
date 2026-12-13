// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once

#include <QObject>
#include <QSettings>
#include <QVariant>
#include <QStringList>

class SettingsManager final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool commitFailed READ commitFailed NOTIFY commitStatusChanged)
    Q_PROPERTY(bool soundEnabled READ soundEnabled WRITE setSoundEnabled NOTIFY soundEnabledChanged)
    Q_PROPERTY(qreal soundVolume READ soundVolume WRITE setSoundVolume NOTIFY soundVolumeChanged)
    Q_PROPERTY(bool animationsEnabled READ animationsEnabled WRITE setAnimationsEnabled NOTIFY animationsEnabledChanged)

public:
    explicit SettingsManager(QObject *parent = nullptr);
    explicit SettingsManager(const QString &fileName, QObject *parent = nullptr);

    bool soundEnabled() const;
    qreal soundVolume() const;
    bool animationsEnabled() const;

    Q_INVOKABLE QVariant value(const QString &key) const;
    Q_INVOKABLE QVariant value(const QString &key, const QVariant &fallback) const;
    bool commitFailed() const { return m_commitFailed; }
    Q_INVOKABLE bool setValue(const QString &key, const QVariant &value);
    Q_INVOKABLE bool contains(const QString &key) const;
    Q_INVOKABLE bool remove(const QString &key);
    QStringList keysUnder(const QString &group) const;

public slots:
    void setSoundEnabled(bool enabled);
    void setSoundVolume(qreal volume);
    void setAnimationsEnabled(bool enabled);

signals:
    void commitStatusChanged();
    void soundEnabledChanged();
    void soundVolumeChanged();
    void animationsEnabledChanged();

private:
    bool commit(const QString &key, const QVariant *value);
    bool m_commitFailed = false;
    QString m_fileName;
    mutable QSettings m_settings;
};
