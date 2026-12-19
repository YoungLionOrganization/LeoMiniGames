// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameNetworkBudget.h"
#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QEventLoop>
#include <QTimer>

static void check(bool ok, const char *what)
{
    if (!ok) qFatal("FAIL: %s", what);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTcpServer server;
    check(server.listen(QHostAddress::LocalHost), "loopback server");
    QByteArray response;
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
        auto *socket = server.nextPendingConnection();
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
            socket->readAll();
            if (!response.isEmpty()) socket->write(response);
        });
    });
    QNetworkAccessManager manager;
    manager.setProxy(QNetworkProxy::NoProxy);
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort())));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    auto budget = std::make_shared<GameNetworkBudget>();
    const auto get = [&](int timeout = 2000) {
        check(budget->reserve(0), "reserve transfer");
        return new GameNetworkReply(manager.get(request), budget, timeout);
    };
    const auto wait = [](QNetworkReply *reply) {
        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QTimer::singleShot(4000, &loop, &QEventLoop::quit);
        if (!reply->isFinished()) loop.exec();
        check(reply->isFinished(), "bounded completion");
    };
    response = "HTTP/1.1 200 OK\r\nContent-Length: 3\r\nConnection: close\r\n\r\nabc";
    auto *ok = get();
    wait(ok);
    check(ok->error() == QNetworkReply::NoError && ok->readAll() == "abc", "small response");
    response = "HTTP/1.1 200 OK\r\nContent-Length: 99999999\r\n\r\n";
    auto *large = get();
    wait(large);
    check(large->error() != QNetworkReply::NoError, "declared oversize");
    response = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n" + QByteArray(5 * 1024 * 1024, 'x');
    auto *stream = get();
    wait(stream);
    check(stream->error() != QNetworkReply::NoError && stream->bytesAvailable() <= 4 * 1024 * 1024, "stream limit");
    response = "HTTP/1.1 302 Found\r\nLocation: /other\r\nContent-Length: 0\r\n\r\n";
    auto *redirect = get();
    wait(redirect);
    check(redirect->error() == QNetworkReply::ContentAccessDenied, "redirect denied");
    response.clear();
    delete get();
    auto *slow = get(100);
    wait(slow);
    check(slow->error() == QNetworkReply::TimeoutError, "absolute deadline");
    check(!budget->reserve(-1) && !budget->reserve(1024 * 1024 + 1), "upload limits");
    QList<QNetworkReply *> replies;
    for (int i = 0; i < 4; ++i) replies.append(get());
    check(!budget->reserve(0), "shared concurrency");
    budget->retire();
    for (auto *reply : replies)
        check(reply->isFinished() && reply->error() == QNetworkReply::OperationCanceledError, "retirement");
    check(!budget->reserve(0), "retired session denied");
    GameNetworkBudget exhausted;
    check(exhausted.reserve(1) && !exhausted.consume(64 * 1024 * 1024)
          && !exhausted.reserve(0), "overrun exhausts residual budget");
    GameNetworkBudget next;
    check(next.reserve(0) && next.consume(64 * 1024 * 1024) && !next.consume(1), "fresh aggregate limit");
    qInfo("Game network budget checks passed");
}
