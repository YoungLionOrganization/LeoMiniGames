// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
import QtQuick

Item {
    property int completedTiles: 0
    Repeater {
        model: 2500
        Rectangle {
            required property int index
            x: (index % 50) * 8
            y: Math.floor(index / 50) * 8
            width: 7
            height: 7
            color: index % 2 ? "blue" : "green"
            Component.onCompleted: parent.completedTiles++
        }
    }
}
