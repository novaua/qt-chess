import QtQuick
import QtQuick.Controls

// The piece sets to choose from (Theme.pieceSets, BL-43), each a tile that shows the set: its black pieces
// above its white ones on the board's squares, its name below. A click picks it at once (AppSettings.pieceSet).
// One Tab stop, like a group of radio buttons: the arrow keys pick the next set. Tiles wrap in a narrow window.
Flow {
    id: picker

    property real squareSize: 30

    spacing: Theme.s3
    activeFocusOnTab: true
    Accessible.role: Accessible.List
    Accessible.name: "Pieces"

    readonly property var _keys: ["K", "Q", "R", "B", "N", "P"]

    function pick(id) { AppSettings.pieceSet = id }
    function _step(delta) {
        var sets = Theme.pieceSets
        var i = sets.findIndex(s => s.id === AppSettings.pieceSet)
        var next = i < 0 ? 0 : i + delta
        if (next >= 0 && next < sets.length && next !== i)
            pick(sets[next].id)
    }
    Keys.onLeftPressed:  _step(-1)
    Keys.onRightPressed: _step(1)
    Keys.onUpPressed:    _step(-1)
    Keys.onDownPressed:  _step(1)

    Repeater {
        model: Theme.pieceSets
        delegate: Rectangle {
            id: tile
            required property var modelData
            readonly property bool isSelected: AppSettings.pieceSet === modelData.id

            objectName: "pieceSet_" + modelData.id   // for the UI tests
            width: strip.width + 2 * Theme.s2
            height: strip.height + nameLabel.implicitHeight + 3 * Theme.s2
            radius: Theme.radiusCard
            color: isSelected ? Theme.selectedBg : tileMouse.containsMouse ? Theme.cardBgHover : "transparent"
            border.color: isSelected ? Theme.accent : Theme.cardStroke
            border.width: isSelected ? 2 : 1

            Accessible.role: Accessible.RadioButton
            Accessible.name: modelData.name
            Accessible.checked: isSelected

            // Black's pieces on the top row, White's below, on alternating squares (a1 is dark, as on the board).
            Grid {
                id: strip
                x: Theme.s2; y: Theme.s2
                columns: 6
                Repeater {
                    model: 12
                    Rectangle {
                        required property int index
                        readonly property string key: index < 6 ? picker._keys[index].toLowerCase()
                                                                : picker._keys[index - 6]
                        width: picker.squareSize; height: picker.squareSize
                        color: (index + Math.floor(index / 6)) % 2 === 0 ? Theme.squareLight : Theme.squareDark
                        Image {
                            anchors.centerIn: parent
                            width: 0.9 * parent.width; height: width   // as on the board (ChessFigures)
                            source: Theme.piece(parent.key, tile.modelData.id)
                            sourceSize: Qt.size(2 * width, 2 * height)   // sharp when small
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                        }
                    }
                }
            }
            Label {
                id: nameLabel
                anchors { top: strip.bottom; topMargin: Theme.s2; horizontalCenter: parent.horizontalCenter }
                text: tile.modelData.name
                font: tile.isSelected ? Theme.bodyStrong : Theme.body
            }

            FocusRing { visible: picker.activeFocus && tile.isSelected }

            MouseArea {
                id: tileMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: picker.pick(tile.modelData.id)
            }
        }
    }
}
