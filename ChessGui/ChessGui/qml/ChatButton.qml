import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import ChessPlusPlus

// The game's chat button (LI-08): round, in the strip the game page reserves for it, so it covers
// nothing. `unread` is the count of lines not read: a badge ("9+" from ten) and, until the chat is
// opened, a slow pulse (a still ring with Reduce animations). `active`: the chat is open.
AbstractButton {
    id: button

    property int  unread: 0
    property bool active: false

    implicitWidth: 48
    implicitHeight: 48
    hoverEnabled: true
    Accessible.name: unread > 0 ? "Chat, " + unread + " unread" : "Chat"
    ToolTip.visible: hovered
    ToolTip.text: "Chat (C)"
    ToolTip.delay: 400

    background: Rectangle {
        radius: width / 2
        color: button.active ? Theme.selectedBg : button.hovered ? Theme.cardBgHover : Theme.cardBg
        border.color: button.unread > 0 ? Theme.accent : Theme.cardStroke
        border.width: button.unread > 0 ? 2 : 1

        FocusRing { visible: button.visualFocus }

        // The pulse: a ring that grows and fades, while there is something unread.
        Rectangle {
            id: pulse
            objectName: "chatPulse"
            anchors.centerIn: parent
            width: parent.width
            height: width
            radius: width / 2
            color: "transparent"
            border.color: Theme.accent
            border.width: 2
            visible: button.unread > 0 && !Theme.reduceMotion
            opacity: 0
            scale: 1
            SequentialAnimation {
                running: pulse.visible
                loops: Animation.Infinite
                ParallelAnimation {
                    NumberAnimation { target: pulse; property: "scale"; from: 1; to: 1.35; duration: 1200; easing.type: Easing.OutCubic }
                    NumberAnimation { target: pulse; property: "opacity"; from: 0.7; to: 0; duration: 1200 }
                }
                PauseAnimation { duration: 600 }
            }
        }
    }

    contentItem: IconImage {
        source: Theme.icon("chat")
        sourceSize.width: Theme.iconSize
        sourceSize.height: Theme.iconSize
        color: button.unread > 0 ? Theme.accent : Theme.textPrimary
    }

    Rectangle {
        objectName: "chatBadge"
        visible: button.unread > 0
        height: 20
        width: Math.max(20, badgeText.implicitWidth + 10)
        radius: 10
        color: Theme.accent
        anchors { top: parent.top; right: parent.right; topMargin: -4; rightMargin: -4 }
        Label {
            id: badgeText
            anchors.centerIn: parent
            text: button.unread > 9 ? "9+" : String(button.unread)
            font.pixelSize: 12
            font.weight: Font.DemiBold
            color: Theme.textOnColor
        }
    }
}
