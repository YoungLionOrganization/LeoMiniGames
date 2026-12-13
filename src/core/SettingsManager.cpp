// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "SettingsManager.h"

#include <QtGlobal>
#include <cmath>
#include <optional>

SettingsManager::SettingsManager(QObject *parent) : QObject(parent)
{
}

SettingsManager::SettingsManager(const QString &fileName, QObject *parent)
    : QObject(parent), m_fileName(fileName), m_settings(fileName, QSettings::IniFormat)
{
}

bool SettingsManager::soundEnabled() const
{
    return m_settings.value(QStringLiteral("audio/enabled"), true).toBool();
}

qreal SettingsManager::soundVolume() const
{
    const qreal volume = m_settings.value(QStringLiteral("audio/volume"), 0.72).toReal();
    return std::isfinite(volume) ? qBound<qreal>(0.0, volume, 1.0) : 0.0;
}

bool SettingsManager::animationsEnabled() const
{
    return m_settings.value(QStringLiteral("ui/animations"), true).toBool();
}

QVariant SettingsManager::value(const QString &key) const
{
    return value(key, QVariant{});
}

QVariant SettingsManager::value(const QString &key, const QVariant &fallback) const
{
    return m_settings.value(key, fallback);
}

bool SettingsManager::commit(const QString &key, const QVariant *value)
{
    if (!m_settings.isWritable()) {
        if (!m_commitFailed) {
            m_commitFailed = true;
            emit commitStatusChanged();
        }
        return false;
    }
    // QSettings retains its first error. A fresh writer lets a retry report its own status.
    std::optional<QSettings> storage;
    QSettings &writer = m_fileName.isEmpty()
        ? storage.emplace()
        : storage.emplace(m_fileName, QSettings::IniFormat);
    writer.setFallbacksEnabled(false);
    QVariantMap previous;
    if (writer.contains(key)) previous.insert(key, writer.value(key));
    if (!value || previous.isEmpty()) {
        writer.beginGroup(key);
        const auto children = writer.allKeys();
        writer.endGroup();
        for (const auto &child : children) {
            const auto full = key.isEmpty() ? child : key + QLatin1Char('/') + child;
            previous.insert(full, writer.value(full));
        }
    }
    if (value) writer.setValue(key, *value);
    else writer.remove(key);
    writer.sync();
    const bool failed = writer.status() != QSettings::NoError;
    if (failed) {
        // QSettings instances share cached changes, even after an unsuccessful sync.
        if (value && !previous.contains(key)) writer.remove(key);
        for (auto it = previous.cbegin(); it != previous.cend(); ++it)
            writer.setValue(it.key(), it.value());
        writer.sync();
    }
    if (m_commitFailed != failed) {
        m_commitFailed = failed;
        emit commitStatusChanged();
    }
    return !failed;
}

bool SettingsManager::setValue(const QString &key, const QVariant &value)
{
    return commit(key, &value);
}

bool SettingsManager::contains(const QString &key) const
{
    return m_settings.contains(key);
}

bool SettingsManager::remove(const QString &key)
{
    return commit(key, nullptr);
}

QStringList SettingsManager::keysUnder(const QString &group) const
{
    m_settings.beginGroup(group);
    const auto keys = m_settings.allKeys();
    m_settings.endGroup();
    return keys;
}

void SettingsManager::setSoundEnabled(bool enabled)
{
    if (enabled == soundEnabled())
        return;
    if (!setValue(QStringLiteral("audio/enabled"), enabled)) return;
    emit soundEnabledChanged();
}

void SettingsManager::setSoundVolume(qreal volume)
{
    volume = std::isfinite(volume) ? qBound<qreal>(0.0, volume, 1.0) : 0.0;
    if (qFuzzyCompare(volume, soundVolume()))
        return;
    if (!setValue(QStringLiteral("audio/volume"), volume)) return;
    emit soundVolumeChanged();
}

void SettingsManager::setAnimationsEnabled(bool enabled)
{
    if (enabled == animationsEnabled())
        return;
    if (!setValue(QStringLiteral("ui/animations"), enabled)) return;
    emit animationsEnabledChanged();
}
