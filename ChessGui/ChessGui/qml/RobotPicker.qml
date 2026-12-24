import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// One robot chosen in a setup dialog (ComputerGameDialog; RobotsGameDialog has two): Levels | Characters, then a
// character (BL-54: CharacterPicker, its engine comes with it), or the engine (BL-06 step 3: with more than one
// that can play) and the level. choose(state()) puts a choice back; `choice` is what ChessConnector's
// startRobotsGame takes.
ColumnLayout {
    id: picker

    property bool chess960Only: false   // only the characters that play Chess960 (Maia doesn't)
    property bool playedAgainst: true   // the player's opponent: says that some of its games aren't rated

    property alias level: levelSlider.value
    // The engine: one of Engines.gameEngines (those whose check passed, the one used now first).
    property string engineId: ""
    readonly property var engine: Engines.gameEngines.find(e => e.engineId === engineId) ?? Engines.gameEngines[0]

    readonly property var characters: Characters.available.filter(c => c.playsChess960 || !chess960Only)
    // The chosen one is gone (its engine or network failed) while the dialog is open: `character` falls back to the
    // first, and its tile shows it.
    onCharactersChanged: {
        if (characters.length > 0 && !characters.some(c => c.characterId === tiles.selected))
            tiles.selected = characters[0].characterId
    }
    readonly property bool vsCharacter: opponents.checkedIndex === 1 && characters.length > 0
    readonly property var character: characters.find(c => c.characterId === tiles.selected) ?? characters[0]

    readonly property bool playsChess960: vsCharacter ? character.playsChess960 : engine.playsChess960
    readonly property var choice: vsCharacter ? ({ characterId: character.characterId })
                                              : ({ level: Math.round(level), engineId: engine.engineId })
    // As a card shows it: "Ember", "Aggressive club player"; "Stockfish 17.1", "Level 3 · Club Player".
    readonly property string name: vsCharacter ? character.name : engine.name
    readonly property string detail: vsCharacter ? character.strength : "Level " + _info.level + " · " + _info.name
    readonly property string avatarUrl: vsCharacter ? character.avatarUrl : "qrc:/app/pics/avatars/robot.png"

    signal confirmed()              // a double click on a character: this one, and start
    signal levelsHelpRequested()

    readonly property var _info: ChessConnector.Levels[Math.round(levelSlider.value) - 1]

    // { vsCharacter, characterId, level, engineId }; one that isn't here any more: the first there is.
    function choose(robot) {
        level = robot.level ?? 3
        engineId = Engines.gameEngines.some(e => e.engineId === robot.engineId) ? robot.engineId : Engines.gameEngines[0].engineId
        tiles.selected = characters.some(c => c.characterId === robot.characterId) ? robot.characterId
                       : characters.length > 0 ? characters[0].characterId : ""
        opponents.checkedIndex = robot.vsCharacter ? 1 : 0
    }
    function state() {
        return { vsCharacter: vsCharacter, characterId: character?.characterId ?? "", level: Math.round(level), engineId: engine.engineId }
    }

    spacing: Theme.s2

    ChoiceRow {
        id: opponents
        objectName: "computerOpponents"
        visible: picker.characters.length > 0
        options: [{ label: "Levels" }, { label: "Characters" }]
        Layout.bottomMargin: Theme.s1
    }

    CharacterPicker {
        id: tiles
        objectName: "characterPicker"
        characters: picker.characters
        visible: picker.vsCharacter
        onConfirmed: picker.confirmed()
        Layout.fillWidth: true
    }
    Label {
        objectName: "characterNote"
        visible: picker.vsCharacter
        text: picker.vsCharacter ? "Plays on " + picker.character.engineName + "."
                                   + (picker.playedAgainst ? " Games against characters aren't rated." : "") : ""
        font: Theme.caption
        color: Theme.textSecondary
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }

    Label {   // Lc0 is there, no Maia network is
        objectName: "networkHint"
        visible: picker.vsCharacter && Characters.engineWithoutNetwork !== "" && !picker.chess960Only
        text: Characters.engineWithoutNetwork + " can play like a human with a Maia network. "
              + "Add one in Settings → Computer → Manage…"
        font: Theme.caption
        color: Theme.textSecondary
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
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
        visible: !picker.vsCharacter && Engines.gameEngines.length > 1   // only the bundled one: nothing to choose
        model: Engines.gameEngines
        textRole: "name"
        currentIndex: Math.max(0, Engines.gameEngines.findIndex(e => e.engineId === picker.engine.engineId))
        displayText: picker.engine.name + (picker.engine.isDefault ? " (default)" : "")
        onActivated: index => picker.engineId = Engines.gameEngines[index].engineId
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
        visible: !picker.vsCharacter
        text: "Level"
        color: Theme.textSecondary; font: Theme.caption
        Layout.topMargin: Theme.s2
    }
    RowLayout {
        visible: !picker.vsCharacter
        Layout.fillWidth: true
        spacing: Theme.s1

        Label {
            text: picker._info.level + " · " + picker._info.name
            font: Theme.bodyStrong
        }
        Label {
            text: picker._info.rating
            color: Theme.textSecondary
            Layout.fillWidth: true
        }
        IconButton {
            dense: true
            icon.source: Theme.icon("info")
            tip: "What do the levels mean?"
            onClicked: picker.levelsHelpRequested()
        }
    }
    Slider {
        id: levelSlider
        objectName: "computerLevel"
        visible: !picker.vsCharacter
        from: 1; to: ChessConnector.Levels.length; stepSize: 1
        snapMode: Slider.SnapAlways
        Layout.fillWidth: true
        Accessible.name: "Computer level"
    }
    Label {
        visible: !picker.vsCharacter
        text: picker.engine.hasStrengthLimit ? picker._info.hint : picker._info.hintWithoutElo
        font: Theme.caption
        color: Theme.textSecondary
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }

    Label {   // BL-06: the engine isn't the bundled one
        objectName: "computerEngineNote"
        visible: picker.playedAgainst && !picker.vsCharacter && !picker.engine.bundled
        text: "The robot plays " + picker.engine.name + ". Games against it aren't rated."
        font: Theme.caption
        color: Theme.textSecondary
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }
}
