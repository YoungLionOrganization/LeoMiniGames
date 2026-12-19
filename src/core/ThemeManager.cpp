// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "ThemeManager.h"

#include "AppPaths.h"
#include "SemVer.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRegularExpression>
#include <QResource>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QSet>
#include <QSettings>

#include <cmath>
#include <utility>

namespace {
constexpr int kMaxAliasDepth = 32;
constexpr qint64 kMaxThemeBytes = 64 * 1024 * 1024;
constexpr qint64 kMaxManifestBytes = 2 * 1024 * 1024;
constexpr int kMaxTokens = 10000;
constexpr int kMaxAliases = 20000;
constexpr int kMaxSurfaces = 256;


QVariantMap mergeSurface(const QVariantMap &base, const QVariantMap &overrides)
{
    QVariantMap result=base;
    for(auto it=overrides.cbegin();it!=overrides.cend();++it) {
        if(it.value().metaType().id()==QMetaType::QVariantMap && result.value(it.key()).metaType().id()==QMetaType::QVariantMap)
            result.insert(it.key(),mergeSurface(result.value(it.key()).toMap(),it.value().toMap()));
        else result.insert(it.key(),it.value());
    }
    return result;
}

bool isProtectedPrimitiveKey(const QString &key)
{
    return key.startsWith(QStringLiteral("metric.unit."))
        || key.startsWith(QStringLiteral("metric.ratio."))
        || key.startsWith(QStringLiteral("metric.data."));
}

bool isAllowedThemeResource(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    static const QSet<QString> allowed{
        QStringLiteral("json"), QStringLiteral("png"), QStringLiteral("webp"),
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("svg"),
        QStringLiteral("ttf"), QStringLiteral("otf"), QStringLiteral("woff2")
    };
    return allowed.contains(suffix);
}

qreal sanitizedThemeNumber(const QString &key, qreal value)
{
    if (!std::isfinite(value))
        return 0.0;
    const QString lower = key.toLower();
    const QString leaf = lower.section(QLatin1Char('.'), -1);
    const auto category = [&lower](const QString &name) {
        return lower.startsWith(name + QLatin1Char('.'))
            || lower.contains(QLatin1Char('.') + name + QLatin1Char('.'));
    };
    // Match semantic segments/suffixes, not arbitrary substrings: "duration"
    // contains "ratio", and progressHeight/progressRadius are layout units.
    if (category(QStringLiteral("duration")) || category(QStringLiteral("delay"))
        || leaf.endsWith(QStringLiteral("duration")) || leaf.endsWith(QStringLiteral("delay")))
        return qBound<qreal>(0.0, value, 60000.0);
    if (category(QStringLiteral("opacity")) || category(QStringLiteral("ratio"))
        || leaf.endsWith(QStringLiteral("opacity")) || leaf.endsWith(QStringLiteral("ratio"))
        || leaf == QStringLiteral("progress") || leaf == QStringLiteral("progressminimum")
        || leaf == QStringLiteral("progressmaximum")) {
        return qBound<qreal>(0.0, value, 1.0);
    }
    if (category(QStringLiteral("scale")) || leaf.endsWith(QStringLiteral("scale")))
        return qBound<qreal>(0.0, value, 8.0);
    if (lower.contains(QStringLiteral("offset")) || lower.contains(QStringLiteral("letterspacing")))
        return qBound<qreal>(-4096.0, value, 4096.0);
    return qBound<qreal>(0.0, value, 4096.0);
}

QJsonObject legacyThemeData(const QJsonObject &document, const QString &id)
{
    if (document.value(QStringLiteral("schema_version")).toDouble() != 1.0
        || document.value(QStringLiteral("type")).toString() != QStringLiteral("theme")
        || document.value(QStringLiteral("id")).toString() != id
        || document.value(QStringLiteral("resource_prefix")).toString() != QStringLiteral("/themes/") + id
        || !document.value(QStringLiteral("colors")).isObject()) return QJsonObject{};
    const QJsonObject colors = document.value(QStringLiteral("colors")).toObject();
    const QJsonObject aliases = document.value(QStringLiteral("aliases")).toObject();
    QJsonObject tokens;
    const auto color = [&](const char *target, std::initializer_list<const char *> names) {
        for (const char *name : names) {
            const QString key = QString::fromLatin1(name);
            const QString value = colors.value(key).toString(aliases.value(key).toString());
            if (!QColor(value).isValid()) continue;
            tokens.insert(QString::fromLatin1(target), value);
            return;
        }
    };
    // Read literal JSON only. Legacy Constants.qml/Theme.qml are never loaded,
    // evaluated or imported into either the host or a game's QML engine.
    color("color.background", {"appBackgroundColor", "backgroundColor", "pageBackgroundColor"});
    color("color.backgroundRaised", {"backgroundElevatedColor", "backgroundSecondaryColor"});
    color("color.surface", {"surfaceColor", "panelColor", "cardColor"});
    color("color.surfaceRaised", {"surfaceElevatedColor", "cardElevatedColor"});
    color("color.surfaceInteractive", {"cardHoverColor", "buttonSecondaryColor"});
    color("color.surfaceHover", {"hoverColor", "cardHoverColor"});
    color("color.border", {"borderColor"});
    color("color.borderStrong", {"borderStrongColor", "glassBorderStrongColor"});
    color("color.primary", {"primaryColor", "brandColor"});
    color("color.primaryHover", {"primaryHoverColor"});
    color("color.accent", {"accentColor"});
    color("color.accentSoft", {"accentSecondaryColor", "accentColor"});
    color("color.text", {"textColor", "fontColor", "textPrimaryColor"});
    color("color.textMuted", {"textMutedColor", "fontMutedColor", "textSecondaryColor"});
    color("color.textSubtle", {"textTertiaryColor", "fontDisabledColor"});
    color("color.danger", {"dangerColor", "errorColor"});
    color("color.success", {"successColor"});
    color("color.info", {"infoColor", "accentColor"});
    color("color.special", {"accentAlternativeColor", "violet500Color"});
    color("color.playingCard.background", {"cardColor", "surfaceColor"});
    color("color.playingCard.redSuit", {"dangerColor", "errorColor"});
    color("color.playingCard.blackSuit", {"textColor", "fontColor"});
    color("color.overlay.scrim", {"overlayColor", "backgroundOverlayColor"});
    if (tokens.isEmpty()) return QJsonObject{};
    const QJsonObject metrics = document.value(QStringLiteral("metrics")).toObject();
    for (const auto &pair : {qMakePair("metric.radius.sm", "radiusSmall"), qMakePair("metric.radius.md", "radiusMedium"),
                             qMakePair("metric.radius.lg", "radiusLarge"), qMakePair("metric.radius.xl", "radiusXLarge")}) {
        const auto value = metrics.value(QString::fromLatin1(pair.second));
        if (value.isDouble() && std::isfinite(value.toDouble()))
            tokens.insert(QString::fromLatin1(pair.first), qBound(0.0, value.toDouble(), 4096.0));
    }
    QJsonObject surfaces;
    for (const char *name : {"surface.app", "surface.dialog"}) {
        surfaces.insert(QString::fromLatin1(name), QJsonObject{{QStringLiteral("fillType"), QStringLiteral("solid")}});
    }
    return {{QStringLiteral("id"), id}, {QStringLiteral("name"), document.value(QStringLiteral("name"))},
            {QStringLiteral("version"), document.value(QStringLiteral("version"))},
            {QStringLiteral("publisher"), document.value(QStringLiteral("publisher"))},
            {QStringLiteral("theme_api_version"), 1}, {QStringLiteral("tokens"), tokens},
            {QStringLiteral("surfaces"), surfaces}};
}
}

ThemeManager::ThemeManager(AppPaths *paths, QObject *parent)
    : QObject(parent), m_paths(paths)
{
    loadBuiltIn();
    reloadInstalled();
    restoreSelection();
}

ThemeManager::~ThemeManager()
{
    for (auto it = m_records.cbegin(); it != m_records.cend(); ++it) {
        if (!it->builtIn && it->registered)
            QResource::unregisterResource(it->filePath, it->mountRoot);
    }
}

QString ThemeManager::activeThemeId() const { return m_activeId; }
QString ThemeManager::activeThemeName() const { return m_records.value(m_activeId).name; }
int ThemeManager::revision() const { return m_revision; }
int ThemeManager::themeCount() const { return m_records.size(); }
QString ThemeManager::lastError() const { return m_lastError; }

QVariantList ThemeManager::themes() const
{
    QVariantList out;
    QStringList ids = m_records.keys();
    ids.sort(Qt::CaseInsensitive);
    for (const QString &id : ids) {
        const ThemeRecord &r = m_records[id];
        QVariantMap item;
        item.insert(QStringLiteral("id"), r.id);
        item.insert(QStringLiteral("name"), r.name);
        item.insert(QStringLiteral("version"), r.version);
        item.insert(QStringLiteral("publisher"), r.publisher);
        item.insert(QStringLiteral("builtIn"), r.builtIn);
        item.insert(QStringLiteral("active"), r.id == m_activeId);
        item.insert(QStringLiteral("capabilities"), r.document.value(QStringLiteral("capabilities")));
        out.push_back(item);
    }
    return out;
}

QVariant ThemeManager::value(const QString &key) const
{
    return resolveKey(key);
}

QColor ThemeManager::color(const QString &key) const
{
    const QVariant v = resolveKey(key);
    if (v.canConvert<QColor>()) {
        const QColor c = v.value<QColor>();
        if (c.isValid())
            return c;
    }
    const QColor parsed(v.toString());
    return parsed.isValid() ? parsed : QColor(Qt::transparent);
}

qreal ThemeManager::number(const QString &key) const
{
    bool ok = false;
    const qreal n = resolveKey(key).toDouble(&ok);
    return ok ? sanitizedThemeNumber(key, n) : 0.0;
}

QString ThemeManager::stringValue(const QString &key) const
{
    return resolveKey(key).toString();
}

bool ThemeManager::hasValue(const QString &key) const
{
    return recordContainsKey(m_records.value(m_activeId), key)
        || recordContainsKey(m_records.value(m_defaultId), key);
}

QStringList ThemeManager::keys(const QString &prefix) const
{
    QSet<QString> merged;
    const auto collect = [&merged, &prefix](const ThemeRecord &record) {
        const QVariantMap aliases = record.document.value(QStringLiteral("aliases")).toMap();
        const QVariantMap tokens = record.document.value(QStringLiteral("tokens")).toMap();
        for (auto it = aliases.cbegin(); it != aliases.cend(); ++it) {
            if (prefix.isEmpty() || it.key().startsWith(prefix))
                merged.insert(it.key());
        }
        for (auto it = tokens.cbegin(); it != tokens.cend(); ++it) {
            if (prefix.isEmpty() || it.key().startsWith(prefix))
                merged.insert(it.key());
        }
    };
    collect(m_records.value(m_defaultId));
    if (m_activeId != m_defaultId)
        collect(m_records.value(m_activeId));
    QStringList out = merged.values();
    out.sort(Qt::CaseInsensitive);
    return out;
}

QVariantMap ThemeManager::values(const QString &prefix) const
{
    QVariantMap out;
    const QStringList names = keys(prefix);
    for (const QString &key : names)
        out.insert(key, resolveKey(key));
    return out;
}

bool ThemeManager::isInstalled(const QString &id) const
{
    return m_records.contains(id);
}

QString ThemeManager::installedVersion(const QString &id) const
{
    return m_records.contains(id) ? m_records.value(id).version : QString{};
}

QVariantMap ThemeManager::surface(const QString &key) const
{
    const ThemeRecord active = m_records.value(m_activeId);
    const ThemeRecord fallback = m_records.value(m_defaultId);
    const QVariantMap surfaces = active.document.value(QStringLiteral("surfaces")).toMap();
    const QVariantMap baseSurfaces = fallback.document.value(QStringLiteral("surfaces")).toMap();
    const QVariantMap base = resolveNested(baseSurfaces.value(key), fallback.resourceRoot).toMap();
    if (surfaces.contains(key))
        return mergeSurface(base, resolveNested(surfaces.value(key), active.resourceRoot).toMap());
    return base;
}

bool ThemeManager::applyTheme(const QString &id)
{
    if (!m_records.contains(id)) {
        setError(QStringLiteral("Theme not installed: %1").arg(id));
        return false;
    }
    if (m_activeId == id)
        return true;
    m_activeId = id;
    persistSelection();
    emit activeThemeChanged();
    bumpRevision();
    emit themesChanged();
    return true;
}

bool ThemeManager::installThemeRcc(const QString &sourcePath, const QString &expectedSha256, const QString &expectedId, const QString &expectedVersion, int expectedThemeApi)
{
    if (!m_paths) {
        setError(QStringLiteral("Theme storage is unavailable."));
        return false;
    }
    const QFileInfo sourceInfo(sourcePath);
    if (!sourceInfo.isFile() || sourceInfo.size() <= 0 || sourceInfo.size() > kMaxThemeBytes) {
        setError(QStringLiteral("Invalid theme package size."));
        return false;
    }
    const QString actualHash = sha256File(sourcePath);
    if (actualHash.isEmpty()) {
        setError(QStringLiteral("Cannot hash theme package."));
        return false;
    }
    if (!expectedSha256.trimmed().isEmpty() && actualHash.compare(expectedSha256.trimmed(), Qt::CaseInsensitive) != 0) {
        setError(QStringLiteral("Theme SHA-256 verification failed."));
        return false;
    }

    if (m_reloading) return false;
    QLockFile lock(indexPath() + QStringLiteral(".lock"));
    if (!lock.tryLock()) {
        setError(QStringLiteral("Theme storage is busy."));
        return false;
    }
    if (!prepareIndex())
        return false;
    const QString dest = m_paths->themes() + QLatin1Char('/') + actualHash.left(24) + QStringLiteral(".rcc");
    if (QFileInfo(dest).isSymLink()) {
        setError(QStringLiteral("Invalid theme destination."));
        return false;
    }
    // Same hash is already installed: treat reinstall as success rather than
    // trying to register the same RCC root twice.
    for (auto it = m_records.cbegin(); it != m_records.cend(); ++it) {
        if (!it->builtIn && QFileInfo(it->filePath).absoluteFilePath() == QFileInfo(dest).absoluteFilePath()) {
            if (sha256File(dest) != actualHash) {
                setError(QStringLiteral("Installed theme file changed."));
                return false;
            }
            if ((!expectedId.isEmpty() && it->id != expectedId) || (!expectedVersion.isEmpty() && it->version != expectedVersion) || (expectedThemeApi > 0 && it->document.value(QStringLiteral("theme_api_version"), 1).toInt() != expectedThemeApi)) { setError(tr("Theme catalog identity does not match the package.")); return false; }
            return true;
        }
    }

    bool copied = false;
    if (QFileInfo(sourcePath).absoluteFilePath() != QFileInfo(dest).absoluteFilePath()) {
        QFile input(sourcePath);
        if (!input.open(QIODevice::ReadOnly)) {
            setError(QStringLiteral("Cannot open theme package."));
            return false;
        }
        QSaveFile output(dest);
        if (!output.open(QIODevice::WriteOnly)) {
            setError(QStringLiteral("Cannot create installed theme package."));
            return false;
        }
        QByteArray buffer;
        buffer.resize(64 * 1024);
        bool copyOk = true;
        while (!input.atEnd()) {
            const qint64 count = input.read(buffer.data(), buffer.size());
            if (count < 0 || output.write(buffer.constData(), count) != count) {
                copyOk = false;
                break;
            }
        }
        if (!copyOk || !output.commit()) {
            output.cancelWriting();
            setError(QStringLiteral("Cannot install theme package."));
            return false;
        }
        copied = true;
    }

    ThemeRecord candidate;
    if (!loadExternalRecord(dest, &candidate, actualHash)) {
        if (copied)
            QFile::remove(dest);
        return false;
    }
    if ((!expectedId.isEmpty() && candidate.id != expectedId) || (!expectedVersion.isEmpty() && candidate.version != expectedVersion) || (expectedThemeApi > 0 && candidate.document.value(QStringLiteral("theme_api_version"), 1).toInt() != expectedThemeApi)) {
        QResource::unregisterResource(candidate.filePath, candidate.mountRoot);
        if (copied) QFile::remove(dest);
        setError(tr("Theme catalog identity does not match the package.")); return false;
    }
    if (candidate.id == m_defaultId) {
        QResource::unregisterResource(candidate.filePath, candidate.mountRoot);
        if (copied)
            QFile::remove(dest);
        setError(QStringLiteral("External themes cannot replace the built-in theme id."));
        return false;
    }

    const bool replacing = m_records.contains(candidate.id);
    ThemeRecord previous;
    if (replacing) {
        previous = m_records.value(candidate.id);
        if (previous.builtIn) {
            QResource::unregisterResource(candidate.filePath, candidate.mountRoot);
            if (copied)
                QFile::remove(dest);
            setError(QStringLiteral("Built-in themes cannot be replaced."));
            return false;
        }
    }

    auto files = m_files;
    files.insert(candidate.id, QFileInfo(dest).fileName());
    if (!commitIndex(files)) {
        QResource::unregisterResource(candidate.filePath, candidate.mountRoot);
        if (copied)
            QFile::remove(dest);
        setError(QStringLiteral("Cannot commit installed themes."));
        return false;
    }
    m_records.insert(candidate.id, candidate);
    if (replacing && previous.registered)
        QResource::unregisterResource(previous.filePath, previous.mountRoot);
    if (replacing && previous.filePath != candidate.filePath && !QFile::remove(previous.filePath))
        qWarning("Previous theme file could not be removed. It is excluded from the installed index.");
    lock.unlock();

    if (replacing)
        emit themeUpdated(candidate.id);
    else
        emit themeInstalled(candidate.id);
    if (m_activeId == candidate.id) {
        emit activeThemeChanged();
        bumpRevision();
    }
    emit themesChanged();
    return true;
}

bool ThemeManager::updateThemeRcc(const QString &sourcePath, const QString &expectedSha256)
{
    return installThemeRcc(sourcePath, expectedSha256);
}

bool ThemeManager::removeTheme(const QString &id)
{
    if (!m_records.contains(id) || m_records[id].builtIn) {
        setError(QStringLiteral("Built-in or unknown theme cannot be removed."));
        return false;
    }
    if (m_reloading) return false;
    QLockFile lock(indexPath() + QStringLiteral(".lock"));
    if (!lock.tryLock()) {
        setError(QStringLiteral("Theme storage is busy."));
        return false;
    }
    if (!prepareIndex())
        return false;
    const ThemeRecord record = m_records.value(id);
    if (record.registered && !QResource::unregisterResource(record.filePath, record.mountRoot)) { setError(QStringLiteral("Could not unmount theme package.")); return false; }
    auto files = m_files;
    files.remove(id);
    if (!commitIndex(files)) {
        if (record.registered) QResource::registerResource(record.filePath, record.mountRoot);
        setError(QStringLiteral("Could not commit theme removal."));
        return false;
    }
    if (!QFile::remove(record.filePath))
        qWarning("Removed theme file could not be deleted. It is excluded from the installed index.");
    m_records.remove(id);
    lock.unlock();
    if (m_activeId == id) applyTheme(m_defaultId);
    emit themeRemoved(id);
    emit themesChanged();
    bumpRevision();
    return true;
}

QString ThemeManager::indexPath() const
{
    return m_paths->themes() + QStringLiteral("/installed-v1.json");
}

bool ThemeManager::commitIndex(const QJsonObject &files)
{
    const QByteArray bytes = QJsonDocument(files).toJson(QJsonDocument::Compact);
    QSaveFile index(indexPath());
    if (QFileInfo(indexPath()).isSymLink() || bytes.size() > kMaxManifestBytes || !index.open(QIODevice::WriteOnly)
        || index.write(bytes) != bytes.size() || !index.commit())
        return false;
    m_files = files;
    m_indexBytes = bytes;
    return true;
}

// Called under the writer lock. Snapshot legacy installs before any candidate
// can appear on disk, and never overwrite a newer generation from another host.
bool ThemeManager::prepareIndex()
{
    QFile index(indexPath());
    if (m_indexBytes.isEmpty() && !index.exists() && !QFileInfo(index).isSymLink()) {
        if (commitIndex(m_files))
            return true;
    } else if (!m_indexBytes.isEmpty() && !QFileInfo(index).isSymLink()
               && index.open(QIODevice::ReadOnly) && index.size() == m_indexBytes.size()
               && index.read(kMaxManifestBytes) == m_indexBytes) {
        return true;
    }
    setError(QStringLiteral("Theme index changed or is unavailable. Restart before modifying themes."));
    return false;
}

void ThemeManager::reloadInstalled()
{
    if (!m_paths || m_reloading)
        return;
    QScopedValueRollback<bool> loading(m_reloading, true);
    const QDir dir(m_paths->themes());
    QFile index(indexPath());
    if (index.exists() || QFileInfo(index).isSymLink() || !m_indexBytes.isEmpty()) {
        if (!QFileInfo(index).isFile() || QFileInfo(index).isSymLink()
            || !index.open(QIODevice::ReadOnly) || index.size() > kMaxManifestBytes) {
            setError(QStringLiteral("Cannot read installed themes."));
            return;
        }
        const QByteArray bytes = index.read(kMaxManifestBytes + 1);
        const QJsonDocument doc = QJsonDocument::fromJson(bytes);
        if (!doc.isObject() || bytes.size() > kMaxManifestBytes
            || (!m_indexBytes.isEmpty() && m_indexBytes != bytes)) {
            setError(QStringLiteral("Invalid or changed theme index."));
            return;
        }
        m_indexBytes = bytes;
        m_files = doc.object();
        for (auto it = m_files.constBegin(); it != m_files.constEnd(); ++it) {
            const QString name = it.value().toString();
            if (it.key().isEmpty() || !name.endsWith(QStringLiteral(".rcc"))
                || name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))
                || name.contains(QLatin1Char(':')) || name.contains(QChar::Null))
                continue;
            const QFileInfo file(dir, name);
            if (!m_records.contains(it.key()) && file.isFile() && !file.isSymLink())
                registerExternal(file.absoluteFilePath(), it.key());
        }
    } else {
        const auto files = dir.entryInfoList(QStringList{QStringLiteral("*.rcc")},
                                             QDir::Files | QDir::NoSymLinks, QDir::Name);
        QSet<QString> mounted;
        for (const auto &name : std::as_const(m_files))
            mounted.insert(name.toString());
        for (const QFileInfo &file : files) {
            if (!mounted.contains(file.fileName()))
                registerExternal(file.absoluteFilePath());
        }
    }
    emit themesChanged();
}

bool ThemeManager::loadBuiltIn()
{
    QFile file(QStringLiteral(":/themes/default_theme.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("Built-in theme is missing."));
        return false;
    }
    if (file.size() > kMaxManifestBytes) {
        setError(QStringLiteral("Built-in theme manifest is too large."));
        return false;
    }
    ThemeRecord record;
    if (!parseDocument(file.readAll(), &record, QStringLiteral("qrc:/themes"), QString{}, true))
        return false;
    m_defaultId = record.id;
    m_activeId = record.id;
    m_records.insert(record.id, record);
    return true;
}

bool ThemeManager::registerExternal(const QString &filePath, const QString &expectedId)
{
    ThemeRecord record;
    if (!loadExternalRecord(filePath, &record))
        return false;
    if ((!expectedId.isEmpty() && record.id != expectedId) || record.id == m_defaultId || m_records.contains(record.id)) {
        QResource::unregisterResource(record.filePath, record.mountRoot);
        setError(QStringLiteral("Duplicate theme id: %1").arg(record.id));
        return false;
    }
    m_records.insert(record.id, record);
    if (expectedId.isEmpty())
        m_files.insert(record.id, QFileInfo(filePath).fileName());
    emit themeInstalled(record.id);
    return true;
}

bool ThemeManager::loadExternalRecord(const QString &filePath, ThemeRecord *record, const QString &expectedHash)
{
    const QString hash = sha256File(filePath);
    if (hash.isEmpty() || (!expectedHash.isEmpty() && expectedHash != hash)) {
        setError(QStringLiteral("Cannot hash theme package."));
        return false;
    }
    const QString root = QStringLiteral("/__lmgtheme/%1").arg(hash.left(24));
    if (!QResource::registerResource(filePath, root)) {
        setError(QStringLiteral("Theme RCC registration failed."));
        return false;
    }
    QString legacyId;
    QString contentRoot = root + QStringLiteral("/theme");
    if (!QFile::exists(QLatin1Char(':') + contentRoot + QStringLiteral("/theme.json"))) {
        const QStringList ids = QDir(QStringLiteral(":%1/themes").arg(root)).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        static const QRegularExpression idPattern(QStringLiteral("^[a-z0-9][a-z0-9_.-]{1,127}$"));
        if (ids.size() == 1 && idPattern.match(ids.first()).hasMatch()) {
            legacyId = ids.first();
            contentRoot = root + QStringLiteral("/themes/") + legacyId;
        }
    }
    QFile manifest(QLatin1Char(':') + contentRoot + QStringLiteral("/theme.json"));
    if (!manifest.open(QIODevice::ReadOnly)) {
        QResource::unregisterResource(filePath, root);
        setError(QStringLiteral("Theme package does not contain /theme/theme.json."));
        return false;
    }
    if (manifest.size() <= 0 || manifest.size() > kMaxManifestBytes) {
        QResource::unregisterResource(filePath, root);
        setError(QStringLiteral("Theme manifest size is invalid."));
        return false;
    }
    QByteArray json = manifest.readAll();
    if (!legacyId.isEmpty()) {
        const QJsonObject converted = legacyThemeData(QJsonDocument::fromJson(json).object(), legacyId);
        if (converted.isEmpty()) {
            QResource::unregisterResource(filePath, root);
            setError(QStringLiteral("Legacy theme JSON identity, schema or literal colors are invalid."));
            return false;
        }
        json = QJsonDocument(converted).toJson(QJsonDocument::Compact);
    }
    if (!validateThemeResources(root, legacyId)
        || !parseDocument(json, record, QStringLiteral("qrc:") + contentRoot, filePath, false)) {
        QResource::unregisterResource(filePath, root);
        return false;
    }
    record->mountRoot = root;
    record->registered = true;
    return true;
}

bool ThemeManager::validateThemeResources(const QString &resourceRoot, const QString &legacyId)
{
    const QString themeRoot = legacyId.isEmpty() ? QStringLiteral(":%1/theme").arg(resourceRoot)
                                               : QStringLiteral(":%1/themes/%2").arg(resourceRoot, legacyId);
    QDirIterator it(QStringLiteral(":%1").arg(resourceRoot), QDir::Files, QDirIterator::Subdirectories);
    qint64 totalBytes = 0;
    int resourceCount = 0;
    bool foundManifest = false;
    while (it.hasNext()) {
        const QString path = it.next();
        if (path.endsWith(QStringLiteral("/theme.json"), Qt::CaseInsensitive))
            foundManifest = true;
        totalBytes += QResource(path).uncompressedSize();
        const QString relative = path.mid(themeRoot.size() + 1);
        const bool inertLegacyFile = !legacyId.isEmpty() && (relative == QStringLiteral("Constants.qml")
            || relative == QStringLiteral("Theme.qml") || relative == QStringLiteral("qmldir"));
        if (++resourceCount > 4096 || totalBytes > 64LL * 1024 * 1024 || !path.startsWith(themeRoot + QLatin1Char('/')) || (!isAllowedThemeResource(path) && !inertLegacyFile)) {
            setError(QStringLiteral("Theme packages may contain data/assets only; forbidden resource: %1")
                         .arg(QFileInfo(path).fileName()));
            return false;
        }
    }
    if (!foundManifest) {
        setError(QStringLiteral("Theme package manifest is missing."));
        return false;
    }
    return true;
}

bool ThemeManager::parseDocument(const QByteArray &json, ThemeRecord *record, const QString &resourceRoot, const QString &filePath, bool builtIn)
{
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        setError(QStringLiteral("Invalid theme JSON: %1").arg(error.errorString()));
        return false;
    }
    const QVariantMap map = doc.object().toVariantMap();
    const QString id = map.value(QStringLiteral("id")).toString().trimmed();
    const QString name = map.value(QStringLiteral("name")).toString().trimmed();
    static const QRegularExpression idPattern(QStringLiteral("^[a-z0-9][a-z0-9_.-]{1,127}$"));
    if (!idPattern.match(id).hasMatch() || name.isEmpty() || name.size() > 160 || !map.value(QStringLiteral("tokens")).canConvert<QVariantMap>()) {
        setError(QStringLiteral("Theme id, name or tokens are invalid."));
        return false;
    }
    const auto api = doc.object().value(QStringLiteral("theme_api_version"));
    if (!api.isUndefined() && (!api.isDouble() || api.toDouble() != 1.0)) { setError(tr("Unsupported theme API version.")); return false; }
    const QString version = map.value(QStringLiteral("version"), QStringLiteral("1.0.0")).toString();
    if (version.size() > 64 || !LmgSemVer::parseSemVer(version).valid) { setError(QStringLiteral("Invalid theme version.")); return false; }
    for (const QString &section : {QStringLiteral("aliases"), QStringLiteral("surfaces")}) {
        if (map.contains(section) && map.value(section).metaType().id() != QMetaType::QVariantMap) { setError(QStringLiteral("Invalid theme %1 object.").arg(section)); return false; }
    }
    const QVariantMap tokens = map.value(QStringLiteral("tokens")).toMap();
    const QVariantMap aliases = map.value(QStringLiteral("aliases")).toMap();
    const QVariantMap surfaces = map.value(QStringLiteral("surfaces")).toMap();
    if (tokens.size() > kMaxTokens || aliases.size() > kMaxAliases || surfaces.size() > kMaxSurfaces) {
        setError(QStringLiteral("Theme token/alias/surface limits exceeded."));
        return false;
    }
    // Check the effective graph, including inherited aliases. An external token
    // can otherwise make a built-in alias cyclic and blank the entire UI.
    QVariantMap effective = m_records.value(m_defaultId).document.value(QStringLiteral("tokens")).toMap();
    const auto overlay = [&effective](const QVariantMap &entries, bool protect) {
        for (auto it=entries.cbegin();it!=entries.cend();++it)
            if (!protect || !isProtectedPrimitiveKey(it.key())) effective.insert(it.key(),it.value());
    };
    overlay(m_records.value(m_defaultId).document.value(QStringLiteral("aliases")).toMap(),false);
    overlay(tokens,!builtIn); overlay(aliases,!builtIn);
    for (auto it=effective.cbegin();it!=effective.cend();++it) {
        QSet<QString> seen; QString key=it.key();
        while (effective.contains(key)) {
            if (seen.contains(key) || seen.size() > kMaxAliasDepth) { setError(QStringLiteral("Cyclic or excessively deep theme alias: %1").arg(it.key())); return false; }
            seen.insert(key);
            const QVariant current=effective.value(key);
            if (current.metaType().id()!=QMetaType::QString) break;
            key=current.toString();
        }
    }
    for (auto it=surfaces.cbegin();it!=surfaces.cend();++it)
        if (it.value().metaType().id()!=QMetaType::QVariantMap) { setError(QStringLiteral("Invalid theme surface: %1").arg(it.key())); return false; }
    record->id = id;
    record->name = name;
    record->version = version;
    record->publisher = map.value(QStringLiteral("publisher"), QStringLiteral("Local")).toString().left(160);
    record->filePath = filePath;
    record->resourceRoot = resourceRoot;
    record->document = map;
    record->builtIn = builtIn;
    return true;
}

bool ThemeManager::recordContainsKey(const ThemeRecord &record, const QString &key) const
{
    return record.document.value(QStringLiteral("aliases")).toMap().contains(key)
        || record.document.value(QStringLiteral("tokens")).toMap().contains(key);
}

QVariant ThemeManager::resolveKey(const QString &key, int depth) const
{
    if (depth > kMaxAliasDepth)
        return QVariant{};
    const ThemeRecord active = m_records.value(m_activeId);
    const ThemeRecord fallback = m_records.value(m_defaultId);
    const QVariantMap aliases = active.document.value(QStringLiteral("aliases")).toMap();
    const QVariantMap tokens = active.document.value(QStringLiteral("tokens")).toMap();
    const QVariantMap fallbackAliases = fallback.document.value(QStringLiteral("aliases")).toMap();
    const QVariantMap fallbackTokens = fallback.document.value(QStringLiteral("tokens")).toMap();
    QVariant v;
    QString assetRoot = fallback.resourceRoot;
    if (isProtectedPrimitiveKey(key)) {
        if (fallbackAliases.contains(key))
            v = fallbackAliases.value(key);
        else
            v = fallbackTokens.value(key);
    } else if (aliases.contains(key)) {
        v = aliases.value(key); assetRoot = active.resourceRoot;
    } else if (tokens.contains(key)) {
        v = tokens.value(key); assetRoot = active.resourceRoot;
    } else if (fallbackAliases.contains(key)) {
        v = fallbackAliases.value(key);
    } else {
        v = fallbackTokens.value(key);
    }
    if (!v.isValid())
        return QVariant{};
    if (v.metaType().id() == QMetaType::QString) {
        const QString reference = v.toString();
        if (recordContainsKey(active, reference) || recordContainsKey(fallback, reference))
            return resolveKey(reference, depth + 1);
        if (reference.startsWith(QStringLiteral("./")))
            return assetRoot + QLatin1Char('/') + reference.mid(2);
    }
    return v;
}

QVariant ThemeManager::resolveNested(const QVariant &input, const QString &assetRoot, int depth) const
{
    if (depth > kMaxAliasDepth)
        return input;
    if (input.metaType().id() == QMetaType::QVariantMap) {
        QVariantMap out;
        const QVariantMap source = input.toMap();
        for (auto it = source.cbegin(); it != source.cend(); ++it)
            out.insert(it.key(), resolveNested(it.value(), assetRoot, depth + 1));
        return out;
    }
    if (input.metaType().id() == QMetaType::QVariantList) {
        QVariantList out;
        for (const QVariant &v : input.toList())
            out.push_back(resolveNested(v, assetRoot, depth + 1));
        return out;
    }
    if (input.metaType().id() == QMetaType::QString) {
        const QString string = input.toString();
        const ThemeRecord active = m_records.value(m_activeId);
        const ThemeRecord fallback = m_records.value(m_defaultId);
        if (recordContainsKey(active, string) || recordContainsKey(fallback, string))
            return resolveKey(string, depth + 1);
        if (string.startsWith(QStringLiteral("./")))
            return assetRoot + QLatin1Char('/') + string.mid(2);
    }
    return input;
}

QString ThemeManager::sha256File(const QString &path) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString{};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return QString{};
    return QString::fromLatin1(hash.result().toHex());
}

void ThemeManager::setError(const QString &message)
{
    m_lastError = message;
    emit errorOccurred(message);
}

void ThemeManager::bumpRevision()
{
    ++m_revision;
    emit revisionChanged();
}

void ThemeManager::restoreSelection()
{
    QSettings settings;
    const QString saved = settings.value(QStringLiteral("appearance/themeId"), m_defaultId).toString();
    if (m_records.contains(saved))
        m_activeId = saved;
    else
        m_activeId = m_defaultId;
    bumpRevision();
}

void ThemeManager::persistSelection() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/themeId"), m_activeId);
}
