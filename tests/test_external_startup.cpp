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

    // A navigation event arriving after root attachment must still be able to
    // cancel construction before the game is published to the lifecycle.
    QEventLoop cancel;
    bool cancelledDuringCreation = false;
    const auto attached = QObject::connect(&container, &QQuickItem::childrenChanged, &cancel, [&] {
        if (container.childItems().isEmpty()) return;
        QTimer::singleShot(0, &cancel, [&] {
            cancelledDuringCreation = runtime.status() == "loading";
            runtime.unload();
            cancel.quit();
        });
    });
    QTimer::singleShot(15000, &cancel, &QEventLoop::quit);
    runtime.loadAsync(&container, valid, "startup", false);
    cancel.exec();
    QObject::disconnect(attached);
    QCoreApplication::processEvents();
    check(cancelledDuringCreation && loads == 2 && failures == 2 && container.childItems().isEmpty(),
          "cancel before publishing a partially built game");

    runtime.loadAsync(&container, invalid, "startup", false);
    QElapsedTimer heartbeat;
    QTimer probe;
    probe.setTimerType(Qt::PreciseTimer);
    qint64 maxGapUs = 0;
    int samples = 0;
    auto sample = [&] {
        maxGapUs = qMax(maxGapUs, heartbeat.nsecsElapsed() / 1000);
        heartbeat.restart();
        ++samples;
    };
    QObject::connect(&probe, &QTimer::timeout, &probe, sample);
    heartbeat.start();
    probe.start(1);
    QElapsedTimer elapsed;
    elapsed.start();
    runtime.loadAsync(&container, valid, "startup", false);
    const auto dispatchUs = elapsed.nsecsElapsed() / 1000;
    waitForResult();
    probe.stop();
    sample();
    check(loads == 3 && failures == 2 && runtime.lastError().isEmpty(), "replacement wins and recovers");
    check(runtime.item() && runtime.item()->property("completedTiles").toInt() == 2500, "async delegates complete");
    qInfo() << "async return_us" << dispatchUs << "ready_us" << elapsed.nsecsElapsed() / 1000
            << "max_gap_us" << maxGapUs << "samples" << samples;
    runtime.unload();
    QCoreApplication::processEvents();
    {
        ExternalGameRuntime closing(nullptr);
        QEventLoop loop;
        QObject::connect(&container, &QQuickItem::childrenChanged, &loop, [&] {
            if (!container.childItems().isEmpty()) loop.quit();
        });
        QTimer::singleShot(15000, &loop, &QEventLoop::quit);
        closing.loadAsync(&container, valid, "startup", false);
        loop.exec();
        check(!container.childItems().isEmpty() && closing.status() == "loading" && !closing.item(),
              "shutdown during construction");
        closing.unload();
        // Destroy the runtime before its deferred cleanup can run.
    }
    check(container.childItems().isEmpty(), "shutdown releases partial root");
    return 0;
}
