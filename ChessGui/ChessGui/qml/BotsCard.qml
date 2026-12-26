import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// LI-39: "Play a bot" on the Online page: the bots online on a server that has them (its traits' bots;
// Online.current.bots), each a tile with its level and "in a game". A click: botChosen, the page's challenge card
// with its name. No bots: no card.
SectionCard {
    id: card
    objectName: "botsCard"

    property string selected     // the bot the challenge card names, "" none
    signal botChosen(string name)

    readonly property var bots: Online.current.bots
    readonly property bool available: Online.current.server.traits.bots && bots.length > 0

    title: "Play a bot"
    subtitle: Online.current.botsError !== "" ? "Couldn't load the bots: " + Online.current.botsError
            : "Level 1 is the easiest, 5 the strongest. One in a game answers when that game ends."

    GridLayout {
        id: grid
        readonly property real cardWidth: Math.floor((card.contentWidth - (columns - 1) * columnSpacing) / columns)
        columns: card.contentWidth >= 440 ? 3 : 2
        columnSpacing: Theme.s2
        rowSpacing: Theme.s2
        Layout.fillWidth: true

        Repeater {
            model: card.bots
            delegate: AbstractButton {
                id: tile
                required property var modelData
                readonly property bool chosen: modelData.name === card.selected
                objectName: "bot_" + modelData.name
                text: modelData.name
                padding: Theme.s3
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                Layout.preferredWidth: grid.cardWidth
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                Accessible.name: text
                Accessible.description: details.text
                ToolTip.visible: hovered && nameLabel.truncated
                ToolTip.text: text
                ToolTip.delay: 600
                onClicked: card.botChosen(modelData.name)

                background: Rectangle {
                    radius: Theme.radiusCard
                    color: tile.chosen ? Theme.selectedBg : tile.hovered || tile.down ? Theme.cardBgHover : Theme.layerBg
                    border.color: tile.chosen || tile.visualFocus ? Theme.accent : Theme.cardStroke
                    border.width: tile.chosen || tile.visualFocus ? 2 : 1
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
                contentItem: ColumnLayout {
                    spacing: 2
                    Label {
                        id: nameLabel
                        text: tile.text
                        textFormat: Text.PlainText   // the server's
                        font: Theme.bodyStrong
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        id: details
                        text: "Level " + tile.modelData.level + (tile.modelData.playing ? " · in a game" : "")
                        font: Theme.caption
                        color: Theme.textSecondary
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    RowLayout {
        spacing: Theme.s2
        Button {
            objectName: "refreshBotsButton"
            text: "Refresh"
            flat: true
            enabled: !Online.current.botsLoading
            onClicked: Online.current.loadBots()
        }
        BusyIndicator {
            visible: Online.current.botsLoading
            running: visible
            Layout.preferredWidth: 20; Layout.preferredHeight: 20
        }
    }
}
