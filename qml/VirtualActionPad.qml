// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
import QtQuick

Item {
    id: root
    property bool showDirections: true
    property bool showAction: true
    property string actionName: "fire"
    implicitWidth: Constants.gameJoystickSize * Constants.u2 + Constants.gameBoardGap
    implicitHeight: Constants.gameJoystickSize

    component OwnedButton: ThemeIconButton {
        id: button
        property string inputAction: ""
        readonly property bool contributing: pressed && visible && enabled
        onContributingChanged: {
            if (contributing)
                GameInput.setSourceValue(button, inputAction, 1)
            else
                GameInput.releaseSource(button)
        }
        onInputActionChanged: {
            GameInput.releaseSource(button)
            if (contributing)
                GameInput.setSourceValue(button, inputAction, 1)
        }
    }

    Item {
        id: directions
        visible: root.showDirections
        width: Constants.gameJoystickSize
        height: width
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        OwnedButton { iconName: "up"; anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; inputAction: "up" }
        OwnedButton { iconName: "down"; anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; inputAction: "down" }
        OwnedButton { iconName: "back"; anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; inputAction: "move_left" }
        OwnedButton { iconName: "play"; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; inputAction: "move_right" }
    }
    OwnedButton {
        visible: root.showAction
        iconName: "play"
        width: Constants.gameActionSize
        height: width
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        inputAction: root.actionName
    }
}
