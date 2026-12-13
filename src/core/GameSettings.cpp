// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameSettings.h"
#include "SettingsManager.h"
#include <QRegularExpression>
#include <cmath>

namespace {
bool numeric(const QVariant &value)
{
    switch (value.typeId()) {
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
    case QMetaType::Double:
    case QMetaType::Float:
        return std::isfinite(value.toDouble());
    default:
        return false;
    }
}

bool matches(const QVariantMap &rule, const QVariant &value)
{
    const QString type = rule.value(QStringLiteral("type")).toString();
    if (type == QStringLiteral("bool") || type == QStringLiteral("boolean"))
        return value.typeId() == QMetaType::Bool;
    if (type == QStringLiteral("string")) return value.typeId() == QMetaType::QString;
    if (type == QStringLiteral("enum")) {
        const auto choices = rule.value(QStringLiteral("values")).toList();
        for (const auto &choice : choices) {
            if (numeric(choice) && numeric(value) && choice == value) return true;
            if ((choice.typeId() == QMetaType::QString || choice.typeId() == QMetaType::Bool)
                && choice.metaType() == value.metaType() && choice == value) return true;
        }
        return false;
    }
    const bool integer = type == QStringLiteral("integer") || type == QStringLiteral("int");
    if ((!integer && type != QStringLiteral("number")) || !numeric(value)) return false;
    const double n = value.toDouble();
    if (integer && std::trunc(n) != n) return false;
    for (const QString &key : {QStringLiteral("min"), QStringLiteral("minimum"),
                               QStringLiteral("max"), QStringLiteral("maximum")}) {
        if (!rule.contains(key)) continue;
        const QVariant bound = rule.value(key);
        if (!numeric(bound)) return false;
        if (key.startsWith(QStringLiteral("min")) ? n < bound.toDouble() : n > bound.toDouble())
            return false;
    }
    return true;
}

bool accepts(const QVariantMap &schema, const QString &key, const QVariant &value)
{
    if (schema.isEmpty()) return true; // Legacy packages without a declaration.
    const auto metadata = schema.value(QStringLiteral("$schema")).toMap();
    if (schema.contains(QStringLiteral("$schema"))) {
        const auto version = metadata.value(QStringLiteral("version"));
        if (!numeric(version) || version.toDouble() != 1.0) return false;
    }
    const auto rule = schema.value(key).toMap();
    const QString fallback = QStringLiteral("default");
    return (!rule.contains(fallback) || matches(rule, rule.value(fallback))) && matches(rule, value);
}
}


GameSettings::GameSettings(SettingsManager *settings, QObject *parent) : QObject(parent), m_settings(settings) {}
QString GameSettings::gameId() const { return m_gameId; }
QVariantMap GameSettings::schema() const { return m_schema; }

bool GameSettings::safeKey(const QString &key)
{
    static const QRegularExpression rx(QStringLiteral("^[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*$"));
    return rx.match(key).hasMatch();
}

QString GameSettings::namespaced(const QString &key) const
{
    if (m_gameId.isEmpty() || !safeKey(key))
        return QString{};
    return QStringLiteral("games/%1/settings/%2").arg(m_gameId, key);
}

QVariant GameSettings::value(const QString &key) const
{
    return value(key, QVariant{});
}

QVariant GameSettings::value(const QString &key, const QVariant &fallback) const
{
    const QString full = namespaced(key);
    return full.isEmpty() || !m_settings ? fallback : m_settings->value(full, fallback);
}

void GameSettings::setValue(const QString &key, const QVariant &value)
{
    const QString full = namespaced(key);
    if (full.isEmpty() || !m_settings)
        return;
    if (!accepts(m_schema, key, value)) {
        emit schemaRejected(key);
        return;
    }
    m_settings->setValue(full, value);
    emit valueChanged(key, value);
}

bool GameSettings::contains(const QString &key) const
{
    const QString full = namespaced(key);
    return !full.isEmpty() && m_settings && m_settings->contains(full);
}

void GameSettings::remove(const QString &key)
{
    const QString full = namespaced(key);
    if (full.isEmpty() || !m_settings)
        return;
    m_settings->remove(full);
    emit valueChanged(key, QVariant{});
}

void GameSettings::clear()
{
    if (m_gameId.isEmpty() || !m_settings)
        return;
    m_settings->remove(QStringLiteral("games/%1/settings").arg(m_gameId));
}

void GameSettings::activate(const QString &gameId, const QVariantMap &schema)
{
    if (m_gameId == gameId && m_schema == schema)
        return;
    m_gameId = gameId;
    m_schema = schema;
    emit gameChanged();
}
