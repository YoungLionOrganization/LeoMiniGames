// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/ExternalGameRuntime.h"
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QQuickItem>
#include <QTimer>

static void check(bool ok, const char *message)
{
    if (!ok) qFatal("FAIL: %s", message);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQuickItem container;
    container.setSize(QSizeF(400, 400));
    ExternalGameRuntime runtime(nullptr);
    const QUrl valid("qrc:/mods/startup/Main.qml");
    const QUrl invalid("qrc:/mods/startup/Invalid.qml");
    int loads = 0;
    int failures = 0;
    QObject::connect(&runtime, &ExternalGameRuntime::loaded, &app, [&](QObject *) { ++loads; });
    QObject::connect(&runtime, &ExternalGameRuntime::failed, &app, [&](const QString &) { ++failures; });

    auto measure = [&](const char *label) {
        QElapsedTimer elapsed;
        elapsed.start();
        qint64 dispatchUs = -1;
        QTimer::singleShot(0, &app, [&] { dispatchUs = elapsed.nsecsElapsed() / 1000; });
        check(runtime.load(&container, valid, "startup", false), "large component loads");
        const auto loadUs = elapsed.nsecsElapsed() / 1000;
        check(runtime.item() && runtime.item()->property("completedTiles").toInt() == 2500,
              "all delegates completed");
        QCoreApplication::processEvents();
        check(dispatchUs >= 0, "event loop resumes");
        qInfo() << label << "load_us" << loadUs << "queued_callback_us" << dispatchUs;
        QPointer<QObject> retired = runtime.item();
        runtime.unload();
        QCoreApplication::processEvents();
        check(!retired && !runtime.item(), "fixture released between runs");
    };
    measure("first");
    measure("repeat");
    check(loads == 2 && failures == 0, "one load per run");
    auto waitForResult = [&] {
        QEventLoop loop;
        QObject::connect(&runtime, &ExternalGameRuntime::loaded, &loop, &QEventLoop::quit);
        QObject::connect(&runtime, &ExternalGameRuntime::failed, &loop, &QEventLoop::quit);
        QTimer::singleShot(15000, &loop, &QEventLoop::quit);
        if (runtime.status() == "loading") loop.exec();
        check(runtime.status() != "loading", "startup reached a terminal state");
    };
    QTimer::singleShot(0, &runtime, &ExternalGameRuntime::unload);
    runtime.loadAsync(&container, valid, "startup", false);
    check(runtime.status() == "loading" && !runtime.item(), "launch returns before creation");
    QCoreApplication::processEvents();
    check(runtime.status() == "null" && loads == 2 && failures == 0, "cancelled request stays silent");

    runtime.loadAsync(&container, valid, "startup", false, 0);
    waitForResult();
    check(failures == 1 && !runtime.item() && runtime.status() == "error", "expired budget");
    runtime.loadAsync(&container, invalid, "startup", false);
    waitForResult();
    check(failures == 2 && !runtime.item() && !runtime.lastError().isEmpty(), "required property failure");

    runtime.loadAsync(&container, invalid, "startup", false);
    QElapsedTimer elapsed;
    elapsed.start();
    runtime.loadAsync(&container, valid, "startup", false);
    const auto dispatchUs = elapsed.nsecsElapsed() / 1000;
    waitForResult();
    check(loads == 3 && failures == 2 && runtime.lastError().isEmpty(), "replacement wins and recovers");
    check(runtime.item() && runtime.item()->property("completedTiles").toInt() == 2500, "async delegates complete");
    qInfo() << "async return_us" << dispatchUs << "ready_us" << elapsed.nsecsElapsed() / 1000;
    runtime.unload();
    QCoreApplication::processEvents();
    return 0;
}
