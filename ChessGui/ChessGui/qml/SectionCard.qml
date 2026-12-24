import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

// A titled card on a full page (Profile, later Settings). Children go in a column under the title.
// foldable: the title is a button (foldButton) that folds the card to it; the card's user hides its content by `expanded`.
Rectangle {
    id: card

    property string title
    property string subtitle
    property bool foldable: false
    property bool expanded: !foldable
    default property alias content: column.data
    // The width the children get (the card minus its margins), e.g. to size a grid of them.
    readonly property real contentWidth: column.width

    implicitHeight: column.implicitHeight + 2 * Theme.s4
    radius: Theme.radiusCard
    color: Theme.cardBg
    border.color: Theme.cardStroke

    AbstractButton {
        id: foldButton
        objectName: "foldButton"
        visible: card.foldable
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: titles.height + 2 * Theme.s4
        hoverEnabled: true
        Accessible.name: card.title
        Accessible.description: card.expanded ? "Hide the choices" : "Show the choices"
        onClicked: card.expanded = !card.expanded
        background: Rectangle {
            radius: Theme.radiusCard
            color: foldButton.hovered ? Theme.cardBgHover : "transparent"
            border.color: foldButton.hovered ? Theme.cardStroke : "transparent"
            FocusRing { visible: foldButton.visualFocus }
        }
        IconImage {
            anchors { right: parent.right; rightMargin: Theme.s4; verticalCenter: parent.verticalCenter }
            source: Theme.icon("next")
            rotation: card.expanded ? -90 : 90
            sourceSize.width: 16; sourceSize.height: 16
            color: Theme.textSecondary
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.s4 }
        spacing: Theme.s3

        ColumnLayout {
            id: titles
            spacing: 2
            visible: card.title !== ""
            Layout.fillWidth: true
            Layout.rightMargin: card.foldable ? 16 + Theme.s3 : 0   // the arrow's

            Label {
                text: card.title
                font: Theme.bodyStrong
                Layout.fillWidth: true
            }
            Label {
                text: card.subtitle
                visible: text !== ""
                font: Theme.caption
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
    }
}
