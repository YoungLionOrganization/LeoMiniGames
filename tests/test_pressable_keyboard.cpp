// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QFile>
#include <QKeyEvent>
#include <QDebug>
#include <memory>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    const auto write = [&](const char *name,const QByteArray &data) {
        QFile f(dir.filePath(QString::fromLatin1(name)));
        return f.open(QIODevice::WriteOnly) && f.write(data)==data.size();
    };
    // Load the production control unchanged, with a minimal theme fixture so
    // tests do not depend on user settings or theme package contents.
    if (!QFile::copy(QStringLiteral(LMG_PRESSABLE_SOURCE),dir.filePath("PressableSurface.qml"))) return 2;
    if (!write("ThemeSurface.qml",R"qml(import QtQuick
Item { property real radius: 4; property real borderWidth: 1 }
)qml")) return 3;
    if (!write("Harness.qml",R"qml(import QtQuick
PressableSurface { width: 100; height: 60; property int activations: 0; onClicked: ++activations }
)qml")) return 4;
    QQmlEngine engine;
    QQmlComponent context(&engine);
    context.setData(R"qml(import QtQuick
QtObject {
    property real scaleNormal: 1
    property real motionFastDuration: 0
    property real durationInstant: 0
    property bool animationsEnabled: false
    function n(token) { return 1 }
    function easing(token) { return Easing.Linear }
    function trigger(strength) {}
}
)qml",QUrl::fromLocalFile(dir.filePath("Context.qml")));
    std::unique_ptr<QObject> fixture(context.create());
    if (!fixture) { qWarning()<<context.errors(); return 5; }
    for (const QString &name : {QStringLiteral("Constants"),QStringLiteral("Settings"),QStringLiteral("Haptics")})
        engine.rootContext()->setContextProperty(name,fixture.get());
    QQmlComponent component(&engine,QUrl::fromLocalFile(dir.filePath("Harness.qml")));
    std::unique_ptr<QObject> instance(component.create());
    auto *item=qobject_cast<QQuickItem *>(instance.get());
    if (!item) { qWarning()<<component.errors(); return 6; }
    QQuickWindow window;
    window.resize(200,100);
    item->setParentItem(window.contentItem());
    window.show();
    window.requestActivate();
    item->forceActiveFocus();
    app.processEvents();
    const auto key=[&](QEvent::Type type,int code,bool repeat=false) {
        QKeyEvent event(type,code,Qt::NoModifier,QString{},repeat);
        QCoreApplication::sendEvent(&window,&event);
    };
    const auto count=[&]{return item->property("activations").toInt();};
    const auto check=[](bool condition,const char *message) {
        if (!condition) qCritical("FAIL: %s",message);
        return condition;
    };
    if (!check(item->activeFocusOnTab() && item->hasActiveFocus(),"keyboard focus available")) return 7;
    for (int code : {Qt::Key_Space,Qt::Key_Return,Qt::Key_Enter}) {
        const int before=count();
        key(QEvent::KeyPress,code);
        key(QEvent::KeyPress,code,true);
        key(QEvent::KeyRelease,code,true);
        if (!check(count()==before && item->property("pressed").toBool(),"held and repeating keys do not activate")) return 8;
        key(QEvent::KeyRelease,code);
        if (!check(count()==before+1 && !item->property("pressed").toBool(),"key release activates exactly once")) return 9;
        key(QEvent::KeyRelease,code);
        if (!check(count()==before+1,"unmatched key release ignored")) return 10;
    }
    key(QEvent::KeyPress,Qt::Key_Space);
    item->setEnabled(false);
    key(QEvent::KeyRelease,Qt::Key_Space);
    if (!check(count()==3 && !item->property("pressed").toBool() && !item->activeFocusOnTab(),"disabled control cancels keyboard press")) return 11;
    item->setEnabled(true);
    item->forceActiveFocus();
    key(QEvent::KeyPress,Qt::Key_Space);
    item->setVisible(false);
    item->setVisible(true);
    item->forceActiveFocus();
    key(QEvent::KeyRelease,Qt::Key_Space);
    if (!check(count()==3 && !item->property("pressed").toBool(),"hidden control cancels keyboard press")) return 12;
    item->setParentItem(nullptr);
    return 0;
}
