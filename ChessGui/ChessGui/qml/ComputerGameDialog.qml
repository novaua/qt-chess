import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus
import "games.js" as Games

// New game against the robot: the player's side, the engine (BL-06 step 3: with more than one that can play),
// the level, the variant (LI-01A) and the clock. Play from here (BL-19): openFrom() starts it from a position of
// a kept game instead (ChessConnector.PlayFromHere), whose start it keeps (no Variant row), its engine offered.
// The game keeps its engine: Rematch takes the same one, and there is no change during the game.
AppDialog {
    id: dialog

    property alias level: levelSlider.value   // the levels help can pick one
    property var from: ({})                   // Play from here: ChessConnector.PlayFromHere; {} = a new game
    readonly property bool _fromHere: from.gameId !== undefined
    // The robot's engine: one of Engines.gameEngines (those whose check passed, the one used now first).
    property string engineId: ""
    readonly property var engine: Engines.gameEngines.find(e => e.engineId === engineId) ?? Engines.gameEngines[0]
    function _pickEngine(id) {
        engineId = Engines.gameEngines.some(e => e.engineId === id) ? id : Engines.gameEngines[0].engineId
    }

    signal levelsHelpRequested()

    // Open with the last game's choices; open() keeps the current ones (back from the levels help).
    // chess960: the variant to offer (the result card's New game: the game's own); else the last one chosen.
    function openNew(chess960) {
        from = ({})
        level = ChessConnector.LastLevel
        // The side chosen here last time, not the last game's: a rematch may have swapped that (#193).
        side.checkedIndex = AppSettings.computerSide >= 0 ? AppSettings.computerSide : ChessConnector.PlayerPlaysWhite ? 0 : 1
        _pickEngine(AppSettings.computerEngine)
        variant.choose(chess960 ?? AppSettings.chess960)
        clock.restore()
        open()
    }
    // From the position `position` (PlayFromHere): the player takes the side to move.
    function openFrom(position) {
        from = position
        level = ChessConnector.LastLevel
        side.checkedIndex = position.whiteToMove ? 0 : 1
        _pickEngine(position.engineId || AppSettings.computerEngine)   // the game's engine, when it is still here
        clock.restore()
        open()
    }

    readonly property var _info: ChessConnector.Levels[Math.round(levelSlider.value) - 1]

    title: _fromHere ? "Play from here vs computer" : "Play vs computer"
    width: 420

    onAccepted: {
        clock.remember()
        if (_fromHere) {
            ChessConnector.startComputerGameFrom(from.gameId, from.ply, Math.round(levelSlider.value), side.checkedIndex, clock.limitSec, clock.incSec,
                                                 engine.engineId)
        } else {
            variant.remember()
            AppSettings.computerSide = side.checkedIndex   // not from Play from here: the side to move chose it
            AppSettings.computerEngine = engine.engineId   // ditto: the game's engine was offered there
            ChessConnector.startComputerGame(Math.round(levelSlider.value), side.checkedIndex, clock.limitSec, clock.incSec,
                                             variant.startPosition, engine.engineId)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.s2

        Label {
            objectName: "fromHereText"
            visible: dialog._fromHere
            text: dialog._fromHere ? Games.fromHereText(dialog.from) : ""
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
            Layout.bottomMargin: Theme.s2
        }

        Label { text: "You play"; color: Theme.textSecondary; font: Theme.caption }
        ChoiceRow {
            id: side
            objectName: "computerSide"
            options: [{ label: "White" }, { label: "Black" }, { label: "Random" }]
        }

        Label {
            visible: engineBox.visible
            text: "Engine"
            color: Theme.textSecondary; font: Theme.caption
            Layout.topMargin: Theme.s2
        }
        ComboBox {
            id: engineBox
            objectName: "computerEngine"
            visible: Engines.gameEngines.length > 1   // only the bundled one: nothing to choose
            model: Engines.gameEngines
            textRole: "name"
            currentIndex: Math.max(0, Engines.gameEngines.findIndex(e => e.engineId === dialog.engine.engineId))
            displayText: dialog.engine.name + (dialog.engine.isDefault ? " (default)" : "")
            onActivated: index => dialog.engineId = Engines.gameEngines[index].engineId
            delegate: ItemDelegate {
                required property var modelData
                required property int index
                objectName: "computerEngine_" + modelData.engineId
                width: ListView.view ? ListView.view.width : implicitWidth
                text: modelData.name + (modelData.isDefault ? " (default)" : "")
                highlighted: engineBox.highlightedIndex === index
            }
            Accessible.name: "Engine"
            Layout.fillWidth: true
        }

        Label {
            text: "Level"
            color: Theme.textSecondary; font: Theme.caption
            Layout.topMargin: Theme.s2
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s1

            Label {
                text: dialog._info.level + " · " + dialog._info.name
                font: Theme.bodyStrong
            }
            Label {
                text: dialog._info.rating
                color: Theme.textSecondary
                Layout.fillWidth: true
            }
            IconButton {
                dense: true
                icon.source: Theme.icon("info")
                tip: "What do the levels mean?"
                onClicked: dialog.levelsHelpRequested()
            }
        }
        Slider {
            id: levelSlider
            from: 1; to: ChessConnector.Levels.length; stepSize: 1
            snapMode: Slider.SnapAlways
            Layout.fillWidth: true
            Accessible.name: "Computer level"
        }
        Label {
            text: dialog.engine.hasStrengthLimit ? dialog._info.hint : dialog._info.hintWithoutElo
            font: Theme.caption
            color: Theme.textSecondary
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        Label {   // BL-06: the engine isn't the bundled one
            objectName: "computerEngineNote"
            visible: !dialog.engine.bundled
            text: "The robot plays " + dialog.engine.name + ". Games against it aren't rated."
            font: Theme.caption
            color: Theme.textSecondary
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        VariantPicker {
            id: variant
            objectName: "computerVariant"
            allowed: dialog.engine.playsChess960   // BL-06: an engine without UCI_Chess960 plays standard chess only
            visible: !dialog._fromHere && allowed
            rateable: true
            Layout.fillWidth: true
            Layout.topMargin: Theme.s2
        }

        Label {
            text: "Clock"
            color: Theme.textSecondary; font: Theme.caption
            Layout.topMargin: Theme.s2
        }
        TimeControlPicker {
            id: clock
            Layout.fillWidth: true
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
