// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/TlsRuntime.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QSslSocket>
#include <QDebug>

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    const QByteArray page = R"({"data":[{"id":"sample"}],"meta":{"page":1,"limit":1,"total":23,"pages":23}})";
    if (!TlsRuntime::validCatalogSample(page)
        || !TlsRuntime::validCatalogSample(R"({"data":[],"meta":{"page":1,"limit":1,"total":0,"pages":1}})"))
        qFatal("FAIL: valid first page rejected");
    if (TlsRuntime::validCatalogSample("<html>Access denied</html>")
        || TlsRuntime::validCatalogSample(R"({"error":"blocked"})")
        || TlsRuntime::validCatalogSample(QByteArray(page).replace("sample", " "))
        || TlsRuntime::validCatalogSample(QByteArray(page).replace("23", "0"))
        || TlsRuntime::validCatalogSample(QByteArray(page).replace("page\":1", "page\":2"))
        || TlsRuntime::validCatalogSample(QByteArray(page).replace("[{\"id\":\"sample\"}]", "[]")))
        qFatal("FAIL: invalid catalog response accepted");
    const QStringList original=QCoreApplication::libraryPaths(); QTemporaryDir empty;
    QCoreApplication::setLibraryPaths({empty.path()});
    if (TlsRuntime::initialize() || TlsRuntime::probe()!=10) qFatal("FAIL: missing backend must fail before HTTPS request");
    QCoreApplication::setLibraryPaths(original);
    if (!TlsRuntime::initialize() || QSslSocket::activeBackend().isEmpty()) qFatal("FAIL: restored plugin path must provide TLS backend");
    qInfo("PASS: actual Qt TLS plugin discovery rejects a missing backend and recovers with correct paths");
}
