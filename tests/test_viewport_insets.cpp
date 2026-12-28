// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameViewportSession.h"
#include <QCoreApplication>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    GameViewport host;
    GameViewportSession session(&host, nullptr);
    const auto rotate = [&](qreal width, qreal height, qreal left, qreal right) {
        if (!QMetaObject::invokeMethod(&host, "update", Q_ARG(qreal, width), Q_ARG(qreal, height),
                Q_ARG(qreal, 0.0), Q_ARG(qreal, 16.0), Q_ARG(qreal, 2.0),
                Q_ARG(qreal, left), Q_ARG(qreal, right)))
            qFatal("host cannot forward horizontal insets");
        if (session.property("safeLeft").toReal() != left || session.property("safeRight").toReal() != right
            || session.safeWidth() != width - left - right || session.safeHeight() != height - 16
            || session.density() != 2.0)
            qFatal("session does not reflect the usable rectangle");
    };
    rotate(915, 412, 44, 0);
    rotate(915, 412, 0, 44);
    rotate(844, 390, 47, 47);
    rotate(380, 360, 32, 24);
    if (!session.portrait()) qFatal("orientation must use usable dimensions");
    host.update(360, 640, 24, 16, 2);
    if (session.safeWidth() != 360 || session.safeHeight() != 600 || !session.portrait())
        qFatal("legacy update retained stale landscape insets");
    host.update(320, 640, 0, 0, 1, -20, 800);
    if (host.safeLeft() != 0 || host.safeRight() != 320 || host.safeWidth() != 1)
        qFatal("out-of-range insets not bounded");
    const auto detached = host.windowInsets(nullptr);
    if (detached.value("left") != 0.0 || detached.value("right") != 0.0)
        qFatal("detached viewport did not reset side insets");
    rotate(640, 360, 32, 12);
    session.retire();
    if (session.property("safeLeft").toReal() || session.property("safeRight").toReal())
        qFatal("retired session retained host margins");
    qInfo("PASS: rotation, asymmetric cutouts, narrow layout, legacy reset and retirement");
}
