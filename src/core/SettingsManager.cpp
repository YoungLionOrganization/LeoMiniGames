// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "SettingsManager.h"

#include <QtGlobal>
#include <cmath>

SettingsManager::SettingsManager(QObject *parent) : QObject(parent)
{
}

SettingsManager::SettingsManager(const QString &fileName, QObject *parent)
    : QObject(parent), m_settings(fileName, QSettings::IniFormat)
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

void SettingsManager::setValue(const QString &key, const QVariant &value)
{
    m_settings.setValue(key, value);
}

bool SettingsManager::contains(const QString &key) const
{
    return m_settings.contains(key);
}

void SettingsManager::remove(const QString &key)
{
    m_settings.remove(key);
}

void SettingsManager::setSoundEnabled(bool enabled)
{
    if (enabled == soundEnabled())
        return;
    m_settings.setValue(QStringLiteral("audio/enabled"), enabled);
    emit soundEnabledChanged();
}

void SettingsManager::setSoundVolume(qreal volume)
{
    volume = std::isfinite(volume) ? qBound<qreal>(0.0, volume, 1.0) : 0.0;
    if (qFuzzyCompare(volume, soundVolume()))
        return;
    m_settings.setValue(QStringLiteral("audio/volume"), volume);
    emit soundVolumeChanged();
}

void SettingsManager::setAnimationsEnabled(bool enabled)
{
    if (enabled == animationsEnabled())
        return;
    m_settings.setValue(QStringLiteral("ui/animations"), enabled);
    emit animationsEnabledChanged();
}

namespace {
constexpr int MaxKeys = 256;
constexpr int MaxValueBytes = 16 * 1024;
constexpr int MaxTotalBytes = 256 * 1024;

struct SettingBudget {
    int remaining = MaxValueBytes;
    int nodes = 1024;

    bool charge(const QVariant &value, int depth = 0)
    {
        if (depth > 16 || --nodes < 0 || (remaining -= 8) < 0) return false;
        switch (value.typeId()) {
        case QMetaType::Bool:
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::LongLong:
        case QMetaType::ULongLong:
        case QMetaType::Float:
        case QMetaType::Double:
            return true;
        case QMetaType::QString:
            return text(value.toString());
        case QMetaType::QByteArray: {
            const auto size = value.toByteArray().size();
            if (size > remaining) return false;
            remaining -= int(size);
            return true;
        }
        case QMetaType::QStringList: {
            const auto list = value.toStringList();
            if (list.size() > nodes) return false;
            for (const auto &item : list)
                if (!charge(item, depth + 1)) return false;
            return true;
        }
        case QMetaType::QVariantList: {
            const auto list = value.toList();
            if (list.size() > nodes) return false;
            for (const auto &item : list)
                if (!charge(item, depth + 1)) return false;
            return true;
        }
        case QMetaType::QVariantMap: {
            const auto map = value.toMap();
            if (map.size() > nodes) return false;
            for (auto it = map.cbegin(); it != map.cend(); ++it)
                if (!text(it.key()) || !charge(it.value(), depth + 1)) return false;
            return true;
        }
        default:
            return false;
        }
    }

    bool text(const QString &s)
    {
        if (s.size() > remaining / 2) return false;
        remaining -= 2 * int(s.size());
        return true;
    }
};
}

bool SettingsManager::fitsGameQuota(const QString &gameId, const QString &key, const QVariant &candidate) const
{
    if (gameId.isEmpty() || key.isEmpty() || key.size() > 192) return false;
    SettingBudget proposed;
    if (!proposed.charge(candidate)) return false;
    const QString group = QStringLiteral("games/%1/settings").arg(gameId);
    m_settings.beginGroup(group);
    const auto keys = m_settings.allKeys();
    m_settings.endGroup();
    if (keys.size() > MaxKeys || (keys.size() == MaxKeys && !keys.contains(key))) return false;
    int remaining = MaxTotalBytes - int(key.size()) - (MaxValueBytes - proposed.remaining);
    for (const auto &other : keys) {
        if (other == key) continue;
        SettingBudget existing;
        if (other.size() > 192 || !existing.charge(m_settings.value(group + QLatin1Char('/') + other)))
            return false;
        remaining -= int(other.size()) + MaxValueBytes - existing.remaining;
        if (remaining < 0) return false;
    }
    return true;
}
