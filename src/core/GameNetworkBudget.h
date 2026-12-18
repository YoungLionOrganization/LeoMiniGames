// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once

#include <QMutex>
#include <QPointer>
#include <QNetworkReply>
#include <memory>

// QQmlEngine can create network managers on different threads.
class GameNetworkBudget final : public QObject
{
    Q_OBJECT
public:
    bool reserve(qint64 upload);
    bool consume(qint64 bytes);
    void release();
    void retire();
signals:
    void retired();
private:
    QMutex m_mutex;
    qint64 m_remaining = 64 * 1024 * 1024;
    int m_active = 0;
    bool m_retired = false;
};

class GameNetworkReply final : public QNetworkReply
{
public:
    GameNetworkReply(QNetworkReply *source, std::shared_ptr<GameNetworkBudget> budget,
                     int deadlineMs = 15000);
    ~GameNetworkReply() override;
    void abort() override;
    qint64 bytesAvailable() const override;
protected:
    qint64 readData(char *data, qint64 size) override;
private:
    void metadata();
    void drain();
    void finish(NetworkError code);
    QPointer<QNetworkReply> m_source;
    std::shared_ptr<GameNetworkBudget> m_budget;
    QByteArray m_pending;
    qint64 m_received = 0;
};
