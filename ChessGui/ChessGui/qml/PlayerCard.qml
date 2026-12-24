import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A player beside the board: avatar, title and name (a Lichess player's: "GM", LI-07), a detail (the
// robot's level, a Lichess player's rating), the pieces they have taken
// with "+N", whose turn it is (an accent bar and a pulse on the avatar) and their clock.
// In a row above or below the board, or `stacked` in the player column left of it (BL-13): the clock
// on its own row, the detail under the name and the captured pieces wrapping; `clockFirst` puts the clock at the card's top (the
// top card) instead of its bottom, so both clocks sit at the column's outer edges, as on lichess.org.
// LI-26: while an online game waits for this side's first move, its time left for it shows in the captured
// pieces' place (none can be taken before it): yellow from 20 s, red from 10 s.
Rectangle {
    id: card

    property string avatarUrl
    property string avatarFallback: ""   // LI-11: shown while avatarUrl loads or when it can't (a flair offline)
    property string flair: ""            // LI-11: a Lichess flair's image, small after the name
    property string avatarTip: ""   // tooltip; empty = the avatar is not clickable
    property bool   avatarClickable: true   // false: a tooltip only (BL-54, a character)
    property string name
    property string title: ""   // a Lichess title ("GM", "BOT"), before the name as on lichess.org
    property string detail
    property bool   isActive:  false
    property bool   pulsing:   isActive   // the avatar's pulse; false: a paused robot (BL-52)
    property var    pieces:    []
    property int    advantage: 0
    property string clockText: ""      // empty: a game without a clock
    property bool   clockRunning: false
    property bool   clockLow:  false
    property bool   stacked:   false
    property bool   clockFirst: false  // stacked: the clock on top
    property int    firstMoveSeconds: -1   // LI-26: the seconds left for this side's first move; -1 none

    signal avatarClicked()

    implicitHeight: stacked ? stackedLoader.implicitHeight + 2 * Theme.s3 : Theme.playerCardHeight
    radius: Theme.radiusCard
    color: Theme.cardBg
    border.color: Theme.cardStroke

    Accessible.role: Accessible.Pane
    Accessible.name: (title !== "" ? title + " " : "") + name + (detail !== "" ? ", " + detail : "") + (isActive ? ", to move" : "") + (clockText !== "" ? ", " + clockText : "")
                     + (firstMoveSeconds >= 0 ? ", " + _firstMoveText : "")

    // The side to move: an accent bar on the left edge.
    Rectangle {
        visible: card.isActive
        width: 3
        radius: 1.5
        color: Theme.accent
        anchors {
            left: parent.left; leftMargin: 3
            top: parent.top; topMargin: Theme.s3
            bottom: parent.bottom; bottomMargin: Theme.s3
        }
    }

    component Avatar: Rectangle {
        implicitWidth: 40
        implicitHeight: 40
        radius: Theme.radiusAvatar
        color: Theme.layerBg
        border.color: card.isActive ? Theme.accent : Theme.cardStroke
        border.width: card.isActive ? 2 : 1

        // LI-11: the fallback under the avatar, seen while a web picture (a Lichess flair) loads or fails.
        Image {
            objectName: "playerAvatarFallback"
            anchors.fill: parent
            anchors.margins: 3
            fillMode: Image.PreserveAspectFit
            source: card.avatarFallback
            sourceSize: Qt.size(80, 80)
            visible: card.avatarFallback !== "" && avatarImage.status !== Image.Ready
        }
        Image {
            id: avatarImage
            objectName: "playerAvatar"
            anchors.fill: parent
            anchors.margins: 3
            fillMode: Image.PreserveAspectFit
            source: card.avatarUrl
            sourceSize: Qt.size(80, 80)
        }

        Rectangle {
            id: pulse
            anchors.fill: parent
            anchors.margins: 1
            radius: parent.radius - 1
            color: Theme.accent
            opacity: 0
            visible: card.pulsing

            // The window draws every frame while it runs (BL-11: 117 ms of CPU per second here, Release).
            // OpacityAnimators were no lighter (the GUI thread still synced 30 times a second, 130 ms).
            SequentialAnimation on opacity {
                running: card.pulsing && pulse.parent.visible && !Theme.reduceMotion
                loops: Animation.Infinite
                NumberAnimation { to: 0.2; duration: 850; easing.type: Easing.InOutSine }
                NumberAnimation { to: 0.0; duration: 850; easing.type: Easing.InOutSine }
            }
        }

        MouseArea {
            anchors.fill: parent
            enabled: card.avatarTip !== ""
            hoverEnabled: true
            cursorShape: card.avatarClickable ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: if (card.avatarClickable) card.avatarClicked()
            ToolTip.visible: containsMouse
            ToolTip.text: card.avatarTip
            ToolTip.delay: 300
        }
    }

    readonly property string _firstMoveText: firstMoveSeconds + " s to play the first move"
    // In the captured pieces' place: the time left for the first move while it runs, else the pieces.
    component FirstMove: Label {
        objectName: "firstMoveCountdown"
        text: card._firstMoveText
        font: card.firstMoveSeconds <= 20 ? Theme.bodyStrong : Theme.caption
        color: card.firstMoveSeconds <= 10 ? Theme.critical
             : card.firstMoveSeconds <= 20 ? Theme.caution : Theme.textSecondary
        elide: Text.ElideRight
    }

    component TitleLabel: Label {
        objectName: "playerTitle"
        text: card.title
        visible: text !== ""
        font: Theme.bodyStrong
        color: text === "BOT" ? Theme.botTitle : Theme.playerTitle
    }
    component NameLabel: Label {
        objectName: "playerName"
        text: card.name
        font: Theme.bodyStrong
        elide: Text.ElideRight
    }
    component FlairImage: Image {
        objectName: "playerFlair"
        source: card.flair
        visible: card.flair !== "" && status === Image.Ready
        fillMode: Image.PreserveAspectFit
        sourceSize: Qt.size(32, 32)
        Layout.preferredWidth: 16
        Layout.preferredHeight: 16
        Layout.fillWidth: false
    }
    component DetailLabel: Label {
        objectName: "playerDetail"
        text: card.detail
        visible: text !== ""
        font: Theme.caption
        color: Theme.textSecondary
        elide: Text.ElideRight
    }

    // In a row: the detail beside the name, whole or not at all (a narrow card beside a clock).
    component NameRow: RowLayout {
        id: nameRow
        spacing: Theme.s2
        TitleLabel { id: rowTitle }
        NameLabel {
            id: rowName
            Layout.fillWidth: true
            Layout.maximumWidth: Math.ceil(implicitWidth)
        }
        FlairImage { id: rowFlair }
        DetailLabel {
            visible: text !== "" && nameRow.width >= Math.ceil(implicitWidth) + Math.ceil(rowName.implicitWidth) + 2 * nameRow.spacing   // the filler's too
                     + (rowTitle.visible ? rowTitle.implicitWidth + nameRow.spacing : 0)
                     + (rowFlair.visible ? 16 + nameRow.spacing : 0)
        }
        Item { Layout.fillWidth: true }
    }
    // Stacked in the column: the name in up to two lines, the detail under it (BL-64).
    component NameColumn: ColumnLayout {
        spacing: 0
        RowLayout {
            spacing: Theme.s2
            Layout.fillWidth: true
            TitleLabel { Layout.alignment: Qt.AlignTop }
            NameLabel {
                wrapMode: Text.Wrap
                maximumLineCount: 2
                Layout.fillWidth: true
                Layout.maximumWidth: Math.ceil(implicitWidth)
            }
            FlairImage { Layout.alignment: Qt.AlignTop }
            Item { Layout.fillWidth: true }
        }
        DetailLabel {
            wrapMode: Text.Wrap
            maximumLineCount: 2
            Layout.fillWidth: true
        }
    }

    // The clock, as on Lichess: lit while it runs, red when low. At least as wide as 00:00.0, so it
    // doesn't jump at 10 s.
    component Clock: Rectangle {
        property font font: Theme.subtitle
        readonly property real neededWidth: Math.max(clockMetrics.width, clockLabel.implicitWidth) + 2 * Theme.s2
        visible: card.clockText !== ""
        radius: Theme.radiusAvatar
        color: card.clockLow ? Theme.criticalBg : card.clockRunning ? Theme.selectedBg : "transparent"
        border.color: !card.clockRunning ? "transparent" : card.clockLow ? Theme.critical : Theme.accent

        TextMetrics {
            id: clockMetrics
            font: clockLabel.font
            text: "00:00.0"
        }
        Label {
            id: clockLabel
            anchors.centerIn: parent
            text: card.clockText
            color: card.clockLow ? Theme.critical : Theme.textPrimary
            font.pixelSize: parent.font.pixelSize
            font.weight: parent.font.weight
            font.features: { "tnum": 1 }
        }
    }

    // In a Loader, which takes the column's width (and the clock's 48 px height).
    component StackedClock: Clock {
        font: Theme.title
    }
    component StackedPieces: CapturedStrip {
        pieces: card.pieces
        advantage: card.advantage
        pieceSize: 18
        wrapWidth: width
    }
    Component { id: stackedPieces; StackedPieces {} }
    Component { id: stackedFirstMove; FirstMove { wrapMode: Text.WordWrap } }

    // Only the layout in use is built (its avatar, clock and captured pieces), and in the stacked one
    // only the clock and pieces slots that `clockFirst` uses.

    // ── In a row above or below the board ──
    Loader {
        active: !card.stacked
        anchors {
            fill: parent
            leftMargin: Theme.s3; rightMargin: Theme.s3
        }
        sourceComponent: RowLayout {
            spacing: Theme.s3

            Avatar {
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                NameRow { Layout.fillWidth: true }

                CapturedStrip {
                    visible: card.firstMoveSeconds < 0
                    pieces: card.pieces
                    advantage: card.advantage
                    pieceSize: 18
                    Layout.preferredHeight: 18
                }
                FirstMove {
                    visible: card.firstMoveSeconds >= 0
                    Layout.preferredHeight: Math.max(18, implicitHeight)   // the urgent (bold) font may be taller
                    Layout.fillWidth: true
                }
            }

            // The name gives way on a narrow card.
            Clock {
                id: rowClock
                Layout.preferredHeight: 40
                Layout.minimumWidth: rowClock.neededWidth
                Layout.preferredWidth: Layout.minimumWidth
            }
        }
    }

    // ── Stacked in the player column (BL-13): clock, name, pieces; mirrored for the bottom card ──
    Loader {
        id: stackedLoader
        active: card.stacked
        anchors {
            left: parent.left; right: parent.right; top: parent.top
            margins: Theme.s3
        }
        sourceComponent: ColumnLayout {
            spacing: Theme.s2

            Loader {
                active: card.clockFirst && card.clockText !== ""
                visible: active
                Layout.fillWidth: true
                Layout.preferredHeight: 48
                sourceComponent: StackedClock {}
            }
            Loader {
                active: !card.clockFirst
                visible: active
                Layout.fillWidth: true
                sourceComponent: card.firstMoveSeconds >= 0 ? stackedFirstMove : stackedPieces
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s3
                Avatar {
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                }
                NameColumn { Layout.fillWidth: true }
            }
            Loader {
                active: card.clockFirst
                visible: active
                Layout.fillWidth: true
                sourceComponent: card.firstMoveSeconds >= 0 ? stackedFirstMove : stackedPieces
            }
            Loader {
                active: !card.clockFirst && card.clockText !== ""
                visible: active
                Layout.fillWidth: true
                Layout.preferredHeight: 48
                sourceComponent: StackedClock {}
            }
        }
    }
}
