// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameInput.h"
#include "GameInputSession.h"
#include <Qt>
#include <QtGlobal>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <cmath>
#include <utility>

GameInput::GameInput(QObject *parent) : QObject(parent) { if (qApp) qApp->installEventFilter(this); }
void GameInput::setFocusRoot(QObject *root)
{
    QPointer<GameInput> guard(this);
    QPointer<QObject> nextRoot(root);
    const quint64 generation = m_resetGeneration + 1;
    reset();
    if (guard && m_resetGeneration == generation) m_focusRoot = nextRoot;
}
bool GameInput::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::FocusOut) { reset(); return false; }
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease) return false;
    auto *window = qobject_cast<QQuickWindow *>(watched);
    if (!window || !m_focusRoot) return false;
    QQuickItem *focus = window->activeFocusItem();
    for (QQuickItem *item = focus; item; item = item->parentItem()) {
        if (item->inherits("QQuickTextInput") || item->inherits("QQuickTextEdit")) return false;
        if (item == m_focusRoot) {
            auto *key = static_cast<QKeyEvent *>(event);
            handleKey(key->key(), key->nativeScanCode(), key->text(), event->type() == QEvent::KeyPress, key->isAutoRepeat());
            break;
        }
    }
    return false;
}
void GameInput::press(const QString &action) { press(action, 1.0); }
bool GameInput::ownsNotification(const QString &action, quint64 serial) const
{
    const auto pending = m_pendingNotifications.constFind(action);
    return pending != m_pendingNotifications.cend() && pending.value() == serial;
}
void GameInput::press(const QString &action, qreal value)
{
    if (action.isEmpty()) return;
    if (!std::isfinite(value) || qFuzzyIsNull(value)) { release(action); return; }
    m_legacyValues.insert(action, qBound<qreal>(-1.0, value, 1.0));
    updateAction(action);
}
void GameInput::release(const QString &action)
{
    if (m_legacyValues.remove(action)) updateAction(action);
}
void GameInput::setValue(const QString &action, qreal value) { press(action, value); }
void GameInput::setSourceValue(QObject *source, const QString &action, qreal value)
{
    if (!source || action.isEmpty()) return;
    if (!std::isfinite(value) || qFuzzyIsNull(value)) {
        auto it = m_sourceValues.find(source);
        if (it == m_sourceValues.end() || !it->remove(action)) return;
        if (it->isEmpty()) {
            m_sourceValues.erase(it);
            QObject::disconnect(m_sourceConnections.take(source));
        }
    } else {
        if (!m_sourceValues.contains(source)) {
            m_sourceConnections.insert(source, connect(source, &QObject::destroyed, this,
                [this, source] { releaseSource(source); }));
        }
        m_sourceValues[source].insert(action, qBound<qreal>(-1.0, value, 1.0));
    }
    updateAction(action);
}
void GameInput::releaseSource(QObject *source)
{
    const auto actions = m_sourceValues.take(source);
    QObject::disconnect(m_sourceConnections.take(source));
    const quint64 generation = m_resetGeneration;
    QPointer<GameInput> guard(this);
    for (auto it = actions.cbegin(); it != actions.cend(); ++it) {
        if (!guard || generation != m_resetGeneration) return;
        updateAction(it.key());
    }
}
void GameInput::updateAction(const QString &action)
{
    qreal value = m_legacyValues.value(action, 0.0);
    // Strongest absolute contribution wins; positive wins equal-magnitude
    // ties. Physical keys are digital +1 and remain held independently.
    if (m_physicalKeys.values().contains(action)) value = 1.0;
    for (auto it = m_sourceValues.cbegin(); it != m_sourceValues.cend(); ++it) {
        const qreal candidate = it->value(action, 0.0);
        if (qAbs(candidate) > qAbs(value) ||
            (qAbs(candidate) == qAbs(value) && candidate > value)) value = candidate;
    }
    const bool wasPressed = m_values.contains(action);
    const bool nowPressed = !qFuzzyIsNull(value);
    if (wasPressed == nowPressed &&
        qFuzzyCompare(m_values.value(action, 0.0) + 1.0, value + 1.0)) return;
    if (nowPressed) m_values.insert(action, value);
    else m_values.remove(action);
    // A nested mutation of this action retires its companion notification.
    const quint64 serial = ++m_notificationSerial;
    m_pendingNotifications.insert(action, serial);
    QPointer<GameInput> guard(this);
    if (nowPressed) emit actionPressed(action, value);
    else if (wasPressed) emit actionReleased(action);
    if (!guard || !ownsNotification(action, serial)) return;
    emit actionValueChanged(action, value);
    if (guard && ownsNotification(action, serial)) m_pendingNotifications.remove(action);
}
bool GameInput::isPressed(const QString &action) const { return m_values.contains(action) && !qFuzzyIsNull(m_values.value(action)); }
qreal GameInput::value(const QString &action) const { return m_values.value(action, 0.0); }
QStringList GameInput::capabilities() const { return {QStringLiteral("logical_keys"), QStringLiteral("physical_wasd"), QStringLiteral("actions")}; }

QString GameInput::actionForKey(int key, quint32 nativeScanCode, const QString &text) const
{
    switch (key) {
    case Qt::Key_Left: return QStringLiteral("move_left");
    case Qt::Key_Right: return QStringLiteral("move_right");
    case Qt::Key_Up: return QStringLiteral("up");
    case Qt::Key_Down: return QStringLiteral("down");
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter: return QStringLiteral("fire");
    case Qt::Key_Escape: return QStringLiteral("pause");
    default: break;
    }

    // Native scan codes are centralized here so games never need platform tables.
#if defined(Q_OS_MACOS)
    if (nativeScanCode == 0 && key != 0 && key != Qt::Key_unknown) return QStringLiteral("move_left");   // A
    if (nativeScanCode == 2) return QStringLiteral("move_right");  // D
    if (nativeScanCode == 13) return QStringLiteral("up");         // W
    if (nativeScanCode == 1) return QStringLiteral("down");        // S
#elif defined(Q_OS_WIN) || defined(Q_OS_ANDROID)
    if (nativeScanCode == 30) return QStringLiteral("move_left");  // physical A
    if (nativeScanCode == 32) return QStringLiteral("move_right"); // physical D
    if (nativeScanCode == 17) return QStringLiteral("up");         // physical W
    if (nativeScanCode == 31) return QStringLiteral("down");       // physical S
#elif defined(Q_OS_LINUX)
    const QString backend = QGuiApplication::platformName();
    const bool xkbCodes = backend == QStringLiteral("xcb") || backend.startsWith(QStringLiteral("wayland"));
    const quint32 scan = xkbCodes && nativeScanCode >= 8 ? nativeScanCode - 8 : nativeScanCode;
    if (scan == 30) return QStringLiteral("move_left");
    if (scan == 32) return QStringLiteral("move_right");
    if (scan == 17) return QStringLiteral("up");
    if (scan == 31) return QStringLiteral("down");
#endif

    // Logical fallback keeps standard layouts and synthetic key events working.
    const QString t = text.left(1).toLower();
    if (key == Qt::Key_A || t == QStringLiteral("a")) return QStringLiteral("move_left");
    if (key == Qt::Key_D || t == QStringLiteral("d")) return QStringLiteral("move_right");
    if (key == Qt::Key_W || t == QStringLiteral("w")) return QStringLiteral("up");
    if (key == Qt::Key_S || t == QStringLiteral("s")) return QStringLiteral("down");
    return QString();
}

bool GameInput::handleKey(int key, quint32 nativeScanCode, const QString &text, bool pressed, bool autoRepeat)
{
    const quint64 generation = m_resetGeneration;
    QPointer<GameInput> guard(this);
    const QString action = actionForKey(key, nativeScanCode, text);
    // A native scan identifies the physical key even if its logical Qt key
    // changes while held (for example after switching keyboard layouts).
    const quint64 token = nativeScanCode ? (quint64(nativeScanCode) << 32) : quint32(key);
    if (autoRepeat) return !action.isEmpty() || m_physicalKeys.contains(token);
    if (!pressed) {
        const QString previous = m_physicalKeys.take(token);
        if (!previous.isEmpty()) updateAction(previous);
        return !previous.isEmpty() || !action.isEmpty();
    }
    if (action.isEmpty()) return false;
    const QString previous = m_physicalKeys.value(token);
    m_physicalKeys.insert(token, action);
    if (!previous.isEmpty() && previous != action) updateAction(previous);
    if (!guard || m_resetGeneration != generation || m_physicalKeys.value(token) != action) return true;
    updateAction(action);
    return true;
}
void GameInput::reset()
{
    ++m_resetGeneration;
    m_physicalKeys.clear();
    m_legacyValues.clear();
    m_sourceValues.clear();
    for (const auto &connection : std::as_const(m_sourceConnections)) QObject::disconnect(connection);
    m_sourceConnections.clear();
    const auto keys = m_values.keys();
    m_values.clear();
    m_pendingNotifications.clear();
    // Reserve the whole old release batch before calling observers. New presses
    // replace these tokens and cannot be released by the retired batch.
    QHash<QString, quint64> retired;
    for (const QString &key : keys) {
        const quint64 serial = ++m_notificationSerial;
        retired.insert(key, serial);
        m_pendingNotifications.insert(key, serial);
    }
    QPointer<GameInput> guard(this);
    for (const QString &key : keys) {
        if (!guard) return;
        const quint64 serial = retired.value(key);
        if (!ownsNotification(key, serial)) continue;
        emit actionReleased(key);
        if (!guard) return;
        if (!ownsNotification(key, serial)) continue;
        emit actionValueChanged(key, 0.0);
        if (guard && ownsNotification(key, serial)) m_pendingNotifications.remove(key);
    }
}

GameInputSession *GameInput::createSession(QObject *owner)
{
    return new GameInputSession(this, owner);
}
