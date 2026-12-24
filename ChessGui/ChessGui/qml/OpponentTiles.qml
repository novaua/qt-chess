import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl

// The opponents to choose from in the setup dialogs, a tile each (avatar, name), five in a row: the robot's
// characters (CharacterPicker) and the profiles (TwoPlayerDialog). `opponents`: [{ id, name, avatarUrl, tip?,
// description? }]; avatarUrl "" draws a person (Guest), `description` is said after the name by a screen reader.
// One Tab stop, like a group of radio buttons: the arrow keys pick the next.
Flow {
    id: tiles

    property var    opponents: []
    property string selected              // the chosen one's id
    property string tileName: "opponent_" // the tiles' objectName, before the id
    property string label: "Opponent"

    signal confirmed()   // a double click: this one, and start

    readonly property int _columns: 5

    spacing: Theme.s1
    activeFocusOnTab: true
    Accessible.role: Accessible.List
    Accessible.name: label

    function _step(delta) {
        const next = opponents.findIndex(o => o.id === selected) + delta
        if (next >= 0 && next < opponents.length)
            selected = opponents[next].id
    }
    Keys.onLeftPressed:  _step(-1)
    Keys.onRightPressed: _step(1)
    Keys.onUpPressed:    _step(-_columns)
    Keys.onDownPressed:  _step(_columns)

    Repeater {
        model: tiles.opponents

        Rectangle {
            id: tile
            required property var modelData
            readonly property bool isSelected: modelData.id === tiles.selected

            objectName: tiles.tileName + modelData.id
            width: Math.floor((tiles.width - (tiles._columns - 1) * tiles.spacing) / tiles._columns)
            height: 76
            radius: Theme.radiusCard
            color: isSelected ? Theme.selectedBg
                 : tileMouse.containsMouse ? Theme.cardBgHover : Theme.cardBg
            border.color: isSelected ? Theme.accent : Theme.cardStroke
            border.width: isSelected ? 2 : 1

            Accessible.role: Accessible.RadioButton
            Accessible.name: modelData.name + (modelData.description ? ", " + modelData.description : "")
            Accessible.checked: isSelected

            ToolTip.visible: tileMouse.containsMouse && ToolTip.text !== ""
            ToolTip.text: modelData.tip ?? (nameText.truncated ? modelData.name : "")
            ToolTip.delay: 500

            Column {
                anchors.centerIn: parent
                spacing: Theme.s1

                Item {
                    width: 40; height: 40
                    anchors.horizontalCenter: parent.horizontalCenter
                    Image {
                        anchors.fill: parent
                        visible: tile.modelData.avatarUrl !== ""
                        source: tile.modelData.avatarUrl
                        sourceSize: Qt.size(80, 80)
                        fillMode: Image.PreserveAspectFit
                    }
                    IconImage {
                        anchors.centerIn: parent
                        visible: tile.modelData.avatarUrl === ""
                        source: Theme.icon("person")
                        sourceSize.width: 28; sourceSize.height: 28
                        color: Theme.textSecondary
                    }
                }
                Text {
                    id: nameText
                    text: tile.modelData.name
                    color: Theme.textPrimary
                    font: Theme.caption
                    width: tile.width - 2 * Theme.s1
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    anchors.horizontalCenter: parent.horizontalCenter
                }
            }

            FocusRing { visible: tiles.activeFocus && tile.isSelected }

            MouseArea {
                id: tileMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: tiles.selected = tile.modelData.id
                onDoubleClicked: tiles.confirmed()
            }
        }
    }
}
