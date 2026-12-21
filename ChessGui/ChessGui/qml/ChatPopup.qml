import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// The game's chat (LI-08), as lichess.org's: "Chat room" with its switch, the lines as `name: text`
// (the opponent's title before their name, the server's own lines grey and italic), the preset phrases
// still to offer, and the input ("Please be nice in the chat!", 140 characters, Enter sends). A panel in
// the page, not a Popup (as MessagesFlyout): GamePage puts it above the chat button and shows it while
// `ChessConnector.ChatOpen`. Nothing is covered by a scrim: the board stays playable. All the chat's
// state is ChessConnector's (Chat, ChatMuted, ChatPhrases, ChatPhrasesOnly, sendChat, setChatMuted); this only
// draws it. With a guest on Viger Chess (ChatPhrasesOnly) the input is off: the phrases are all there is (LI-30).
Rectangle {
    id: popup
    objectName: "chatPopup"

    signal closeRequested()

    property string error: ""   // "Chat failed: …", under the input until the next try or edit

    implicitWidth: 340
    implicitHeight: 420
    radius: Theme.radiusCard
    color: Theme.cardBg
    border.color: Theme.cardStroke
    clip: true

    readonly property bool muted: ChessConnector.ChatMuted
    readonly property bool phrasesOnly: ChessConnector.ChatPhrasesOnly // LI-30: a guest plays on Viger Chess

    function focusInput() { input.forceActiveFocus() }

    onVisibleChanged: {
        if (visible) {
            error = ""
            list.stick = true
            Qt.callLater(() => { list.positionViewAtEnd(); if (!muted && !phrasesOnly) input.forceActiveFocus() })
        } else {
            input.focus = false
        }
    }

    Shortcut {
        sequence: "Escape"
        enabled: popup.visible
        onActivated: popup.closeRequested()
    }

    Connections {
        target: ChessConnector
        function onChatFailed(message) { popup.error = message }
    }

    function _escape(text) {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }
    function _html(who, title, text, kind) {
        if (kind === "server")
            return "<i>" + _escape(who + ": " + text) + "</i>"
        const titleColor = title === "BOT" ? Theme.botTitle : Theme.playerTitle
        return (title !== "" ? "<font color=\"" + titleColor + "\">" + _escape(title) + "</font> " : "")
             + "<b><font color=\"" + (kind === "mine" ? Theme.accent : Theme.textPrimary) + "\">" + _escape(who)
             + ":</font></b> " + _escape(text)
    }

    function _send(text) {
        const line = text.trim()
        if (line === "")
            return
        popup.error = ""
        ChessConnector.sendChat(line)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.s3
        spacing: Theme.s2

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: "Chat room"
                font: Theme.bodyStrong
                Layout.fillWidth: true
            }
            Switch {
                objectName: "chatSwitch"
                checked: !popup.muted
                onToggled: ChessConnector.setChatMuted(!checked)
                Accessible.name: "Chat room on"
                ToolTip.visible: hovered
                ToolTip.text: popup.muted ? "Chat is off for this game: turn it on" : "Turn the chat off for this game"
                ToolTip.delay: 400
            }
            IconButton {
                objectName: "chatCloseButton"
                dense: true
                icon.source: Theme.icon("close")
                tip: "Close the chat"
                onClicked: popup.closeRequested()
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: list
                objectName: "chatList"
                anchors.fill: parent
                visible: !popup.muted
                clip: true
                spacing: 4
                model: ChessConnector.Chat
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }

                // The list sticks to its end, unless the player scrolled up to read.
                property bool stick: true
                onMovementEnded: stick = atYEnd
                onContentHeightChanged: if (stick) Qt.callLater(positionViewAtEnd)

                delegate: Item {
                    id: row
                    required property string who
                    required property string title
                    required property string text
                    required property string kind
                    width: ListView.view.width - 12
                    implicitHeight: line.implicitHeight
                    height: implicitHeight
                    Text {
                        id: line
                        width: parent.width
                        wrapMode: Text.Wrap
                        textFormat: Text.StyledText
                        font: Theme.body
                        color: row.kind === "server" ? Theme.textSecondary : Theme.textPrimary
                        text: popup._html(row.who, row.title, row.text, row.kind)
                    }
                }
            }

            Label {
                objectName: "chatOffNote"
                anchors.centerIn: parent
                width: parent.width - 2 * Theme.s4
                visible: popup.muted
                text: "The chat is off for this game."
                color: Theme.textSecondary
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }
        }

        Flow {
            id: phrases
            objectName: "chatPhrases"
            Layout.fillWidth: true
            spacing: Theme.s1
            visible: ChessConnector.ChatPhrases.length > 0
            Repeater {
                model: ChessConnector.ChatPhrases
                delegate: Button {
                    required property string modelData
                    required property int index
                    objectName: "chatPhrase-" + index
                    text: modelData
                    font: Theme.caption
                    implicitHeight: 28
                    onClicked: popup._send(modelData)
                }
            }
        }

        Label {
            objectName: "chatError"
            Layout.fillWidth: true
            visible: popup.error !== ""
            text: popup.error
            color: Theme.critical
            font: Theme.caption
            wrapMode: Text.Wrap
        }

        TextField {
            id: input
            objectName: "chatInput"
            Layout.fillWidth: true
            enabled: !popup.muted && !popup.phrasesOnly
            placeholderText: popup.phrasesOnly ? "With a guest, only these phrases can be sent"
                                               : "Please be nice in the chat!"
            maximumLength: 140
            Accessible.name: "Chat message"
            onTextEdited: popup.error = ""
            onAccepted: {
                popup._send(text)
                text = ""
            }
        }
    }
}
