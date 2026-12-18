// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
import QtQuick

ThemeSurface {
    id: root
    signal clicked()
    signal pressAndHold()
    property string role: "button"
    property bool hoverEnabled: true
    property bool hapticEnabled: false
    property string hapticStrength: "light"
    property int keyboardKey: 0
    readonly property bool pressed: tap.pressed || keyboardKey !== 0
    activeFocusOnTab: enabled && visible

    function activate() {
        if (!enabled || !visible)
            return
        if (hapticEnabled)
            Haptics.trigger(hapticStrength)
        clicked()
    }

    function activationKey(key) {
        return key === Qt.Key_Space || key === Qt.Key_Return || key === Qt.Key_Enter
    }

    Keys.onPressed: event => {
        if (!root.enabled || !root.visible || !root.activeFocus || !root.activationKey(event.key))
            return
        event.accepted = true
        if (!event.isAutoRepeat && root.keyboardKey === 0)
            root.keyboardKey = event.key
    }
    Keys.onReleased: event => {
        if (!root.activationKey(event.key) || !root.activeFocus)
            return
        event.accepted = true
        if (!event.isAutoRepeat && root.keyboardKey === event.key) {
            root.keyboardKey = 0
            root.activate()
        }
    }
    onActiveFocusChanged: if (!activeFocus) keyboardKey = 0
    onEnabledChanged: if (!enabled) keyboardKey = 0
    onVisibleChanged: if (!visible) keyboardKey = 0

    SystemPalette { id: focusPalette }
    Rectangle {
        anchors.fill: parent
        anchors.margins: Constants.n("alias." + root.role + ".focusRingOffset")
        radius: Math.max(0, root.radius - anchors.margins)
        color: "transparent"
        border.color: focusPalette.highlight
        border.width: Math.max(1, Constants.n("alias." + root.role + ".focusRingWidth"))
        visible: root.activeFocus && root.enabled
        z: 100
    }
    readonly property bool hovered: hover.hovered

    opacity: enabled ? Constants.n("alias." + role + ".opacity") : Constants.n("alias." + role + ".disabledOpacity")
    scale: root.pressed ? Constants.n("alias." + role + ".pressedScale")
                       : hover.hovered ? Constants.n("alias." + role + ".hoverScale")
                                       : Constants.scaleNormal
    radius: Constants.n("alias." + role + ".radius")
    borderWidth: Constants.n("alias." + role + ".borderWidth")

    HoverHandler { id: hover; enabled: root.enabled && root.hoverEnabled }
    TapHandler {
        id: tap
        enabled: root.enabled
        onTapped: root.activate()
        onLongPressed: root.pressAndHold()
    }
    Behavior on scale {
        NumberAnimation {
            duration: Settings.animationsEnabled ? Constants.n("alias." + root.role + ".animationFast") : Constants.durationInstant
            easing.type: Constants.easing("alias.motion.press.easing")
        }
    }
    Behavior on opacity {
        NumberAnimation { duration: Settings.animationsEnabled ? Constants.motionFastDuration : Constants.durationInstant }
    }
}
