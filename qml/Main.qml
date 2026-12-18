// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

ApplicationWindow {
    id: window
    visible: true
    width: Constants.windowDefaultWidth
    height: Constants.windowDefaultHeight
    minimumWidth: Constants.windowMinimumWidth
    minimumHeight: Constants.windowMinimumHeight
    title: "LeoMiniGames"
    color: Constants.background

    function closeCurrentGame() {
        if (App.currentGameId.length === 0)
            return
        App.closeGame()
    }

    function navigateBack() {
        if (stack.depth > 1) {
            if (App.currentGameId.length > 0)
                closeCurrentGame()
            else
                stack.pop()
            return
        }
        Qt.quit()
    }

    onClosing: function(event) {
        event.accepted = App.requestCloseGame()
    }

    Dialog {
        id: saveFailure
        anchors.centerIn: parent
        width: Math.min(window.width - Constants.u24, Constants.u440)
        modal: true
        title: qsTr("Game progress could not be saved")
        closePolicy: Popup.NoAutoClose
        property string reason: ""
        contentItem: Column {
            spacing: Constants.dialogGap
            Label {
                width: parent.width
                wrapMode: Text.Wrap
                text: saveFailure.reason
            }
            Label {
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("The game is still open. Free disk space or check storage permissions, then retry. Discarding may lose recent progress.")
            }
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Keep playing")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: saveFailure.close()
            }
            Button {
                text: qsTr("Retry")
                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
                onClicked: { saveFailure.close(); App.requestCloseGame() }
            }
            Button {
                text: qsTr("Discard and close")
                DialogButtonBox.buttonRole: DialogButtonBox.DestructiveRole
                onClicked: { saveFailure.close(); App.discardAndCloseGame() }
            }
        }
    }

    palette.window: Constants.background
    palette.windowText: Constants.text
    palette.button: Constants.buttonBackgroundNormal
    palette.buttonText: Constants.buttonTextNormal
    palette.base: Constants.surfaceInteractive
    palette.text: Constants.text
    palette.highlight: Constants.primary
    palette.highlightedText: Constants.background

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: libraryComponent

        pushEnter: Transition {
            ParallelAnimation {
                NumberAnimation {
                    property: "opacity"
                    from: Constants.ratio0
                    to: Constants.opacityFull
                    duration: Settings.animationsEnabled ? Constants.motionPageDuration : Constants.durationInstant
                }
                NumberAnimation {
                    property: "x"
                    from: stack.width * Constants.n("alias.motion.page.offsetRatio")
                    to: Constants.spaceNone
                    duration: Settings.animationsEnabled ? Constants.motionPageDuration : Constants.durationInstant
                    easing.type: Constants.easing("alias.motion.page.easing")
                }
            }
        }
        pushExit: Transition {
            NumberAnimation {
                property: "opacity"
                from: Constants.opacityFull
                to: Constants.n("alias.motion.page.dimOpacity")
                duration: Settings.animationsEnabled ? Constants.motionFastDuration : Constants.durationInstant
            }
        }
        popEnter: Transition {
            NumberAnimation {
                property: "opacity"
                from: Constants.n("alias.motion.page.dimOpacity")
                to: Constants.opacityFull
                duration: Settings.animationsEnabled ? Constants.motionFastDuration : Constants.durationInstant
            }
        }
        popExit: Transition {
            ParallelAnimation {
                NumberAnimation {
                    property: "opacity"
                    from: Constants.opacityFull
                    to: Constants.ratio0
                    duration: Settings.animationsEnabled ? Constants.motionPageDuration : Constants.durationInstant
                }
                NumberAnimation {
                    property: "x"
                    from: Constants.spaceNone
                    to: stack.width * Constants.n("alias.motion.page.offsetRatio")
                    duration: Settings.animationsEnabled ? Constants.motionPageDuration : Constants.durationInstant
                    easing.type: Constants.easing("alias.motion.exit.easing")
                }
            }
        }
    }

    Component {
        id: libraryComponent
        LibraryPage {
            onGameRequested: function(id) { App.openGame(id) }
            onSettingsRequested: stack.push(settingsComponent)
            onModsRequested: stack.push(modsComponent)
            onThemesRequested: stack.push(themesComponent)
        }
    }

    Component { id: settingsComponent; SettingsPage { onBackRequested: window.navigateBack(); onThemesRequested: stack.push(themesComponent); onDeveloperLabRequested: stack.push(developerLabComponent) } }
    Component {
        id: developerLabComponent
        DeveloperLabPage {
            developer: Developer
            gameLogger: GameLogger
            onBackRequested: window.navigateBack()
        }
    }
    Component { id: themesComponent; ThemesPage { onBackRequested: window.navigateBack() } }
    Component {
        id: modsComponent
        ModsPage {
            onBackRequested: window.navigateBack()
            onLaunchRequested: function(id) { App.openGame(id) }
        }
    }
    Component { id: gameHostComponent; GameHost { onBackRequested: window.navigateBack() } }
    // Kept in the module for source compatibility; RCC v1 games open through GameHost.
    Component { id: legacyModHostComponent; ModHost { onBackRequested: window.navigateBack() } }

    Connections {
        target: App
        function onCloseBlocked(message) { saveFailure.reason = message; saveFailure.open() }
        function onGameOpened() { stack.push(gameHostComponent) }
        function onGameRetiring() { if (stack.depth > 1) stack.pop(StackView.Immediate) }
    }
    Connections { target: Back; function onBackPressed() { window.navigateBack() } }
}
