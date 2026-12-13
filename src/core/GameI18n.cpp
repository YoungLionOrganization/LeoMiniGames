// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameI18n.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lmgI18nLog, "lmg.i18n")
namespace {
constexpr qint64 kMaxLocaleFileBytes = 2 * 1024 * 1024;
constexpr qint64 kMaxLocaleCacheBytes = 4 * 1024 * 1024;
constexpr qsizetype kMaxCachedLocales = 16;
constexpr qsizetype kMaxLocaleIssues = 128;
constexpr qint64 kCacheEntryOverhead = 256;
}

GameI18n::GameI18n(QObject *parent) : QObject(parent) {}
QString GameI18n::gameId() const { return m_gameId; }
QString GameI18n::language() const { return m_language; }
QString GameI18n::defaultLocale() const { return m_defaultLocale; }

QStringList GameI18n::capabilities() const
{
    return {QStringLiteral("fallback-chain"), QStringLiteral("runtime-language"),
            QStringLiteral("placeholders"), QStringLiteral("plural-one-other"),
            QStringLiteral("missing-key-signal"), QStringLiteral("locale-normalization")};
}

QString GameI18n::normalized(const QString &locale) const
{
    QString v = locale.trimmed().toLower();
    v.replace(QLatin1Char('-'), QLatin1Char('_'));
    // File names use lowercase underscore-separated BCP47 language, script,
    // region and variant subtags. Extensions/private-use are not file names.
    static const QRegularExpression safe(QStringLiteral(R"(\A[a-z]{2,3}(?:_[a-z]{4})?(?:_(?:[a-z]{2}|[0-9]{3}))?(?:_(?:[a-z0-9]{5,8}|[0-9][a-z0-9]{3}))*\z)"));
    return v.size() <= 64 && safe.match(v).hasMatch() ? v : QStringLiteral("en");
}

void GameI18n::clearCache()
{
    m_cache.clear();
    m_lru.clear();
    m_cacheBytes = 0;
    m_localeIssues.clear();
}

QString GameI18n::localeIssue(const QString &locale) const
{
    return m_localeIssues.value(normalized(locale));
}

void GameI18n::recordLocaleIssue(const QString &code, const QString &reason) const
{
    if (m_localeIssues.contains(code) || m_localeIssues.size() >= kMaxLocaleIssues) return;
    m_localeIssues.insert(code, reason);
    qCWarning(lmgI18nLog).noquote() << "locale_bundle" << "game=" << m_gameId
                                   << "locale=" << code << "reason=" << reason;
}

QJsonObject GameI18n::loadLocale(const QString &locale) const
{
    const QString code = normalized(locale);
    const auto cached = m_cache.constFind(code);
    if (cached != m_cache.cend()) {
        m_lru.removeAll(code);
        m_lru.append(code);
        return cached->object;
    }
    if (m_gameId.isEmpty()) return QJsonObject{};
    QJsonObject object;
    QString issue;
    qint64 weight = kCacheEntryOverhead;
    QFile file(QStringLiteral(":/mods/%1/i18n/%2.json").arg(m_gameId, code));
    if (!file.exists()) {
        // Missing intermediate fallback candidates are expected. Report missing
        // declared or explicitly selected/default bundles, not every fallback.
        if (m_locales.contains(code) || code == m_language || code == m_defaultLocale)
            issue = QStringLiteral("missing");
    } else if (!file.open(QIODevice::ReadOnly)) {
        issue = QStringLiteral("unreadable");
    } else {
        const QByteArray bytes = file.read(kMaxLocaleFileBytes + 1);
        if (bytes.size() > kMaxLocaleFileBytes) {
            issue = QStringLiteral("oversized");
        } else if (file.error() != QFileDevice::NoError) {
            issue = QStringLiteral("unreadable");
        } else {
            QJsonParseError error;
            const QJsonDocument doc = QJsonDocument::fromJson(bytes, &error);
            if (error.error != QJsonParseError::NoError || !doc.isObject()) {
                issue = QStringLiteral("malformed");
            } else {
                object = doc.object();
                // Retain compact, implicitly shared JSON rather than expanding
                // every translation to a QVariantMap. Budget serialized input
                // bytes plus entry overhead; this is not exact heap accounting.
                weight += bytes.size();
            }
        }
    }
    while (!m_lru.isEmpty() &&
           (m_cache.size() >= kMaxCachedLocales || m_cacheBytes + weight > kMaxLocaleCacheBytes)) {
        const QString victim = m_lru.takeFirst();
        m_cacheBytes -= m_cache.take(victim).bytes;
    }
    m_cache.insert(code, CacheEntry{object, weight});
    m_cacheBytes += weight;
    m_lru.append(code);
    if (!issue.isEmpty()) recordLocaleIssue(code, issue);
    return object;
}

QStringList GameI18n::fallbackChain() const
{
    const auto candidates = [](const QString &locale) {
        QStringList result{locale};
        const QStringList parts = locale.split(QLatin1Char('_'));
        const QString language = parts.first();
        QString script, region;
        int index = 1;
        if (index < parts.size() && parts[index].size() == 4 && parts[index][0].isLetter())
            script = parts[index++];
        if (index < parts.size() && (parts[index].size() == 2 || parts[index].size() == 3))
            region = parts[index++];
        const QString root = parts.mid(0, index).join(QLatin1Char('_'));
        result << root;
        if (!script.isEmpty()) result << language + QLatin1Char('_') + script;
        if (!region.isEmpty()) result << language + QLatin1Char('_') + region;
        // Historical Chinese package names remain valid fallbacks.
        if (language == QStringLiteral("zh")) {
            const bool traditional = script == QStringLiteral("hant")
                || (script.isEmpty() && (region == QStringLiteral("tw") || region == QStringLiteral("hk") || region == QStringLiteral("mo")));
            result << (traditional ? QStringLiteral("zh_tw") : QStringLiteral("zh_cn"));
        }
        result << language;
        return result;
    };
    QStringList chain = candidates(normalized(m_language));
    chain.append(candidates(normalized(m_defaultLocale)));
    chain.append(QStringLiteral("en"));
    QSet<QString> seen;
    QStringList unique;
    for (const QString &locale : chain) {
        if (!locale.isEmpty() && !seen.contains(locale)) {
            seen.insert(locale);
            unique.append(locale);
        }
    }
    return unique;
}

QVariant GameI18n::lookup(const QString &key) const
{
    if (key.isEmpty())
        return QVariant();
    for (const QString &locale : fallbackChain()) {
        const QJsonObject map = loadLocale(locale);
        const auto it = map.constFind(key);
        if (it != map.constEnd()) {
            const QVariant value = it.value().toVariant();
            if (value.isValid()) return value;
        }
    }
    return QVariant();
}

bool GameI18n::hasKey(const QString &key) const
{
    return lookup(key).isValid();
}

QString GameI18n::text(const QString &key)
{
    return text(key, QString{});
}

QString GameI18n::text(const QString &key, const QString &fallback)
{
    const QVariant value = lookup(key);
    if (value.isValid() && value.canConvert<QString>())
        return value.toString();
    emit missingKey(key, normalized(m_language));
    return fallback.isEmpty() ? key : fallback;
}

QString GameI18n::applyArguments(QString value, const QVariantMap &arguments)
{
    QMap<int, QString> indices;
    int positional = 1;
    for (auto it = arguments.constBegin(); it != arguments.constEnd(); ++it) {
        bool numeric = false;
        const int explicitIndex = it.key().toInt(&numeric);
        const int index = numeric && explicitIndex > 0 ? explicitIndex : positional++;
        // Retain the first argument for an index, as in the original API.
        if (!indices.contains(index))
            indices.insert(index, it.value().toString());
    }

    static const QRegularExpression token(QStringLiteral(R"(%\{([^}]+)\}|\{%([^}]+)\}|%([1-9][0-9]*))"));
    QString result;
    qsizetype cursor = 0;
    auto matches = token.globalMatch(value);
    while (matches.hasNext()) {
        const auto match = matches.next();
        result += value.mid(cursor, match.capturedStart() - cursor);
        const QString named = match.captured(1).isEmpty() ? match.captured(2) : match.captured(1);
        if (!named.isEmpty() && arguments.contains(named)) {
            result += arguments.value(named).toString();
        } else if (!match.captured(3).isEmpty()) {
            bool ok = false;
            const int index = match.captured(3).toInt(&ok);
            result += ok && indices.contains(index) ? indices.value(index) : match.captured();
        } else {
            result += match.captured();
        }
        cursor = match.capturedEnd();
    }
    result += value.mid(cursor);
    return result;
}

QString GameI18n::format(const QString &key, const QVariantMap &arguments)
{
    return format(key, arguments, QString{});
}

QString GameI18n::format(const QString &key, const QVariantMap &arguments, const QString &fallback)
{
    return applyArguments(text(key, fallback), arguments);
}

QString GameI18n::plural(const QString &key, qint64 count)
{
    return plural(key, count, QString{});
}

QString GameI18n::plural(const QString &key, qint64 count, const QString &fallback)
{
    const QString formKey = key + (count == 1 ? QStringLiteral(".one") : QStringLiteral(".other"));
    QVariantMap args{{QStringLiteral("count"), count}, {QStringLiteral("1"), count}};
    if (hasKey(formKey))
        return format(formKey, args, fallback);
    if (hasKey(key))
        return format(key, args, fallback);
    emit missingKey(key, normalized(m_language));
    return applyArguments(fallback.isEmpty() ? key : fallback, args);
}

void GameI18n::activate(const QString &gameId, const QString &defaultLocale, const QStringList &locales)
{
    QStringList normalizedLocales;
    QSet<QString> seen;
    for (const QString &locale : locales) {
        const QString value = normalized(locale);
        if (!seen.contains(value)) {
            seen.insert(value);
            normalizedLocales.append(value);
        }
    }
    const QString normalizedDefault = normalized(defaultLocale);
    if (!seen.contains(normalizedDefault))
        normalizedLocales.append(normalizedDefault);
    const bool different = m_gameId != gameId || m_defaultLocale != normalizedDefault || m_locales != normalizedLocales;
    m_gameId = gameId;
    m_defaultLocale = normalizedDefault;
    m_locales = normalizedLocales;
    clearCache();
    if (different)
        emit changed();
}

void GameI18n::setLanguage(const QString &language)
{
    const QString value = normalized(language);
    if (m_language == value)
        return;
    m_language = value;
    emit languageChanged();
    emit changed();
}
