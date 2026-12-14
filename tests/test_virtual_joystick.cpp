// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameInput.h"
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QFile>
#include <QDebug>
#include <memory>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    if (!QFile::copy(QStringLiteral(LMG_JOYSTICK_SOURCE),dir.filePath("VirtualJoystick.qml"))) return 2;
    const auto write=[&](const char *name,const QByteArray &data) {
        QFile f(dir.filePath(QString::fromLatin1(name)));
        return f.open(QIODevice::WriteOnly) && f.write(data)==data.size();
    };
    if (!write("ThemeSurface.qml",R"qml(import QtQuick
Rectangle {
    property string surfaceToken: ""
    property color borderColor: "black"
    property real borderWidth: 1
}
)qml")) return 3;
    if (!write("Harness.qml",R"qml(import QtQuick
VirtualJoystick {
    width: 100
    height: 100
    function drive() { updateAxes(90, 75) }
}
)qml")) return 4;
    GameInput input;
    QQmlEngine engine;
    QQmlComponent constants(&engine);
    constants.setData(R"qml(import QtQuick
QtObject {
    property real ratio0: 0
    property real ratio50: 0.5
    property real ratio100: 1
    property real spaceNone: 0
    function n(token) { return token.indexOf("deadZone") >= 0 ? 0.05 : 0.4 }
    function c(token) { return "#cccccc" }
}
)qml",QUrl::fromLocalFile(dir.filePath("ConstantsFixture.qml")));
    std::unique_ptr<QObject> fixture(constants.create());
    if (!fixture) { qWarning()<<constants.errors(); return 5; }
    engine.rootContext()->setContextProperty("Constants",fixture.get());
    engine.rootContext()->setContextProperty("GameInput",&input);
    QQmlComponent component(&engine,QUrl::fromLocalFile(dir.filePath("Harness.qml")));
    QQuickWindow window;
    std::unique_ptr<QObject> joystick(component.create());
    auto *item = qobject_cast<QQuickItem *>(joystick.get());
    if (!item) { qWarning()<<component.errors(); return 6; }
    // Effective visibility needs a visual parent after hiding and showing the item.
    item->setParentItem(window.contentItem());
    window.resize(100, 100);
    window.show();
    app.processEvents();
    const auto check=[](bool ok,const char *message) {
        if (!ok) qCritical("FAIL: %s",message);
        return ok;
    };
    QObject other;
    input.setSourceValue(&other,"move_x",0.25);
    const auto drive=[&]{return QMetaObject::invokeMethod(joystick.get(),"drive");};
    if (!drive() || !check(input.value("move_x")>0.25 && input.value("move_y")>0,"joystick injects owned axes")) return 7;
    joystick->setProperty("inputEnabled",false);
    if (!check(input.value("move_x")==0.25 && input.value("move_y")==0,"disable removes only joystick axes")) return 8;
    if (!check(joystick->property("axisX").toReal()==0 && joystick->property("axisY").toReal()==0,"disable centers knob")) return 9;
    if (!drive() || !check(input.value("move_x")==0.25 && input.value("move_y")==0,"visual-only joystick does not inject input")) return 10;
    joystick->setProperty("inputEnabled",true);
    if (!drive()) return 11;
    joystick->setProperty("visible",false);
    if (!check(input.value("move_x")==0.25 && input.value("move_y")==0,"hiding clears joystick input")) return 12;
    if (!check(joystick->setProperty("visible",true) && joystick->property("visible").toBool(), "joystick becomes visible again")) return 18;
    if (!drive() || !check(input.value("move_x")>0.25 && input.value("move_y")>0,"visible joystick contributes again")) return 13;
    if (!check(joystick->setProperty("horizontalAction",QStringLiteral("alternate_x")) &&
               joystick->property("horizontalAction").toString()==QStringLiteral("alternate_x"),
               "QML action property receives new string")) return 17;
    if (!check(input.value("move_x")==0.25 && input.value("move_y")==0,"renaming action clears old contributions")) return 14;
    if (!drive() || !check(input.value("alternate_x")>0,"new action receives input")) return 15;
    joystick.reset();
    if (!check(input.value("alternate_x")==0 && input.value("move_y")==0 && input.value("move_x")==0.25,"destroying joystick clears only its contribution")) return 16;
    return 0;
}
