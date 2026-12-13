// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once

#include <QObject>
#include <QSettings>
#include <QVariant>

class SettingsManager final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool soundEnabled READ soundEnabled WRITE setSoundEnabled NOTIFY soundEnabledChanged)
    Q_PROPERTY(qreal soundVolume READ soundVolume WRITE setSoundVolume NOTIFY soundVolumeChanged)
    Q_PROPERTY(bool animationsEnabled READ animationsEnabled WRITE setAnimationsEnabled NOTIFY animationsEnabledChanged)

public:
    explicit SettingsManager(QObject *parent = nullptr);
    explicit SettingsManager(const QString &fileName, QObject *parent = nullptr);

    bool soundEnabled() const;
    qreal soundVolume() const;
    bool animationsEnabled() const;
    bool fitsGameQuota(const QString &gameId, const QString &key, const QVariant &candidate) const;

    Q_INVOKABLE QVariant value(const QString &key) const;
    Q_INVOKABLE QVariant value(const QString &key, const QVariant &fallback) const;
    Q_INVOKABLE void setValue(const QString &key, const QVariant &value);
    Q_INVOKABLE bool contains(const QString &key) const;
    Q_INVOKABLE void remove(const QString &key);

public slots:
    void setSoundEnabled(bool enabled);
    void setSoundVolume(qreal volume);
    void setAnimationsEnabled(bool enabled);

signals:
    void soundEnabledChanged();
    void soundVolumeChanged();
    void animationsEnabledChanged();

private:
    mutable QSettings m_settings;
};
