import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus
import "games.js" as Games

// New game against the robot: the opponent (RobotPicker: a level or a character), the player's side, then the variant (LI-01A) and the clock folded into one line (GameRules).
// Play from here (BL-19): openFrom() starts it from a position of a kept game instead
// (ChessConnector.PlayFromHere), whose start it keeps (no Variant row), its engine offered.
// The game keeps its engine: Rematch takes the same one, and there is no change during the game.
AppDialog {
    id: dialog

    property var from: ({})                   // Play from here: ChessConnector.PlayFromHere; {} = a new game
    readonly property bool _fromHere: from.gameId !== undefined
    // The opponent (RobotPicker): a level on an engine, or a character.
    property alias level: robot.level         // the levels help can pick one (pickLevel)
    readonly property var  engine: robot.engine
    readonly property bool vsCharacter: robot.vsCharacter
    readonly property var  character: robot.character
    function pickLevel(level) { robot.level = level }

    signal levelsHelpRequested()

    // Open with the last game's choices; open() keeps the current ones (back from the levels help).
    // chess960: the variant to offer (the result card's New game: the game's own); else the last one chosen.
    function openNew(chess960) {
        from = ({})
        robot.choose({ vsCharacter: AppSettings.vsCharacter, characterId: AppSettings.computerCharacter,
                       level: ChessConnector.LastLevel, engineId: AppSettings.computerEngine })
        // The side chosen here last time, not the last game's: a rematch may have swapped that (#193).
        side.checkedIndex = AppSettings.computerSide >= 0 ? AppSettings.computerSide : ChessConnector.PlayerPlaysWhite ? 0 : 1
        rules.variant.choose(chess960 ?? AppSettings.chess960)
        rules.clock.restore()
        rules.fold()
        open()
    }
    // From the position `position` (PlayFromHere): the player takes the side to move.
    function openFrom(position) {
        from = position
        side.checkedIndex = position.whiteToMove ? 0 : 1
        // The game's engine, when it is still here. BL-54: its character, a level for a game against one, else (two
        // players) the last choice.
        robot.choose({ vsCharacter: !!position.characterId || (!position.engineId && AppSettings.vsCharacter),
                       characterId: position.characterId || AppSettings.computerCharacter,
                       level: ChessConnector.LastLevel, engineId: position.engineId || AppSettings.computerEngine })
        rules.clock.restore()
        rules.fold()
        open()
    }

    title: _fromHere ? "Play from here vs computer" : "Play vs computer"
    width: 420
    height: Math.min(implicitHeight, (parent?.height ?? 0) - 2 * Theme.s3)
    onAboutToShow: body.contentItem.contentY = 0

    onAccepted: {
        rules.clock.remember()
        if (!_fromHere) {
            if (rules.hasVariant)                          // else the last choice stays: this opponent has no Chess960
                rules.variant.remember()
            AppSettings.computerSide = side.checkedIndex   // not from Play from here: the side to move chose it
            AppSettings.vsCharacter = vsCharacter          // ditto: the game's opponent was offered there
            if (vsCharacter)
                AppSettings.computerCharacter = character.characterId
            else
                AppSettings.computerEngine = engine.engineId
        }
        if (vsCharacter && _fromHere) {
            ChessConnector.startCharacterGameFrom(from.gameId, from.ply, character.characterId, side.checkedIndex,
                                                  rules.clock.limitSec, rules.clock.incSec)
        } else if (vsCharacter) {
            ChessConnector.startCharacterGame(character.characterId, side.checkedIndex, rules.clock.limitSec, rules.clock.incSec,
                                              rules.variant.startPosition)
        } else if (_fromHere) {
            ChessConnector.startComputerGameFrom(from.gameId, from.ply, Math.round(level), side.checkedIndex, rules.clock.limitSec, rules.clock.incSec,
                                                 engine.engineId)
        } else {
            ChessConnector.startComputerGame(Math.round(level), side.checkedIndex, rules.clock.limitSec, rules.clock.incSec,
                                             rules.variant.startPosition, engine.engineId)
        }
    }

    // Scrolls when the window is too low for all of it (the characters, or 640x560).
    ScrollView {
        id: body
        objectName: "computerDialogBody"
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: body.availableWidth
            spacing: Theme.s2

            Label {
                objectName: "fromHereText"
                visible: dialog._fromHere
                text: dialog._fromHere ? Games.fromHereText(dialog.from) : ""
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.s2
            }

            RobotPicker {
                id: robot
                objectName: "computerRobot"
                chess960Only: dialog.from.chess960 ?? false   // that game goes on only against one that plays it
                onConfirmed: dialog.accept()
                onLevelsHelpRequested: dialog.levelsHelpRequested()
                Layout.fillWidth: true
            }

            Label { text: "You play"; color: Theme.textSecondary; font: Theme.caption; Layout.topMargin: Theme.s2 }
            ChoiceRow {
                id: side
                objectName: "computerSide"
                options: [{ label: "White" }, { label: "Black" }, { label: "Random" }]
            }

            GameRules {
                id: rules
                objectName: "computerRules"
                flick: body.contentItem
                // BL-06: an engine without UCI_Chess960 plays standard chess only; nor does a Maia play it.
                hasVariant: !dialog._fromHere && robot.playsChess960
                rateable: !dialog.vsCharacter   // the characters' note says it already
                Layout.fillWidth: true
                Layout.topMargin: Theme.s3
            }
        }
    }

    footer: DialogButtonBox {
        defaultButton: primaryButton // highlighted (the box sets it, Qt 6.11+)
        Button {
            id: primaryButton
            objectName: "startComputerGameButton"
            text: "Start game"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: "Cancel"
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
