// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameSave.h"
#include "AppPaths.h"
#include "PackagePaths.h"

#include <QCborMap>
#include <QCborValue>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QMutex>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QJSEngine>
#include <QJSValueIterator>
#include <limits>

namespace {
// StorageLock excludes other host processes. Serialize local writers through commit.
QRecursiveMutex saveMutation;
const QByteArray kMagic("LMGSAVE\0", 8);
constexpr quint32 kFormatVersion = 1;
constexpr qint64 kMaxSaveBytes = 32LL * 1024LL * 1024LL;

QByteArray u32be(quint32 value)
{
    QByteArray out(4, '\0');
    out[0] = static_cast<char>((value >> 24) & 0xff);
    out[1] = static_cast<char>((value >> 16) & 0xff);
    out[2] = static_cast<char>((value >> 8) & 0xff);
    out[3] = static_cast<char>(value & 0xff);
    return out;
}
quint32 readU32be(const QByteArray &b)
{
    if (b.size() != 4) return 0;
    return (static_cast<quint8>(b[0]) << 24) | (static_cast<quint8>(b[1]) << 16) |
           (static_cast<quint8>(b[2]) << 8) | static_cast<quint8>(b[3]);
}
}

GameSave::GameSave(AppPaths *paths, QObject *parent) : QObject(parent), m_paths(paths) {}
void GameSave::setEngine(QJSEngine *engine) { if (m_engine != engine) { ++m_generation; m_migrations.clear(); } m_engine = engine; }
QString GameSave::gameId() const { return m_gameId; }
QString GameSave::currentSlot() const { return m_currentSlot; }
int GameSave::schemaVersion() const { return m_schemaVersion; }
int GameSave::loadedSchemaVersion() const { return m_loadedSchemaVersion; }
QString GameSave::lastError() const { return m_lastError; }

bool GameSave::safeToken(const QString &value)
{
    static const QRegularExpression rx(QStringLiteral("^[A-Za-z0-9_.-]{1,64}\\z"));
    static const QRegularExpression device(
        QStringLiteral("^(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])(?:\\.|$)"),
        QRegularExpression::CaseInsensitiveOption);
    return rx.match(value).hasMatch() && !value.endsWith(QLatin1Char('.'))
        && !device.match(value).hasMatch();
}

namespace {
bool portableChild(const QDir &dir, const QString &name, bool directory)
{
    // Preserve legacy spelling. Even on case-sensitive volumes, refuse aliases
    // that would identify the same file after moving the data to another OS.
    if (!dir.isReadable()) return false;
    const auto entries = dir.entryList({name}, QDir::AllEntries | QDir::Hidden | QDir::System
                                      | QDir::NoDotAndDotDot, QDir::Unsorted);
    const QFileInfo child(dir, name);
    if (child.isSymLink() || child.isJunction()) return false;
    if (entries.isEmpty()) return !child.exists();
    return entries.size() == 1 && entries.first() == name
        && (directory ? child.isDir() : child.isFile())
        && PackagePaths::inside(dir.absolutePath(), child.absoluteFilePath());
}
}

QString GameSave::gameDir() const
{
    if (!m_paths || !safeToken(m_gameId)) return QString{};
    const QDir root(m_paths->saves());
    const QFileInfo info(root.absolutePath());
    if (info.isSymLink() || info.isJunction() || !portableChild(root, m_gameId, true))
        return QString{};
    const QString path = root.filePath(m_gameId);
    if (!QDir().mkpath(path) || !PackagePaths::inside(root.absolutePath(), path)) return QString{};
    return path;
}

QString GameSave::slotPath(const QString &slot) const
{
    if (!safeToken(slot)) return QString{};
    const QString base = gameDir();
    if (base.isEmpty()) return QString{};
    const QDir dir(base);
    const QString name = slot + QStringLiteral(".lmgsave");
    if (!portableChild(dir, name, false) || !portableChild(dir, name + QStringLiteral(".bak"), false))
        return QString{};
    return dir.filePath(name);
}
QString GameSave::backupPath(const QString &slot) const { const QString p = slotPath(slot); return p.isEmpty() ? QString{} : p + QStringLiteral(".bak"); }

QVariant GameSave::get(const QString &key) const { return get(key, QVariant{}); }
QVariant GameSave::get(const QString &key, const QVariant &fallback) const { return m_payload.value(key, fallback); }
namespace {
struct SnapshotBudget {
    int nodes = 100000;
    qint64 bytes = kMaxSaveBytes;

    bool key(const QString &name)
    {
        bytes -= 9;
        return name.size() <= 1024 && text(name);
    }

    bool text(const QString &s)
    {
        if (s.size() > 8 * 1024 * 1024 || s.size() > bytes) return false;
        // Count UTF-8 without allocating an encoded copy.
        for (QChar c : s) {
            bytes -= c.unicode() < 128 ? 1 : c.unicode() < 2048 ? 2 : 3;
            if (bytes < 0) return false;
        }
        return true;
    }

    bool snapshotPayload(const QJSValue &payload, QVariant *out)
    {
        // GameSave::set charges the root map's CBOR header, but counts nodes
        // and depth from its values. Allow exactly that wrapper here too.
        ++nodes;
        return snapshot(QVariant::fromValue(payload), -1, out);
    }

    bool snapshot(const QVariant &input, int depth, QVariant *out)
    {
        if (depth > 64 || nodes <= 0 || bytes < 9) return false;
        QVariant value = input;
        if (value.metaType() == QMetaType::fromType<QJSValue>()) {
            const auto js = value.value<QJSValue>();
            if (js.isQObject() || js.isCallable() || js.isError() || js.isRegExp()
                || js.isDate() || js.isQMetaObject() || js.isUrl()) return false;
            if (js.isObject()) {
                // Qt wraps native lists and byte arrays as non-Array objects.
                // Retain JS objects so ordinary maps still use the bounded walk.
                const QVariant native = js.toVariant(QJSValue::RetainJSObjects);
                if (native.typeId() == QMetaType::QVariantList || native.typeId() == QMetaType::QByteArray)
                    return snapshot(native, depth, out);
                --nodes;
                bytes -= 9;
                if (!out) return false;
                if (js.isArray()) {
                    const quint32 length = js.property(QStringLiteral("length")).toUInt();
                    if (length > quint32(nodes)) return false;
                    QVariantList list;
                    for (quint32 i = 0; i < length; ++i) {
                        QVariant item;
                        if (!snapshot(QVariant::fromValue(js.property(i)), depth + 1, &item)) return false;
                        list.append(item);
                    }
                    *out = list;
                } else {
                    QVariantMap map;
                    QJSValueIterator it(js);
                    while (it.hasNext()) {
                        it.next();
                        const QString key = it.name();
                        if (!this->key(key) || nodes <= 0) return false;
                        QVariant item;
                        if (!snapshot(QVariant::fromValue(it.value()), depth + 1, &item)) return false;
                        map.insert(key, item);
                    }
                    *out = map;
                }
                return true;
            }
            value = js.toVariant();
        }
        --nodes;
        bytes -= 9; // Maximum CBOR scalar or container header.
        switch (value.typeId()) {
        case QMetaType::QVariantMap: {
            const auto map = value.toMap();
            if (map.size() > nodes) return false;
            QVariantMap result;
            for (auto it = map.cbegin(); it != map.cend(); ++it) {
                QVariant item;
                if (!key(it.key())
                    || !snapshot(it.value(), depth + 1, out ? &item : nullptr)) return false;
                if (out) result.insert(it.key(), item);
            }
            if (out) *out = result;
            return true;
        }
        case QMetaType::QVariantList: {
            const auto list = value.toList();
            if (list.size() > nodes) return false;
            QVariantList result;
            for (const QVariant &entry : list) {
                QVariant item;
                if (!snapshot(entry, depth + 1, out ? &item : nullptr)) return false;
                if (out) result.append(item);
            }
            if (out) *out = result;
            return true;
        }
        case QMetaType::QStringList: {
            const auto strings = value.toStringList();
            if (strings.size() > nodes) return false;
            for (const auto &s : strings)
                if (!snapshot(s, depth + 1, nullptr)) return false;
            break;
        }
        case QMetaType::QString:
            if (!text(value.toString())) return false;
            break;
        case QMetaType::QByteArray:
            if ((bytes -= value.toByteArray().size()) < 0) return false;
            break;
        case QMetaType::UnknownType:
        case QMetaType::Nullptr:
        case QMetaType::Bool:
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::LongLong:
        case QMetaType::ULongLong:
        case QMetaType::Float:
        case QMetaType::Double:
            break;
        default:
            return false;
        }
        if (out) *out = value;
        return true;
    }
};
}
void GameSave::set(const QString &key, const QVariant &value)
{
    if (key.isEmpty()) return;
    const quint64 generation = m_generation;
    SnapshotBudget budget;
    budget.bytes -= 9; // Root map header.
    QVariant snapshot;
    bool ok = budget.key(key) && budget.snapshot(value, 0, &snapshot);
    if (generation != m_generation) return;
    // Getters may have changed other keys. Charge the live state after conversion.
    for (auto it = m_payload.cbegin(); ok && it != m_payload.cend(); ++it) {
        if (it.key() == key) continue;
        ok = budget.key(it.key())
            && budget.snapshot(it.value(), 0, nullptr);
    }
    if (!ok) { setError(QStringLiteral("Unsupported save value or snapshot limit exceeded.")); return; }
    if (!m_payload.contains(key) || m_payload.value(key) != snapshot) {
        m_payload.insert(key, snapshot); m_dirty = true;
    }
}
void GameSave::remove(const QString &key) { if (m_payload.remove(key) > 0) m_dirty = true; }
bool GameSave::contains(const QString &key) const { return m_payload.contains(key); }
void GameSave::clearMemory() { if (!m_payload.isEmpty()) { m_payload.clear(); m_dirty = true; } }

void GameSave::setError(const QString &error)
{
    if (m_lastError == error) return;
    m_lastError = error;
    emit lastErrorChanged();
}

bool GameSave::atomicCopy(const QString &source, const QString &destination) const
{
    QFile in(source);
    if (!in.open(QIODevice::ReadOnly)) return false;
    QSaveFile out(destination);
    if (!out.open(QIODevice::WriteOnly)) return false;
    while (!in.atEnd()) {
        const QByteArray chunk = in.read(64 * 1024);
        if (chunk.isEmpty() && in.error() != QFile::NoError) return false;
        if (out.write(chunk) != chunk.size()) return false;
    }
    return out.commit();
}

GameSave::ReadResult GameSave::readFile(const QString &path) const
{
    ReadResult result;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { result.error = QStringLiteral("Save file not found."); return result; }
    if (file.read(8) != kMagic) { result.error = QStringLiteral("Invalid save magic."); return result; }
    const quint32 headerSize = readU32be(file.read(4));
    if (headerSize == 0 || headerSize > 1024 * 1024) { result.error = QStringLiteral("Invalid save header."); return result; }
    QCborParserError err;
    const QCborValue headerValue = QCborValue::fromCbor(file.read(headerSize), &err);
    if (err.error != QCborError::NoError || !headerValue.isMap()) { result.error = QStringLiteral("Invalid CBOR header."); return result; }
    if (file.bytesAvailable() > kMaxSaveBytes) { result.error = QStringLiteral("Save payload is too large."); return result; }
    const QByteArray payloadBytes = file.readAll();
    const QCborMap header = headerValue.toMap();
    const QCborValue schema = header.value(QStringLiteral("schemaVersion"));
    if (!header.value(QStringLiteral("formatVersion")).isInteger() || !header.value(QStringLiteral("gameId")).isString() ||
        !schema.isInteger() || schema.toInteger() < 1 || schema.toInteger() > std::numeric_limits<int>::max() ||
        !header.value(QStringLiteral("checksum")).isByteArray() || !header.value(QStringLiteral("timestamp")).isInteger()) {
        result.error = QStringLiteral("Invalid save metadata types."); return result;
    }
    if (header.value(QStringLiteral("formatVersion")).toInteger() != kFormatVersion) { result.error = QStringLiteral("Unsupported save format."); return result; }
    if (header.value(QStringLiteral("gameId")).toString() != m_gameId) { result.error = QStringLiteral("Save belongs to another game."); return result; }
    const QByteArray expected = header.value(QStringLiteral("checksum")).toByteArray();
    const QByteArray actual = QCryptographicHash::hash(payloadBytes, QCryptographicHash::Sha256);
    if (expected.size() != 32 || expected != actual) { result.error = QStringLiteral("Save checksum failed."); return result; }
    const QCborValue payload = QCborValue::fromCbor(payloadBytes, &err);
    if (err.error != QCborError::NoError || !payload.isMap()) { result.error = QStringLiteral("Invalid save payload."); return result; }
    result.payload = payload.toVariant().toMap();
    result.schema = static_cast<int>(schema.toInteger());
    result.ok = true;
    return result;
}

void GameSave::setStorageLimits(int maxSlots, qint64 maxBytes)
{
    m_maxSlots = qMax(0, maxSlots);
    m_maxBytes = qMax<qint64>(0, maxBytes);
}

bool GameSave::withinQuota(const QString &path, qint64 stagedBytes, bool rotateBackup)
{
    const QFileInfo target(path);
    QSet<QString> primaries{target.fileName()};
    qint64 freeBytes = m_maxBytes;
    QDirIterator files(target.absolutePath(), {QStringLiteral("*.lmgsave"), QStringLiteral("*.lmgsave.bak")},
                       QDir::Files | QDir::Hidden | QDir::System);
    while (files.hasNext()) {
        const QFileInfo info = files.nextFileInfo();
        QString name = info.fileName();
        if (name.endsWith(QStringLiteral(".bak"), Qt::CaseInsensitive)) name.chop(4);
        primaries.insert(name);
        if (primaries.size() > m_maxSlots || info.size() > freeBytes) return false;
        freeBytes -= info.size();
    }
    // Backup commits first, releasing its old bytes before staging the primary.
    if (rotateBackup) {
        if (target.size() > freeBytes) return false;
        freeBytes -= target.size();
        freeBytes += QFileInfo(path + QStringLiteral(".bak")).size();
    }
    return primaries.size() <= m_maxSlots && stagedBytes <= freeBytes;
}

bool GameSave::writeFile(const QString &path, const QVariantMap &payload, int schema, bool makeBackup)
{
    if (path.isEmpty()) return false;
    const QByteArray payloadBytes = QCborValue::fromVariant(payload).toCbor();
    if (payloadBytes.size() > kMaxSaveBytes) { setError(QStringLiteral("Save payload is too large.")); return false; }
    QCborMap header;
    header.insert(QStringLiteral("formatVersion"), static_cast<qint64>(kFormatVersion));
    header.insert(QStringLiteral("gameId"), m_gameId);
    header.insert(QStringLiteral("gameVersion"), m_gameVersion);
    header.insert(QStringLiteral("schemaVersion"), schema);
    header.insert(QStringLiteral("timestamp"), QDateTime::currentDateTimeUtc().toMSecsSinceEpoch());
    header.insert(QStringLiteral("checksum"), QCryptographicHash::hash(payloadBytes, QCryptographicHash::Sha256));
    const QByteArray headerBytes = QCborValue(header).toCbor();

    const bool rotate = makeBackup && QFile::exists(path) && readFile(path).ok;
    if (!withinQuota(path, 12 + headerBytes.size() + payloadBytes.size(), rotate)) {
        setError(QStringLiteral("Save slot or storage quota exceeded."));
        return false;
    }
    if (rotate && !atomicCopy(path, path + QStringLiteral(".bak"))) {
        setError(QStringLiteral("Could not create save backup."));
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { setError(QStringLiteral("Could not open save file.")); return false; }
    if (file.write(kMagic) != kMagic.size() || file.write(u32be(static_cast<quint32>(headerBytes.size()))) != 4 ||
        file.write(headerBytes) != headerBytes.size() || file.write(payloadBytes) != payloadBytes.size()) {
        file.cancelWriting(); setError(QStringLiteral("Could not write save file.")); return false;
    }
    if (!file.commit()) { setError(QStringLiteral("Atomic save commit failed.")); return false; }
    setError(QString{});
    return true;
}

bool GameSave::save() { return save(QStringLiteral("autosave")); }

bool GameSave::save(const QString &slot)
{
    QMutexLocker guard(&saveMutation);
    if (m_pendingMigrations > 0) return false;
    const quint64 generation = m_generation;
    const QString path = slotPath(slot);
    if (path.isEmpty()) { setError(QStringLiteral("Invalid save slot.")); return false; }
    if (m_blockedSlots.contains(slot)) {
        setError(tr("Save slot could not be loaded; preserving existing data."));
        return false;
    }
    const ReadResult existing = readFile(path);
    const bool hasStoredData = QFile::exists(path) || QFile::exists(backupPath(slot));
    if ((existing.ok && existing.schema > m_schemaVersion) || (!existing.ok && hasStoredData && !m_recoveredSlots.contains(slot))) {
        m_blockedSlots.insert(slot);
        setError(tr("Existing save must be loaded or recovered before replacement.")); return false;
    }
    const bool unchanged = existing.ok && existing.schema == m_schemaVersion && existing.payload == m_payload;
    if (!unchanged && !writeFile(path, m_payload, m_schemaVersion, !m_recoveredSlots.contains(slot))) return false;
    if (generation != m_generation) return false;
    m_recoveredSlots.remove(slot);
    m_currentSlot = slot;
    m_loadedSchemaVersion = m_schemaVersion;
    m_dirty = false;
    setError(QString{});
    if (generation != m_generation) return false;
    emit slotChanged(); if (generation != m_generation) return false;
    emit loadedChanged(); if (generation != m_generation) return false;
    emit saved(slot);
    return generation == m_generation;
}

bool GameSave::applyMigrations(QVariantMap &payload, int &version)
{
    const QScopedValueRollback<int> pending(m_pendingMigrations, m_pendingMigrations + 1);
    const quint64 generation = m_generation;
    const int targetVersion = m_schemaVersion;
    while (version < targetVersion) {
        if (!m_migrations.contains(version)) { setError(QStringLiteral("Missing save migration from schema %1.").arg(version)); return false; }
        const Migration migration = m_migrations.value(version);
        if (migration.to <= version || migration.to > targetVersion || !migration.callback.isCallable()) {
            setError(QStringLiteral("Invalid save migration from schema %1 to %2 (target %3).").arg(version).arg(migration.to).arg(targetVersion));
            return false;
        }
        if (!m_engine) { setError(QStringLiteral("Save migration has no JavaScript engine.")); return false; }
        QJSValueList args; args << m_engine->toScriptValue(payload);
        const QJSValue output = migration.callback.call(args);
        if (generation != m_generation) return false;
        if (output.isError() || !output.isObject()) { setError(QStringLiteral("Save migration failed at schema %1.").arg(version)); return false; }
        QVariant snapshot;
        const bool snapshotOk = SnapshotBudget{}.snapshotPayload(output, &snapshot);
        if (generation != m_generation) return false;
        if (!snapshotOk || snapshot.metaType() != QMetaType::fromType<QVariantMap>() || QCborValue::fromVariant(snapshot).toCbor().size() > kMaxSaveBytes) {
            setError(tr("Save migration produced invalid or oversized data.")); return false;
        }
        payload = snapshot.toMap();
        version = migration.to;
    }
    return generation == m_generation && version == targetVersion;
}

bool GameSave::load() { return load(QStringLiteral("autosave")); }

bool GameSave::load(const QString &slot)
{
    if (m_pendingMigrations > 0) return false;
    const quint64 generation = m_generation;
    const QString primary = slotPath(slot);
    if (primary.isEmpty()) { setError(QStringLiteral("Invalid save slot.")); return false; }
    const bool hasExistingData = QFile::exists(primary) || QFile::exists(backupPath(slot));
    if (hasExistingData) m_blockedSlots.insert(slot);
    ReadResult result = readFile(primary);
    bool usedBackup = false;
    if (!result.ok) {
        const ReadResult backup = readFile(backupPath(slot));
        if (!backup.ok) { setError(result.error); return false; }
        result = backup;
        usedBackup = true;
    }
    QVariantMap payload = result.payload;
    int version = result.schema;
    const int sourceSchema = version;
    if (version > m_schemaVersion) { setError(QStringLiteral("Save schema is newer than this game.")); return false; }
    if (version < m_schemaVersion && !applyMigrations(payload, version)) return false;
    if (generation != m_generation) return false;
    m_blockedSlots.remove(slot);
    if (usedBackup) m_recoveredSlots.insert(slot);
    else m_recoveredSlots.remove(slot);
    m_payload = payload;
    m_currentSlot = slot;
    m_loadedSchemaVersion = version;
    m_dirty = usedBackup || sourceSchema != version;
    setError(QString{});
    if (generation != m_generation) return false;
    emit slotChanged(); if (generation != m_generation) return false;
    emit loadedChanged(); if (generation != m_generation) return false;
    emit loaded(slot);
    return generation == m_generation;
}

bool GameSave::createSlot(const QString &slot)
{
    QMutexLocker guard(&saveMutation);
    if (m_pendingMigrations > 0) return false;
    const quint64 generation = m_generation;
    const QString path = slotPath(slot);
    if (path.isEmpty()) { setError(QStringLiteral("Invalid save slot.")); return false; }
    if (QFile::exists(path) || QFile::exists(backupPath(slot))) {
        setError(QStringLiteral("Save slot already exists.")); return false;
    }
    if (!writeFile(path, {}, m_schemaVersion, false)) return false;
    if (generation != m_generation) return false;
    emit saved(slot);
    return generation == m_generation;
}

bool GameSave::deleteSlot(const QString &slot)
{
    QMutexLocker guard(&saveMutation);
    if (m_pendingMigrations > 0) return false;
    const quint64 generation = m_generation;
    const QString primary = slotPath(slot);
    if (primary.isEmpty()) { setError(QStringLiteral("Invalid save slot.")); return false; }
    QStringList files;
    for (const QString &path : {primary + QStringLiteral(".bak"), primary}) {
        const QFileInfo info(path);
        if (!info.exists() && !info.isSymLink()) continue;
        if (!info.isFile() || info.isSymLink()) { setError(tr("Could not remove save slot.")); return false; }
        files.append(path);
    }
    if (!files.isEmpty()) {
        QTemporaryDir retired(gameDir() + QStringLiteral("/.slot-delete-XXXXXX"));
        if (!retired.isValid()) { setError(tr("Could not remove save slot.")); return false; }
        QStringList moved;
        for (const QString &path : files) {
            if (QFile::rename(path, retired.filePath(QFileInfo(path).fileName()))) { moved.append(path); continue; }
            bool restored = true;
            for (auto it = moved.crbegin(); it != moved.crend(); ++it)
                if (!QFile::rename(retired.filePath(QFileInfo(*it).fileName()), *it)) restored = false;
            if (!restored) {
                retired.setAutoRemove(false);
                setError(tr("Save deletion failed; recovery files remain in %1.").arg(retired.path()));
            } else setError(tr("Could not remove save slot."));
            return false;
        }
        m_blockedSlots.remove(slot); m_recoveredSlots.remove(slot);
        setError(retired.remove() ? QString{} : tr("Save slot removed; temporary files could not be deleted."));
        return generation == m_generation;
    }
    m_blockedSlots.remove(slot); m_recoveredSlots.remove(slot);
    setError(QString{});
    return generation == m_generation;
}
QStringList GameSave::listSlots() const
{
    const QString base = gameDir();
    if (base.isEmpty()) return QStringList{};
    const auto files = QDir(base).entryInfoList(
        {QStringLiteral("*.lmgsave"), QStringLiteral("*.lmgsave.bak")},
        QDir::AllEntries | QDir::Hidden | QDir::System, QDir::Name);
    QHash<QString, QString> spelling;
    QSet<QString> blocked;
    QStringList result;
    for (const auto &info : files) {
        const QString file = info.fileName();
        const bool backup = file.endsWith(QStringLiteral(".bak"), Qt::CaseInsensitive);
        const QString slot = file.chopped(backup ? 12 : 8);
        const QString identity = slot.toLower();
        if (!safeToken(slot) || !info.isFile() || info.isSymLink() || info.isJunction()
            || file != slot + (backup ? QStringLiteral(".lmgsave.bak") : QStringLiteral(".lmgsave"))
            || spelling.value(identity, slot) != slot) {
            blocked.insert(identity);
            continue;
        }
        spelling.insert(identity, slot);
        if (!backup) result.append(slot);
    }
    result.removeIf([&blocked](const QString &slot) { return blocked.contains(slot.toLower()); });
    return result;
}
bool GameSave::autosave() { if (m_gameId.isEmpty() || !m_dirty) return true; return forceSave(); }
bool GameSave::forceSave() { return forceSave(QStringLiteral("autosave")); }
bool GameSave::forceSave(const QString &slot)
{
    if (m_gameId.isEmpty()) return true;
    // A migration runs user code synchronously. No automatic checkpoint may
    // commit the pre-migration snapshot while that operation is still pending.
    if (m_pendingMigrations > 0) return false;
    if (m_blockedSlots.contains(slot)) {
        setError(tr("Save slot could not be loaded; preserving existing data."));
        return false;
    }
    // currentSlot is the provenance of the snapshot: only a successful load,
    // restore or explicit commit selects it. A failed load leaves it unchanged.
    // An unrelated protected slot must not disable a known-good active state.
    // With unknown or protected provenance, keep the conservative global gate.
    if (!m_blockedSlots.isEmpty() &&
        (m_currentSlot.isEmpty() || m_blockedSlots.contains(m_currentSlot))) {
        setError(tr("Active save state is not verified; preserving existing data."));
        return false;
    }
    return save(slot);
}

bool GameSave::restoreBackup(const QString &slot)
{
    if (m_pendingMigrations > 0) return false;
    const quint64 generation = m_generation;
    const QString bak = backupPath(slot); const QString primary = slotPath(slot);
    if (bak.isEmpty() || primary.isEmpty()) { setError(QStringLiteral("Invalid save slot.")); return false; }
    ReadResult backup = readFile(bak);
    if (!backup.ok) { setError(QStringLiteral("No valid backup exists.")); return false; }
    // A quota refusal before any migration or write leaves verified progress intact.
    const bool retryable = slot == m_currentSlot && !m_blockedSlots.contains(slot)
                           && backup.schema == m_schemaVersion;
    m_blockedSlots.insert(slot);
    int version = backup.schema;
    const int sourceSchema = version;
    if (version > m_schemaVersion) { setError(QStringLiteral("Save schema is newer than this game.")); return false; }
    if (version < m_schemaVersion && !applyMigrations(backup.payload, version)) return false;
    if (generation != m_generation) return false;
    // Migration callbacks may have changed the filesystem.
    if (slotPath(slot) != primary) { setError(QStringLiteral("Invalid save slot.")); return false; }
    // Validate/migrate before committing so a rejected recovery cannot replace
    // a newer primary, and retain the original backup after a successful restore.
    QMutexLocker guard(&saveMutation);
    if (!withinQuota(primary, QFileInfo(bak).size(), false)) {
        if (retryable) m_blockedSlots.remove(slot);
        setError(QStringLiteral("Save slot or storage quota exceeded."));
        return false;
    }
    if (!atomicCopy(bak, primary)) { setError(QStringLiteral("Backup restore failed.")); return false; }
    m_payload = backup.payload;
    m_currentSlot = slot;
    m_loadedSchemaVersion = version;
    m_dirty = sourceSchema != version;
    m_blockedSlots.remove(slot);
    m_recoveredSlots.insert(slot);
    setError(QString{});
    if (generation != m_generation) return false;
    emit slotChanged(); if (generation != m_generation) return false;
    emit loadedChanged(); if (generation != m_generation) return false;
    emit loaded(slot); if (generation != m_generation) return false;
    emit backupRestored(slot);
    return generation == m_generation;
}

bool GameSave::registerMigration(int fromVersion, int toVersion, const QJSValue &callback)
{
    if (fromVersion < 1 || toVersion <= fromVersion || !callback.isCallable()) return false;
    m_migrations.insert(fromVersion, Migration{toVersion, callback}); return true;
}

void GameSave::activate(const QString &gameId, const QString &gameVersion, int schemaVersion)
{
    if (m_gameId == gameId && m_gameVersion == gameVersion && m_schemaVersion == schemaVersion) return;
    const quint64 generation = ++m_generation;
    if (m_gameId != gameId) setStorageLimits(DefaultSlots, DefaultBytes);
    m_gameId = gameId; m_gameVersion = gameVersion; m_schemaVersion = qMax(1, schemaVersion);
    m_loadedSchemaVersion = m_schemaVersion; m_currentSlot.clear(); m_payload.clear(); m_dirty = false; m_migrations.clear(); m_blockedSlots.clear(); m_recoveredSlots.clear(); setError(QString{});
    if (generation != m_generation) return;
    emit gameChanged(); if (generation != m_generation) return;
    emit slotChanged(); if (generation != m_generation) return;
    emit loadedChanged();
}

bool GameSave::hasStoredSlot(const QString &slot) const { const QString path = slotPath(slot); return !path.isEmpty() && (QFile::exists(path) || QFile::exists(backupPath(slot))); }
void GameSave::protectSlot(const QString &slot, const QString &reason) { m_blockedSlots.insert(slot); setError(reason); }
