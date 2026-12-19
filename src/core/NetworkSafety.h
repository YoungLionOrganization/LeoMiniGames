// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QHostAddress>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSet>
#include <QTimer>

namespace NetworkSafety {
// A catalog or ticket can name a CDN. Redirects cannot expand that grant.
inline bool packageUrlAllowed(const QUrl &url)
{
    if (!url.isValid() || url.scheme() != QStringLiteral("https") || !url.userInfo().isEmpty())
        return false;
    QString host = url.host();
    if (host.endsWith(QLatin1Char('.'))) host.chop(1);
    const QHostAddress address(host);
    if (!address.isNull())
        return address.isGlobal() && !address.isPrivateUse() && !address.isSiteLocal();
    return host.contains(QLatin1Char('.')) && !host.endsWith(QStringLiteral(".localhost"))
        && !host.endsWith(QStringLiteral(".local"));
}

inline QNetworkReply *getPackage(QNetworkAccessManager *network, const QUrl &url)
{
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/octet-stream");
    request.setTransferTimeout(60000);
    request.setMaximumRedirectsAllowed(5);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    auto *reply = network->get(request);
    QObject::connect(reply, &QNetworkReply::redirected, reply,
        [reply, url, visited = QSet<QUrl>{url.adjusted(QUrl::RemoveFragment)}](const QUrl &target) mutable {
            const QUrl next = target.adjusted(QUrl::RemoveFragment);
            if (!packageUrlAllowed(next) || next.host() != url.host() || next.port(443) != url.port(443)
                || visited.contains(next)) {
                reply->abort();
                return;
            }
            visited.insert(next);
            reply->redirectAllowed();
        });
    return reply;
}

// For small JSON replies that are consumed at finished(). Enforce the limit
// while receiving, including chunked/decompressed bodies and slow responses.
inline void boundJsonReply(QNetworkReply *reply, qint64 limit, int deadlineMs = 30000)
{
    reply->setReadBufferSize(limit + 1);
    const auto check = [reply, limit] {
        if (reply->bytesAvailable() > limit ||
            reply->header(QNetworkRequest::ContentLengthHeader).toLongLong() > limit) {
            reply->setProperty("lmgResponseTooLarge", true);
            reply->abort();
        }
    };
    QObject::connect(reply, &QIODevice::readyRead, reply, check);
    QObject::connect(reply, &QNetworkReply::metaDataChanged, reply, check);
    auto *deadline = new QTimer(reply);
    deadline->setSingleShot(true);
    QObject::connect(deadline, &QTimer::timeout, reply, [reply] {
        reply->setProperty("lmgDeadlineExceeded", true);
        reply->abort();
    });
    QObject::connect(reply, &QNetworkReply::finished, deadline, &QTimer::stop);
    deadline->start(deadlineMs);
}
}
