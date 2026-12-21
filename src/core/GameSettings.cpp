// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameSettings.h"
#include "SettingsManager.h"
#include <QRegularExpression>
#include <QJsonObject>
#include <QDataStream>
#include <QIODevice>
#include <QJSValue>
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


namespace {
constexpr qsizetype kMaxKeyChars = 128;
constexpr qsizetype kMaxEntries = 256;
constexpr qint64 kMaxValueBytes = 64 * 1024;
constexpr qint64 kMaxNamespaceBytes = 1024 * 1024;

// Count serialized bytes without allocating a serialized copy. Preflight
// common nested variants before streaming so excessive nesting and wide
// containers cannot recurse or iterate without a bound.
class CountingDevice final : public QIODevice {
public:
    CountingDevice() { open(QIODevice::WriteOnly); }
    qint64 count = 0;
protected:
    qint64 readData(char *, qint64) override { return -1; }
    qint64 writeData(const char *, qint64 n) override {
        if (n < 0 || n > kMaxValueBytes - count) return -1;
        count += n;
        return n;
    }
};

bool preflight(const QVariant &value, int depth, qsizetype &nodes)
{
    if (depth > 32 || ++nodes > 8192) return false;
    if (!value.isValid()) return true;
    switch (value.typeId()) {
    case QMetaType::QString:
        return value.toString().size() <= kMaxValueBytes / 2;
    case QMetaType::QByteArray:
        return value.toByteArray().size() <= kMaxValueBytes;
    case QMetaType::QStringList: {
        const auto list = value.toStringList();
        if (list.size() > 8192 - nodes) return false;
        for (const auto &item : list)
            if (!preflight(item, depth+1, nodes)) return false;
        return true;
    }
    case QMetaType::QVariantList: {
        const auto list = value.toList();
        if (list.size() > 8192 - nodes) return false;
        for (const auto &item : list)
            if (!preflight(item, depth+1, nodes)) return false;
        return true;
    }
    case QMetaType::QVariantMap: {
        const auto map = value.toMap();
        if (map.size() > 8192 - nodes) return false;
        for (auto it = map.cbegin(); it != map.cend(); ++it)
            if (it.key().size() > kMaxValueBytes/2 || !preflight(it.value(), depth+1, nodes)) return false;
        return true;
    }
    case QMetaType::QVariantHash: {
        const auto map = value.toHash();
        if (map.size() > 8192 - nodes) return false;
        for (auto it = map.cbegin(); it != map.cend(); ++it)
            if (it.key().size() > kMaxValueBytes/2 || !preflight(it.value(), depth+1, nodes)) return false;
        return true;
    }
    default:
        return value.metaType().hasRegisteredDataStreamOperators();
    }
}

qint64 valueBytes(const QVariant &value)
{
    qsizetype nodes = 0;
    if (!preflight(value, 0, nodes)) return -1;
    CountingDevice device;
    QDataStream stream(&device);
    stream.setVersion(QDataStream::Qt_6_0);
    stream << value;
    return stream.status() == QDataStream::Ok ? device.count : -1;
}
}

GameSettings::GameSettings(SettingsManager *settings, QObject *parent) : QObject(parent), m_settings(settings) {}
QString GameSettings::gameId() const { return m_gameId; }
QVariantMap GameSettings::schema() const { return m_schema; }

bool GameSettings::safeKey(const QString &key)
{
    static const QRegularExpression rx(QStringLiteral("\\A[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*\\z"));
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
    if (full.isEmpty() || !m_settings || key.size() > kMaxKeyChars) {
        emit writeRejected(key, QStringLiteral("Invalid or oversized settings key."));
        return;
    }
    const auto generation = m_generation;
    QVariant snapshot = value;
    if (value.metaType() == QMetaType::fromType<QJSValue>())
        snapshot = value.value<QJSValue>().toVariant();
    if (generation != m_generation) return;
    if (!accepts(m_schema, key, snapshot)) {
        emit writeRejected(key, QStringLiteral("Value does not match the settings schema."));
        return;
    }
    const qint64 bytes = valueBytes(snapshot);
    if (bytes < 0) {
        emit writeRejected(key, QStringLiteral("Settings value exceeds complexity or size limit."));
        return;
    }
    const QString group = QStringLiteral("games/%1/settings").arg(m_gameId);
    const auto keys = m_settings->keysUnder(group);
    const bool existing = keys.contains(key);
    if (keys.size() + (existing ? 0 : 1) > kMaxEntries) {
        emit writeRejected(key, QStringLiteral("Game settings entry quota exceeded."));
        return;
    }
    qint64 total = bytes + key.size()*2;
    for (const auto &storedKey : keys) {
        if (storedKey == key) continue;
        const qint64 stored = valueBytes(m_settings->value(group + QLatin1Char('/') + storedKey));
        if (stored < 0 || storedKey.size() > kMaxKeyChars ||
            stored + storedKey.size()*2 > kMaxNamespaceBytes-total) {
            emit writeRejected(key, QStringLiteral("Game settings byte quota exceeded."));
            return;
        }
        total += stored + storedKey.size()*2;
    }
    // commitStatusChanged can synchronously retire and reopen the same game.
    const bool committed = m_settings->setValue(full, snapshot);
    if (generation != m_generation) return;
    if (committed) emit valueChanged(key, snapshot);
    else emit persistenceFailed();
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
    const auto generation = m_generation;
    const bool committed = m_settings->remove(full);
    if (generation != m_generation) return;
    if (committed) emit valueChanged(key, QVariant{});
    else emit persistenceFailed();
}

void GameSettings::clear()
{
    if (m_gameId.isEmpty() || !m_settings)
        return;
    const auto generation = m_generation;
    const bool committed = m_settings->remove(QStringLiteral("games/%1/settings").arg(m_gameId));
    if (!committed && generation == m_generation) emit persistenceFailed();
}

void GameSettings::activate(const QString &gameId, const QVariantMap &schema)
{
    // QVariant equality coerces numeric-looking strings, but manifest rules
    // distinguish JSON types even inside an enum or the version declaration.
    if (m_gameId == gameId && QJsonObject::fromVariantMap(m_schema) == QJsonObject::fromVariantMap(schema))
        return;
    m_gameId = gameId;
    m_schema = schema;
    ++m_generation;
    emit gameChanged();
}
