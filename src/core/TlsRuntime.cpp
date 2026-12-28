// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "TlsRuntime.h"
#include "NetworkSafety.h"
#include <QCoreApplication>
#include <QSslSocket>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QEventLoop>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

bool TlsRuntime::initialize() {
#ifdef Q_OS_ANDROID
    qputenv("ANDROID_OPENSSL_SUFFIX", "_3");
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject info = context.callObjectMethod("getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;");
    const QString path = info.getObjectField<jstring>("nativeLibraryDir").toString();
    if (!path.isEmpty()) QCoreApplication::addLibraryPath(path);
    if (QSslSocket::availableBackends().contains(QStringLiteral("openssl"))) QSslSocket::setActiveBackend(QStringLiteral("openssl"));
#endif
    const bool ready = QSslSocket::supportsSsl();
    qInfo().noquote() << "LeoMiniGames TLS:" << diagnostic();
    return ready;
}
QString TlsRuntime::diagnostic() {
    return QStringLiteral("backend=%1; available=%2; OpenSSL=%3; pluginPaths=%4")
        .arg(QSslSocket::activeBackend(), QSslSocket::availableBackends().join(','), QSslSocket::sslLibraryVersionString(), QCoreApplication::libraryPaths().join(';'));
}
// The probe requests one item, so its page count can exceed the number
// of pages allowed for a normal 100-item catalog refresh.
bool TlsRuntime::validCatalogSample(const QByteArray &body) {
    const auto root = QJsonDocument::fromJson(body).object();
    const auto data = root.value(QStringLiteral("data"));
    const auto meta = root.value(QStringLiteral("meta")).toObject();
    const int total = meta.value(QStringLiteral("total")).toInt(-1);
    if (!data.isArray() || total < 0 || meta.value(QStringLiteral("page")).toInt() != 1
        || meta.value(QStringLiteral("limit")).toInt() != 1
        || meta.value(QStringLiteral("pages")).toInt(-1) != qMax(1, total))
        return false;
    const auto rows = data.toArray();
    if (total == 0) return rows.isEmpty();
    if (rows.size() != 1) return false;
    const auto id = rows.first().toObject().value(QStringLiteral("id")).toString();
    return !id.trimmed().isEmpty() && id.size() <= 128;
}

static int probeCatalog(const QString &kind) {
    QNetworkAccessManager network;
    QEventLoop loop;
    QNetworkRequest request(QUrl(QStringLiteral("https://leominigames.younglion.xyz/api/v1/%1?limit=1").arg(kind)));
    // Match the production catalog request instead of Qt's default HTTP identity.
    request.setRawHeader("Accept", "application/json");
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("LeoMiniGames/%1").arg(QCoreApplication::applicationVersion()));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    QNetworkReply *reply = network.get(request);
    NetworkSafety::boundJsonReply(reply, 2*1024*1024, 30000);
    bool encrypted = false;
    QObject::connect(reply, &QNetworkReply::encrypted, &loop, [&] { encrypted = true; });
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (!encrypted || reply->error()!=QNetworkReply::NoError || status!=200) {
        // Keep the production HTTP 200 and certificate gate strict. Log only
        // selected response metadata, never the response body or credentials.
        qCritical().noquote() << "FAIL: HTTPS catalog probe:" << reply->errorString()
                              << "HTTP" << status << "encrypted=" << encrypted
                              << "server=" << reply->rawHeader("Server")
                              << "cf-ray=" << reply->rawHeader("CF-Ray")
                              << "cf-mitigated=" << reply->rawHeader("CF-Mitigated")
                              << "content-type=" << reply->rawHeader("Content-Type")
                              << kind << TlsRuntime::diagnostic();
        return 11;
    }
    if (!TlsRuntime::validCatalogSample(reply->readAll())) {
        qCritical().noquote() << "FAIL: HTTPS catalog probe: invalid catalog JSON" << kind << "HTTP" << status;
        return 12;
    }
    qInfo().noquote() << "Validated catalog JSON" << kind << "HTTP" << status;
    return 0;
}

int TlsRuntime::probe() {
    if (!QSslSocket::supportsSsl()) { qCritical().noquote() << "FAIL: TLS backend unavailable:" << diagnostic(); return 10; }
    for (const auto &kind : {QStringLiteral("mods"), QStringLiteral("themes")}) {
        const int result = probeCatalog(kind);
        if (result != 0) return result;
    }
    qInfo().noquote() << "PASS: HTTPS catalog probe; certificate validated;" << diagnostic(); return 0;
}
