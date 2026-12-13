// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QObject>
#include <QPointer>
#include <QThreadPool>
#include <QTimer>
class QQmlError;
#include <QString>
#include <QVariantList>
class QQmlEngine;
class QQmlApplicationEngine;
class PluginDiagnostics final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QVariantList records READ records NOTIFY recordsChanged)
    Q_PROPERTY(quint64 suppressedCount READ suppressedCount NOTIFY suppressedCountChanged)
    Q_PROPERTY(int count READ count NOTIFY recordsChanged)
public:
    explicit PluginDiagnostics(QObject *parent=nullptr);
    ~PluginDiagnostics() override;
    quint64 suppressedCount() const { return m_suppressed; }
    QString lastError() const; QVariantList records() const; int count() const;
    void attach(QQmlApplicationEngine *engine); void attachEngine(QQmlEngine *engine);
    void detachEngine(QQmlEngine *engine);
    void activate(const QString &gameId,const QString &version,const QString &source);
    Q_INVOKABLE void log(const QString &level,const QString &message);
    Q_INVOKABLE void log(const QString &level,const QString &message,const QString &source);
    Q_INVOKABLE void log(const QString &level,const QString &message,const QString &source,int line);
    Q_INVOKABLE bool exportText(const QString &path) const; Q_INVOKABLE bool exportJson(const QString &path) const;
    Q_INVOKABLE void clear();
signals:
    void suppressedCountChanged();
    void lastErrorChanged();void recordsChanged();void diagnostic(const QString &line);
private:
    void logWarnings(const QList<QQmlError> &errors, quint64 generation);
    QPointer<QQmlEngine> m_engine;
    QMetaObject::Connection m_warnings;
    quint64 m_generation = 0;
    QString suggestionFor(const QString &message) const;
    void suppress();
    void flush();
    QByteArray takeBatch();
    QThreadPool m_writer;
    QTimer m_flush;
    QByteArray m_batch;
    int m_batchRecords = 0;
    quint64 m_lastRecordGeneration = 0;
    quint64 m_pendingSuppressed = 0;
    quint64 m_suppressed = 0;
    QString m_gameId,m_version,m_source,m_lastError; QVariantList m_records;
    qint64 m_recordBytes=0;
};
