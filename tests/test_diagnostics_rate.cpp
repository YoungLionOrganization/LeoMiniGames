// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/PluginDiagnostics.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QTimer>
#include <QFile>
#include <QUuid>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    const QString marker = QUuid::createUuid().toString();
    app.setApplicationName("lmg-diagnostics-rate-" + marker);
    {
        PluginDiagnostics diagnostics;
        diagnostics.activate(marker, "1", "fixture");
        int events = 0;
        QObject::connect(&diagnostics, &PluginDiagnostics::diagnostic, [&]{ ++events; });
        QElapsedTimer elapsed;
        bool tick = false;
        QTimer::singleShot(0, &app, [&]{ tick = true; });
        elapsed.start();
        for (int i = 0; i < 10000; ++i)
            diagnostics.log("qml", "repeated warning", "fixture.qml", 7);
        qInfo() << events << "events for 10000 repeats in" << elapsed.elapsed() << "ms";
        if (events != 1 || diagnostics.count() != 1) qFatal("repeated warnings not coalesced");
        for (int i = 0; i < 1000; ++i)
            diagnostics.log("warning", QString::number(i));
        if (events != 64) qFatal("burst limit");
        if (diagnostics.property("suppressedCount").toLongLong() != 10936)
            qFatal("inaccurate suppression count");
        QTimer::singleShot(250, &app, &QCoreApplication::quit);
        app.exec();
        if (!tick) qFatal("event loop did not advance");
        diagnostics.log("qml", "shutdown marker");
        if (events != 65) qFatal("next window did not recover");
    }
    QFile log(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/logs/plugins.log");
    if (!log.open(QIODevice::ReadOnly)) qFatal("log missing");
    const auto data = log.readAll();
    if (!data.contains(marker.toUtf8()) || !data.contains("suppressed=10936")
        || !data.contains("shutdown marker")) qFatal("shutdown did not drain queued messages");
    log.close();
    {
        PluginDiagnostics diagnostics;
        const QString large(12000, QChar(0x0800));
        for (int i = 0; i < 64; ++i)
            diagnostics.log("WARNING", large, "fixture", i / 2);
        if (diagnostics.count() < 2 || diagnostics.count() >= 32
            || diagnostics.count() + diagnostics.suppressedCount() != 64)
            qFatal("UTF-8 byte limit or suppression count");
        if (diagnostics.records().at(1).toMap().value("line").toInt() != 1)
            qFatal("truncated duplicates not coalesced");
    }
    log.remove();
    qInfo("PASS: bounded warning flood, event dispatch and shutdown");
}
