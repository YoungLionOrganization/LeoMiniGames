// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "PluginDiagnostics.h"
#include <QQmlApplicationEngine>
#include <QQmlEngine>
#include <QQmlError>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QTextStream>
#include <QUrl>
namespace {
constexpr qint64 kLogLimit=2LL*1024LL*1024LL;
constexpr int kMaxRecords=500;
constexpr qsizetype kMessageChars=4096;
constexpr qsizetype kFieldChars=512;
// Bound processing before regular-expression matching. Redact common credential
// fields even if an oversized input was cut in the middle of a quoted value.
QString safeField(const QString &raw, qsizetype limit)
{
    QString value=raw.left(limit);
    static const QRegularExpression bearer(QStringLiteral(R"rx((\b(?:bearer|basic)\s+)[^\s,;]+)rx"),QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression credentials(QStringLiteral(R"rx((["']?\b(?:authorization|proxy-authorization|password|passwd|secret|client[_-]?secret|access[_-]?token|refresh[_-]?token|token|api[_-]?key|cookie|set-cookie)\b["']?\s*[:=]\s*)(?:"[^"]*(?:"|$)|'[^']*(?:'|$)|[^\r\n,;&]+))rx"),QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression urlUserInfo(QStringLiteral(R"rx((://)[^/\s@]+@)rx"));
    value.replace(bearer,QStringLiteral("\\1[REDACTED]"));
    value.replace(credentials,QStringLiteral("\\1[REDACTED]"));
    value.replace(urlUserInfo,QStringLiteral("\\1[REDACTED]@"));
    QString escaped;
    escaped.reserve(value.size());
    for (QChar ch : value) {
        if (ch == QLatin1Char('\n')) escaped += QStringLiteral("\\n");
        else if (ch == QLatin1Char('\r')) escaped += QStringLiteral("\\r");
        else if (ch == QLatin1Char('\t')) escaped += QStringLiteral("\\t");
        else if (ch.category()==QChar::Other_Control || ch.category()==QChar::Other_Format
                 || ch.category()==QChar::Separator_Line || ch.category()==QChar::Separator_Paragraph)
            escaped += QStringLiteral("?");
        else escaped += ch;
        if (escaped.size() >= limit) break;
    }
    if (raw.size()>limit || escaped.size()>=limit) {
        escaped=escaped.left(limit-1);
        escaped += QChar(0x2026);
    }
    return escaped;
}
qint64 recordBytes(const QVariant &record)
{
    return QJsonDocument::fromVariant(record).toJson(QJsonDocument::Compact).size();
}
void appendBatch(const QByteArray &batch)
{
    const QString root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (root.isEmpty() || !QDir(root).mkpath(QStringLiteral("logs"))) return;
    const QString path = root + QStringLiteral("/logs/plugins.log");
    if (QFileInfo(path).size() + batch.size() > kLogLimit) {
        QFile::remove(path + QStringLiteral(".2"));
        QFile::rename(path + QStringLiteral(".1"), path + QStringLiteral(".2"));
        if (!QFile::rename(path, path + QStringLiteral(".1"))) return;
    }
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Append)) file.write(batch);
}
}

PluginDiagnostics::PluginDiagnostics(QObject *parent) : QObject(parent)
{
    m_writer.setMaxThreadCount(1);
    m_flush.setInterval(100);
    m_flush.setSingleShot(true);
    connect(&m_flush, &QTimer::timeout, this, &PluginDiagnostics::flush);
}

PluginDiagnostics::~PluginDiagnostics()
{
    m_flush.stop();
    m_writer.waitForDone();
    if (!m_batch.isEmpty() || m_pendingSuppressed) appendBatch(takeBatch());
}

QByteArray PluginDiagnostics::takeBatch()
{
    if (m_pendingSuppressed) {
        m_batch += "diagnostics suppressed=" + QByteArray::number(m_pendingSuppressed) + '\n';
        m_pendingSuppressed = 0;
    }
    m_batchRecords = 0;
    QByteArray batch;
    batch.swap(m_batch);
    return batch;
}

void PluginDiagnostics::flush()
{
    // Keep one bounded pending batch while the previous write is in flight.
    if (m_writer.activeThreadCount()) {
        m_flush.start();
        return;
    }
    const bool report = m_pendingSuppressed != 0;
    m_writer.start([batch = takeBatch()] { appendBatch(batch); });
    if (report) emit suppressedCountChanged();
}

void PluginDiagnostics::suppress()
{
    ++m_pendingSuppressed;
    ++m_suppressed;
}
QString PluginDiagnostics::lastError() const{return m_lastError;} QVariantList PluginDiagnostics::records() const{return m_records;} int PluginDiagnostics::count() const{return m_records.size();}
QString PluginDiagnostics::suggestionFor(const QString&m)const{const QString v=m.toLower();if(v.contains(QStringLiteral("binding loop")))return QStringLiteral("Break the circular QML binding and store one side as explicit state.");if(v.contains(QStringLiteral("undefined")))return QStringLiteral("Guard the value and provide a typed default before assigning it.");if(v.contains(QStringLiteral("no such file"))||v.contains(QStringLiteral("not found")))return QStringLiteral("Check the RCC prefix, alias and case-sensitive resource path.");if(v.contains(QStringLiteral("audio"))||v.contains(QStringLiteral("decode")))return QStringLiteral("Use a named effect or a valid local qrc:/ URL and capability-probe audio.");return QString{};}
void PluginDiagnostics::attach(QQmlApplicationEngine *engine)
{
    if (!engine) return;
    // The host engine outlives individual games.
    connect(engine, &QQmlEngine::warnings, this, [this](const QList<QQmlError> &errors) {
        logWarnings(errors, m_generation);
    });
}

void PluginDiagnostics::logWarnings(const QList<QQmlError> &errors, quint64 generation)
{
    for (const auto &error : errors) {
        if (generation != m_generation) return;
        log(QStringLiteral("qml"), error.description(), error.url().toString(), error.line());
    }
}

void PluginDiagnostics::detachEngine(QQmlEngine *engine)
{
    if (engine != m_engine) return;
    ++m_generation;
    disconnect(m_warnings);
    m_engine.clear();
}

void PluginDiagnostics::attachEngine(QQmlEngine *engine)
{
    if (!engine) return;
    detachEngine(m_engine);
    m_engine = engine;
    m_warnings = connect(engine, &QQmlEngine::warnings, this,
        [this, generation = m_generation](const QList<QQmlError> &errors) {
            logWarnings(errors, generation);
        });
}

void PluginDiagnostics::activate(const QString &gameId, const QString &version, const QString &source)
{
    detachEngine(m_engine);
    m_gameId = safeField(gameId, kFieldChars);
    m_version = safeField(version, kFieldChars);
    m_source = safeField(source, kFieldChars);
    m_lastError.clear();
    m_records.clear();
    m_recordBytes = 0;
    emit lastErrorChanged();
    emit recordsChanged();
}
void PluginDiagnostics::log(const QString &level,const QString &message){log(level,message,QString{},0);} void PluginDiagnostics::log(const QString &level,const QString &message,const QString &source){log(level,message,source,0);}
void PluginDiagnostics::log(const QString &level,const QString &message,const QString &source,int line)
{
    if (m_batchRecords >= 64) {
        suppress();
        return;
    }
    // Compare only against already redacted data. Never cache raw credentials.
    const auto duplicate = [&](const QString &severity, const QString &body, const QString &file) {
        if (!m_batchRecords || m_lastRecordGeneration != m_generation || m_records.isEmpty())
            return false;
        const auto last = m_records.constLast().toMap();
        return last.value(QStringLiteral("severity")) == severity
            && last.value(QStringLiteral("file")) == file
            && last.value(QStringLiteral("line")) == line
            && last.value(QStringLiteral("message")) == body;
    };
    if (duplicate(level, message, source)) {
        suppress();
        return;
    }
    const QString safeMessage=safeField(message,kMessageChars);
    if(safeMessage.trimmed().isEmpty())return;
    const QString timestamp=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    const QString normalizedLevel=safeField(level,kFieldChars).trimmed().toLower();
    const QString safeSource=safeField(source,kFieldChars);
    if ((level != normalizedLevel || message != safeMessage || source != safeSource)
        && duplicate(normalizedLevel, safeMessage, safeSource)) {
        suppress();
        return;
    }
    if (!m_flush.isActive()) m_flush.start();
    const QString text = QStringLiteral("%1 [%2] game=%3 version=%4 type=%5 source=%6:%7 %8")
        .arg(timestamp, normalizedLevel, m_gameId, m_version, m_source, safeSource).arg(line).arg(safeMessage);
    const QByteArray encoded = text.toUtf8();
    if (m_batch.size() + encoded.size() + 1 > 256 * 1024) {
        suppress();
        return;
    }
    m_batch += encoded;
    m_batch += '\n';
    ++m_batchRecords;
    m_lastRecordGeneration = m_generation;
    const QVariantMap record{{QStringLiteral("timestamp"),timestamp},{QStringLiteral("severity"),normalizedLevel},{QStringLiteral("gameId"),m_gameId},{QStringLiteral("version"),m_version},{QStringLiteral("runtimeSource"),m_source},{QStringLiteral("file"),safeSource},{QStringLiteral("line"),line},{QStringLiteral("message"),safeMessage},{QStringLiteral("suggestion"),suggestionFor(safeMessage)}};
    m_records.append(record);
    m_recordBytes+=recordBytes(record)+1;
    while(m_records.size()>kMaxRecords || m_recordBytes>kLogLimit) {
        m_recordBytes-=recordBytes(m_records.first())+1;
        m_records.removeFirst();
    }
    const auto generation = m_generation;
    emit recordsChanged();
    if (generation != m_generation) return;
    if(normalizedLevel==QStringLiteral("error")||normalizedLevel==QStringLiteral("qml")){
        if(m_lastError!=safeMessage){m_lastError=safeMessage;emit lastErrorChanged();}
    }
    if (generation == m_generation) emit diagnostic(text);
}
namespace {
template<class Write>
bool writeExport(const QString &path, QIODevice::OpenMode mode, Write write)
{
    const QUrl url(path);
    const QString local = url.isLocalFile() ? url.toLocalFile() : path;
    if (local.isEmpty()) return false;
#ifdef Q_OS_ANDROID
    // A document provider owns its URI and may not support sibling files.
    if (url.scheme() == QStringLiteral("content")) {
        QFile file(local);
        return file.open(mode | QIODevice::Truncate) && write(file) && file.flush();
    }
#endif
    QSaveFile file(local);
    return file.open(mode) && write(file) && file.commit();
}
}

bool PluginDiagnostics::exportText(const QString &path) const
{
    return writeExport(path, QIODevice::WriteOnly | QIODevice::Text, [this](QIODevice &file) {
        QTextStream out(&file);
        for (const auto &record : m_records) {
            const auto fields = record.toMap();
            out << fields.value(QStringLiteral("timestamp")).toString() << " ["
                << fields.value(QStringLiteral("severity")).toString() << "] "
                << fields.value(QStringLiteral("file")).toString() << ':'
                << fields.value(QStringLiteral("line")).toInt() << ' '
                << fields.value(QStringLiteral("message")).toString() << '\n';
        }
        out.flush();
        return out.status() == QTextStream::Ok;
    });
}

bool PluginDiagnostics::exportJson(const QString &path) const
{
    return writeExport(path, QIODevice::WriteOnly, [this](QIODevice &file) {
        const auto bytes = QJsonDocument::fromVariant(m_records).toJson(QJsonDocument::Indented);
        return file.write(bytes) == bytes.size();
    });
}
void PluginDiagnostics::clear(){const bool had=!m_lastError.isEmpty()||!m_records.isEmpty();m_lastError.clear();m_records.clear();m_recordBytes=0;if(had){emit lastErrorChanged();emit recordsChanged();}}
