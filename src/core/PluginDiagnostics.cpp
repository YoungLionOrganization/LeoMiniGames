// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "PluginDiagnostics.h"
#include <QQmlApplicationEngine>
#include <QQmlEngine>
#include <QQmlError>
#include <QDateTime>
#include <QDir>
#include <QFile>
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
}
PluginDiagnostics::PluginDiagnostics(QObject *parent):QObject(parent){}
QString PluginDiagnostics::lastError() const{return m_lastError;} QVariantList PluginDiagnostics::records() const{return m_records;} int PluginDiagnostics::count() const{return m_records.size();}
QString PluginDiagnostics::logPath() const{const QString d=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+QStringLiteral("/logs");QDir().mkpath(d);return d+QStringLiteral("/plugins.log");}
void PluginDiagnostics::rotateIfNeeded() const{const QString p=logPath();QFileInfo i(p);if(i.exists()&&i.size()>kLogLimit){QFile::remove(p+QStringLiteral(".2"));QFile::rename(p+QStringLiteral(".1"),p+QStringLiteral(".2"));QFile::rename(p,p+QStringLiteral(".1"));}}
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
    const QString safeMessage=safeField(message,kMessageChars);
    if(safeMessage.trimmed().isEmpty())return;
    const QString timestamp=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    const QString normalizedLevel=safeField(level,kFieldChars).trimmed().toLower();
    const QString safeSource=safeField(source,kFieldChars);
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
    const QString text=QStringLiteral("%1 [%2] game=%3 version=%4 type=%5 source=%6:%7 %8").arg(timestamp,normalizedLevel,m_gameId,m_version,m_source,safeSource).arg(line).arg(safeMessage);
    rotateIfNeeded();
    QFile f(logPath());
    if(f.open(QIODevice::WriteOnly|QIODevice::Append|QIODevice::Text)){
        QTextStream out(&f);out<<text<<'\n';
    }
    if(normalizedLevel==QStringLiteral("error")||normalizedLevel==QStringLiteral("qml")){
        if(m_lastError!=safeMessage){m_lastError=safeMessage;emit lastErrorChanged();}
    }
    if (generation == m_generation) emit diagnostic(text);
}
bool PluginDiagnostics::exportText(const QString &path) const{const QString local=QUrl(path).isLocalFile()?QUrl(path).toLocalFile():path;if(local.isEmpty())return false;QFile f(local);if(!f.open(QIODevice::WriteOnly|QIODevice::Truncate|QIODevice::Text))return false;QTextStream out(&f);for(const QVariant&r:m_records){const QVariantMap m=r.toMap();out<<m.value(QStringLiteral("timestamp")).toString()<<" ["<<m.value(QStringLiteral("severity")).toString()<<"] "<<m.value(QStringLiteral("file")).toString()<<':'<<m.value(QStringLiteral("line")).toInt()<<' '<<m.value(QStringLiteral("message")).toString()<<'\n';}return true;}
bool PluginDiagnostics::exportJson(const QString &path) const{const QString local=QUrl(path).isLocalFile()?QUrl(path).toLocalFile():path;if(local.isEmpty())return false;QFile f(local);if(!f.open(QIODevice::WriteOnly|QIODevice::Truncate))return false;return f.write(QJsonDocument::fromVariant(m_records).toJson(QJsonDocument::Indented))>=0;}
void PluginDiagnostics::clear(){const bool had=!m_lastError.isEmpty()||!m_records.isEmpty();m_lastError.clear();m_records.clear();m_recordBytes=0;if(had){emit lastErrorChanged();emit recordsChanged();}}
