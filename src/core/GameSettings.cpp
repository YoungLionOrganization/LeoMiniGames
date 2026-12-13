// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameSettings.h"
#include "SettingsManager.h"
#include <QRegularExpression>
#include <QDataStream>
#include <QIODevice>
#include <QJSValue>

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
    const QString activeGame = m_gameId;
    QVariant snapshot = value;
    if (value.metaType() == QMetaType::fromType<QJSValue>())
        snapshot = value.value<QJSValue>().toVariant();
    if (activeGame != m_gameId) return;
    const qint64 bytes = valueBytes(snapshot);
    if (bytes < 0) {
        emit writeRejected(key, QStringLiteral("Settings value exceeds complexity or size limit."));
        return;
    }
    const QString group = QStringLiteral("games/%1/settings").arg(activeGame);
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
    if (!m_settings->setValue(full, snapshot)) {
        emit persistenceFailed();
        return;
    }
    emit valueChanged(key, snapshot);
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
    if (!m_settings->remove(full)) {
        emit persistenceFailed();
        return;
    }
    emit valueChanged(key, QVariant{});
}

void GameSettings::clear()
{
    if (m_gameId.isEmpty() || !m_settings)
        return;
    if (!m_settings->remove(QStringLiteral("games/%1/settings").arg(m_gameId))) {
        emit persistenceFailed();
        return;
    }
}

void GameSettings::activate(const QString &gameId, const QVariantMap &schema)
{
    if (m_gameId == gameId && m_schema == schema)
        return;
    m_gameId = gameId;
    m_schema = schema;
    emit gameChanged();
}
