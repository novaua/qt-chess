import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Settings → About → Keyboard shortcuts: every key of the window and its pages. A new shortcut is added here
// too. SettingsPage owns it.
AppDialog {
    id: dialog
    objectName: "shortcutsDialog"

    title: "Keyboard shortcuts"
    width: Math.min(560, (parent?.width ?? 560) - 2 * Theme.s5)
    height: Math.min(implicitHeight, (parent?.height ?? 0) - 2 * Theme.s3)
    onAboutToShow: body.contentItem.contentY = 0

    ScrollView {   // scrolls when the window is too low for all of it
        id: body
        anchors.fill: parent
        contentWidth: availableWidth

        GridLayout {
            width: body.availableWidth
            columns: 2
            columnSpacing: Theme.s4
            rowSpacing: Theme.s2

            Repeater {
                model: [
                    ["Ctrl+N", "New game vs the computer; after a game, a new one like it"],
                    ["Ctrl+O", "Your games (Home)"],
                    ["Tab  Space", "Move between buttons and cards, and press one"],
                    ["Esc", "Back; in a game, close the move sheet or go Home"],
                    ["← →", "Previous or next move"],
                    ["Home  End", "First move or the live position"],
                    ["F", "Turn the board around"],
                    ["C", "Open the chat (online game)"],
                    ["Ctrl+Z", "Take back a move"],
                    ["P", "Pause a robot vs robot game, or go on"],
                    ["Ctrl+S", "Export the game as PGN"],
                    ["F1", "Computer levels"],
                    ["Ctrl+M", "Recent messages"],
                    ["Ctrl+,", "Settings"],
                    ["Alt+S", "Type in moves (two-player game)"],
                    ["Enter  Esc", "In a dialog: the main button, or Cancel"],
                ]
                delegate: Repeater {
                    required property var modelData
                    model: modelData
                    Label {
                        required property string modelData
                        required property int index
                        text: modelData
                        font: index === 0 ? Theme.bodyStrong : Theme.body
                        color: index === 0 ? Theme.textPrimary : Theme.textSecondary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: index === 1
                        Layout.preferredWidth: index === 0 ? 96 : -1
                    }
                }
            }
        }
    }

    footer: DialogButtonBox {
        defaultButton: doneButton // highlighted (the box sets it, Qt 6.11+)
        Button {
            id: doneButton
            objectName: "shortcutsDoneButton"
            text: "Done"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }
}
