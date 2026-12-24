import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import ChessPlusPlus

// BL-52: a game between two robots. White and Black at the top, a swap button between them; a click on one shows
// its choice below (RobotPicker, one each), then the variant (Chess960 only when both play it) and the clock.
// The last game's choices are offered again (AppSettings.robots…), apart from the other dialogs'.
AppDialog {
    id: dialog

    property bool blackShown: false   // whose choice shows
    readonly property RobotPicker _shown: blackShown ? blackPicker : whitePicker
    // For the levels help, as ComputerGameDialog's: the shown side's.
    readonly property var  engine: _shown.engine
    readonly property real level:  _shown.level
    function pickLevel(level) { _shown.level = level }

    signal levelsHelpRequested()
    signal refused(string message)

    // Open with the last game's choices; open() keeps the current ones (back from the levels help).
    // chess960: the variant to offer (the result card's New game: the game's own); else the last one chosen.
    function openNew(chess960) {
        whitePicker.choose(_remembered(AppSettings.robotsWhite, { vsCharacter: true, characterId: "ember", level: 3 }))
        blackPicker.choose(_remembered(AppSettings.robotsBlack, { vsCharacter: true, characterId: "merlin", level: 5 }))
        blackShown = false
        rules.variant.choose(chess960 ?? AppSettings.robotsChess960)
        rules.clock.limitSec = AppSettings.robotsLimitSec
        rules.clock.incSec = AppSettings.robotsIncSec
        rules.fold()
        open()
    }
    function _remembered(text, otherwise) {
        try { return JSON.parse(text) ?? otherwise } catch (e) { return otherwise }   // "": not chosen yet
    }
    function swap() {
        const white = whitePicker.state()
        whitePicker.choose(blackPicker.state())
        blackPicker.choose(white)
    }

    title: "Robot vs robot"
    width: 460
    height: Math.min(implicitHeight, (parent?.height ?? 0) - 2 * Theme.s3)
    onAboutToShow: body.contentItem.contentY = 0

    onAccepted: {
        AppSettings.robotsWhite = JSON.stringify(whitePicker.state())
        AppSettings.robotsBlack = JSON.stringify(blackPicker.state())
        if (rules.hasVariant)
            AppSettings.robotsChess960 = rules.variant.chess960
        AppSettings.robotsLimitSec = rules.clock.limitSec
        AppSettings.robotsIncSec = rules.clock.incSec
        if (!ChessConnector.startRobotsGame(whitePicker.choice, blackPicker.choice, rules.clock.limitSec, rules.clock.incSec,
                                            rules.variant.startPosition))
            refused("One of the two can't play now")
    }

    // White or Black: who plays it. A click shows its choice below.
    component Seat: AbstractButton {
        id: seat
        property RobotPicker robot
        property string side
        property bool   shown

        hoverEnabled: true
        padding: Theme.s2
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Accessible.role: Accessible.RadioButton
        Accessible.name: side + ": " + robot.name + ", " + robot.detail
        Accessible.checked: shown

        background: Rectangle {
            radius: Theme.radiusCard
            color: seat.shown ? Theme.selectedBg : seat.hovered ? Theme.cardBgHover : Theme.cardBg
            border.color: seat.shown ? Theme.accent : Theme.cardStroke
            border.width: seat.shown ? 2 : 1
            FocusRing { visible: seat.visualFocus }
        }
        contentItem: RowLayout {
            spacing: Theme.s2
            Image {
                source: seat.robot.avatarUrl
                sourceSize: Qt.size(80, 80)
                fillMode: Image.PreserveAspectFit
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
            }
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Label {
                    text: seat.side
                    font: Theme.caption
                    color: Theme.textSecondary
                }
                Label {
                    objectName: "seatName"
                    text: seat.robot.name
                    font: Theme.bodyStrong
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    objectName: "seatDetail"
                    text: seat.robot.detail
                    font: Theme.caption
                    color: Theme.textSecondary
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    // Scrolls when the window is too low for all of it.
    ScrollView {
        id: body
        objectName: "robotsDialogBody"
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: body.availableWidth
            spacing: Theme.s2

            RowLayout {
                spacing: Theme.s1
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.s2

                Seat {
                    objectName: "whiteSeat"
                    side: "White"
                    robot: whitePicker
                    shown: !dialog.blackShown
                    onClicked: dialog.blackShown = false
                }
                IconButton {
                    objectName: "swapRobotsButton"
                    icon.source: Theme.icon("swap")
                    tip: "Swap the colours"
                    onClicked: dialog.swap()
                }
                Seat {
                    objectName: "blackSeat"
                    side: "Black"
                    robot: blackPicker
                    shown: dialog.blackShown
                    onClicked: dialog.blackShown = true
                }
            }

            Label {
                text: dialog.blackShown ? "Who plays Black" : "Who plays White"
                color: Theme.textSecondary; font: Theme.caption
            }
            RobotPicker {
                id: whitePicker
                objectName: "whiteRobot"
                visible: !dialog.blackShown
                playedAgainst: false
                onConfirmed: dialog.accept()
                onLevelsHelpRequested: dialog.levelsHelpRequested()
                Layout.fillWidth: true
            }
            RobotPicker {
                id: blackPicker
                objectName: "blackRobot"
                visible: dialog.blackShown
                playedAgainst: false
                onConfirmed: dialog.accept()
                onLevelsHelpRequested: dialog.levelsHelpRequested()
                Layout.fillWidth: true
            }

            GameRules {
                id: rules
                objectName: "robotsRules"
                flick: body.contentItem
                hasVariant: whitePicker.playsChess960 && blackPicker.playsChess960
                rateable: false
                Layout.fillWidth: true
                Layout.topMargin: Theme.s3
            }
        }
    }

    footer: DialogButtonBox {
        defaultButton: primaryButton // highlighted (the box sets it, Qt 6.11+)
        Button {
            id: primaryButton
            objectName: "startRobotsGameButton"
            text: "Start game"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: "Cancel"
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
