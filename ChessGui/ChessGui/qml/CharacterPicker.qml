import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// The robot's characters to choose from (BL-54, of Characters.available): a tile each, and under them the
// chosen one's strength in words and bio (the others' are their tiles' tooltips). `selected` is its id.
ColumnLayout {
    id: picker

    property alias selected: tiles.selected
    property var   characters: Characters.available   // those offered
    readonly property var _chosen: characters.find(c => c.characterId === selected)

    signal confirmed()

    spacing: Theme.s1

    OpponentTiles {
        id: tiles
        label: "Character"
        tileName: "character_"
        opponents: picker.characters.map(c => ({ id: c.characterId, name: c.name, avatarUrl: c.avatarUrl,
                                                 tip: c.strength + ". " + c.bio, description: c.strength + ". " + c.bio }))
        onConfirmed: picker.confirmed()
        Layout.fillWidth: true
    }
    RowLayout {
        spacing: Theme.s1
        Layout.topMargin: Theme.s1
        Label {
            text: picker._chosen?.name ?? ""
            font: Theme.bodyStrong
        }
        Label {
            objectName: "characterStrength"
            text: picker._chosen ? "· " + picker._chosen.strength : ""
            color: Theme.textSecondary
        }
    }
    Label {
        objectName: "characterBio"
        text: picker._chosen?.bio ?? ""
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }
}
