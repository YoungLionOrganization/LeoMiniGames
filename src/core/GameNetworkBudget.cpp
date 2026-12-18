// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameNetworkBudget.h"
#include <QPointer>
#include <QTimer>
#include <cstring>

namespace {
constexpr qint64 maxResponse = 4 * 1024 * 1024;
constexpr qint64 chunkSize = 64 * 1024;
}

bool GameNetworkBudget::reserve(qint64 upload)
{
    QMutexLocker lock(&m_mutex);
    if (m_retired || m_active >= 4 || upload < 0 || upload > 1024 * 1024
        || m_remaining <= 0 || upload > m_remaining)
        return false;
    ++m_active;
    m_remaining -= upload;
    return true;
}

bool GameNetworkBudget::consume(qint64 bytes)
{
    QMutexLocker lock(&m_mutex);
    if (m_retired || bytes < 0) return false;
    if (bytes > m_remaining) {
        m_remaining = 0;
        return false;
    }
    m_remaining -= bytes;
    return true;
}

void GameNetworkBudget::release()
{
    QMutexLocker lock(&m_mutex);
    --m_active;
}

void GameNetworkBudget::retire()
{
    {
        QMutexLocker lock(&m_mutex);
        m_retired = true;
    }
    emit retired();
}

GameNetworkReply::GameNetworkReply(QNetworkReply *source, std::shared_ptr<GameNetworkBudget> budget,
                                   int deadlineMs)
    : QNetworkReply(source->parent()), m_source(source), m_budget(std::move(budget))
{
    // Keep both replies owned by the manager. Qt enumerates replies during teardown.
    connect(this, &QObject::destroyed, source, &QObject::deleteLater);
    source->setReadBufferSize(chunkSize);
    setOperation(source->operation());
    setRequest(source->request());
    setUrl(source->url());
    open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    connect(m_budget.get(), &GameNetworkBudget::retired, this, &GameNetworkReply::abort);
    connect(source, &QNetworkReply::metaDataChanged, this, &GameNetworkReply::metadata);
    connect(source, &QNetworkReply::readyRead, this, &GameNetworkReply::drain);
    connect(source, &QNetworkReply::uploadProgress, this, &QNetworkReply::uploadProgress);
    connect(source, &QNetworkReply::finished, this, [this] {
        QPointer<GameNetworkReply> guard(this);
        drain();
        if (guard && m_source) finish(m_source->error());
    });
    QTimer::singleShot(deadlineMs, this, [this] { finish(TimeoutError); });
    if (!m_budget->consume(0))
        QTimer::singleShot(0, this, &GameNetworkReply::abort);
}

GameNetworkReply::~GameNetworkReply()
{
    if (!isFinished()) {
        m_budget->release();
        if (m_source) {
            disconnect(m_source, nullptr, this, nullptr);
            if (!m_source->isFinished()) m_source->abort();
        }
    }
}

void GameNetworkReply::metadata()
{
    if (isFinished()) return;
    if (m_source->header(QNetworkRequest::ContentLengthHeader).toLongLong() > maxResponse
        || m_source->attribute(QNetworkRequest::RedirectionTargetAttribute).isValid()) {
        finish(ContentAccessDenied);
        return;
    }
    setHeaders(m_source->headers());
    for (auto key : {QNetworkRequest::HttpStatusCodeAttribute, QNetworkRequest::HttpReasonPhraseAttribute})
        setAttribute(key, m_source->attribute(key));
    emit metaDataChanged();
}

void GameNetworkReply::drain()
{
    if (isFinished()) return;
    QPointer<GameNetworkReply> guard(this);
    while (m_source->bytesAvailable() > 0) {
        const QByteArray bytes = m_source->read(chunkSize);
        if (bytes.isEmpty()) break;
        if (!m_budget->consume(bytes.size()) || m_received + bytes.size() > maxResponse) {
            finish(ContentAccessDenied);
            return;
        }
        m_received += bytes.size();
        m_pending.append(bytes);
        emit readyRead();
        if (!guard || isFinished()) return;
        emit downloadProgress(m_received, -1);
        if (!guard || isFinished()) return;
    }
}

void GameNetworkReply::finish(NetworkError code)
{
    if (isFinished()) return;
    setFinished(true);
    m_budget->release();
    QPointer<GameNetworkReply> guard(this);
    if (code != NoError) {
        setError(code, QStringLiteral("External game network request failed or exceeded a limit."));
        if (m_source && !m_source->isFinished()) m_source->abort();
        if (!guard) return;
        emit errorOccurred(code);
    }
    if (m_source) m_source->deleteLater();
    emit finished();
}

void GameNetworkReply::abort()
{
    finish(OperationCanceledError);
}

qint64 GameNetworkReply::bytesAvailable() const
{
    return m_pending.size() + QNetworkReply::bytesAvailable();
}

qint64 GameNetworkReply::readData(char *data, qint64 size)
{
    const auto count = qMin<qint64>(size, m_pending.size());
    if (count <= 0) return isFinished() ? -1 : 0;
    std::memcpy(data, m_pending.constData(), count);
    m_pending.remove(0, count);
    return count;
}
