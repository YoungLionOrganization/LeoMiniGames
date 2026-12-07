// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/RuntimeChecks.h"
#include "core/PluginDiagnostics.h"
#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QDebug>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQmlEngine engine;
    QString error;
    if (!RuntimeChecks::graphics(&engine, &error)) {
        qCritical().noquote() << error;
        return 1;
    }
    QStandardPaths::setTestModeEnabled(true);
    app.setApplicationName(QStringLiteral("lmg-diagnostics-regression"));
    PluginDiagnostics diagnostics;
    diagnostics.activate("demo", "1.0", "token=runtime-secret");
    diagnostics.log("error", "Authorization: Bearer token-secret\npassword=\"quoted-secret\"\r\nother", "https://user:pass@example.test/a?api_key=query-secret", 7);
    const auto safe = diagnostics.records().first().toMap();
    const auto encoded = QJsonDocument::fromVariant(safe).toJson(QJsonDocument::Compact);
    const auto check = [](bool ok, const char *message) {
        if (!ok) qCritical("FAIL: %s",message);
        return ok;
    };
    if (!check(!encoded.contains("runtime-secret") && !encoded.contains("token-secret")
            && !encoded.contains("quoted-secret") && !encoded.contains("user:pass")
            && !encoded.contains("query-secret"), "credential fields redacted in records")) return 2;
    if (!check(!diagnostics.lastError().contains(QLatin1Char('\n'))
            && !diagnostics.lastError().contains(QLatin1Char('\r'))
            && diagnostics.lastError().contains(QStringLiteral("[REDACTED]")), "error escapes control characters")) return 3;
    QTemporaryDir dir;
    if (!dir.isValid()) return 4;
    const QString jsonPath=dir.filePath("diagnostics.json"), textPath=dir.filePath("diagnostics.txt");
    if (!diagnostics.exportJson(jsonPath) || !diagnostics.exportText(textPath)) return 5;
    for (const QString &file : {jsonPath,textPath}) {
        QFile input(file);
        if (!input.open(QIODevice::ReadOnly)) return 6;
        const auto bytes=input.readAll();
        if (!check(!bytes.contains("token-secret") && !bytes.contains("quoted-secret")
                && !bytes.contains("query-secret"), "exports contain no fixture secrets")) return 7;
    }
    const QString huge(12000,QChar(0x0800));
    diagnostics.log("qml", huge, huge);
    if (!check(diagnostics.lastError().size()<=4096
        && diagnostics.records().last().toMap().value("file").toString().size()<=512,
        "oversized message and source bounded")) return 8;
    for (int i=0;i<180;++i) diagnostics.log("warning",huge,huge);
    const auto compact=QJsonDocument::fromVariant(diagnostics.records()).toJson(QJsonDocument::Compact);
    if (!check(compact.size()<=2*1024*1024+2 && diagnostics.count()<181,
            "aggregate retained record bytes bounded")) return 9;
    diagnostics.clear();
    diagnostics.log("warning","after clear");
    if (!check(diagnostics.count()==1,"clearing resets retention accounting")) return 10;
    return 0;
}
