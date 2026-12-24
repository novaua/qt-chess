import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// The robot's characters to choose from (BL-54, of Characters.available): avatar, name, strength in words, bio;
// `selected` is the chosen one's id. One Tab stop, like a group of radio buttons: the arrow keys pick the next.
ColumnLayout {
    id: picker

    property string selected
    property var characters: Characters.available   // those offered

    spacing: Theme.s1
    activeFocusOnTab: true
    Accessible.role: Accessible.List
    Accessible.name: "Character"

    function _step(delta) {
        const all = characters
        const next = all.findIndex(c => c.characterId === selected) + delta
        if (next >= 0 && next < all.length)
            selected = all[next].characterId
    }
    Keys.onUpPressed:   _step(-1)
    Keys.onDownPressed: _step(1)

    Repeater {
        model: picker.characters

        Rectangle {
            id: row
            required property var modelData
            readonly property bool isSelected: modelData.characterId === picker.selected

            objectName: "character_" + modelData.characterId
            Layout.fillWidth: true
            implicitHeight: content.implicitHeight + 2 * Theme.s1
            radius: Theme.radiusCard
            color: isSelected ? Theme.selectedBg
                 : rowMouse.containsMouse ? Theme.cardBgHover
                 : Theme.cardBg
            border.color: isSelected ? Theme.accent : Theme.cardStroke
            border.width: isSelected && picker.activeFocus ? 2 : 1

            Accessible.role: Accessible.RadioButton
            Accessible.name: modelData.name + ", " + modelData.strength + ". " + modelData.bio
            Accessible.checked: isSelected

            RowLayout {
                id: content
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
                          leftMargin: Theme.s2; rightMargin: Theme.s3 }
                spacing: Theme.s3

                Image {
                    source: row.modelData.avatarUrl
                    sourceSize: Qt.size(72, 72)
                    fillMode: Image.PreserveAspectFit
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                }
                ColumnLayout {
                    spacing: 0
                    Layout.fillWidth: true

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: row.modelData.name
                            font: Theme.bodyStrong
                            Layout.fillWidth: true
                        }
                        Label {
                            text: row.modelData.strength
                            font: Theme.caption
                            color: Theme.textSecondary
                        }
                    }
                    Label {
                        text: row.modelData.bio
                        font: Theme.caption
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            MouseArea {
                id: rowMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: picker.selected = row.modelData.characterId
            }
        }
    }
}
