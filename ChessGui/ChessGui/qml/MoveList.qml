import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import ChessPlusPlus

// The moves in two columns (White, Black) after a move-number column. Pieces are small images in
// their own colour with a glow of the other one; pawn moves and castling are text only. Click a move to see that position; the position on the
// board is highlighted.
ListView {
    id: list

    readonly property int shownPly: ChessConnector.ShownPly
    readonly property int numberWidth: 40
    readonly property real cellWidth: (width - numberWidth - Theme.s2) / 2

    function _showCurrent() {
        if (shownPly > 0) positionViewAtIndex((shownPly - 1) >> 1, ListView.Contain)
        else              positionViewAtBeginning()
    }

    clip: true
    model: ChessConnector.MoveHistory
    boundsBehavior: Flickable.StopAtBounds
    onShownPlyChanged: Qt.callLater(_showCurrent)
    onCountChanged:    Qt.callLater(_showCurrent)
    onHeightChanged:   Qt.callLater(_showCurrent)   // the result's card comes above it after the last move

    ScrollBar.vertical: ScrollBar {}

    Label {
        anchors.centerIn: parent
        visible: list.count === 0
        text: "No moves yet"
        font: Theme.body
        color: Theme.textSecondary
    }

    // One move: piece image and SAN; a click shows the position after it.
    component MoveCell: AbstractButton {
        id: cell
        property int    moveNumber
        property int    ply
        property string piece
        property string san
        property string mark   // the analysis's "?!", "?", "??" (BL-19 step 7)

        readonly property bool current: ply === list.shownPly

        objectName: ply > 0 ? "ply" + ply : ""   // the UI tests: "ply1" is White's first move

        width: list.cellWidth
        height: 28
        hoverEnabled: true
        focusPolicy: Qt.NoFocus   // ←/→ stay with the window's review shortcuts
        Accessible.name: moveNumber + (ply % 2 === 1 ? ". " : "… ") + piece.toUpperCase() + san
                         + (mark === "??" ? ", blunder" : mark === "?" ? ", mistake" : mark === "?!" ? ", inaccuracy" : "")

        background: Rectangle {
            radius: 4
            color: cell.current ? Theme.selectedBg
                 : cell.hovered ? Theme.cardBgHover
                 : "transparent"
            // High contrast has no selected fill: the accent border marks the move (and a hovered one).
            border.width: Theme.highContrast && (cell.current || cell.hovered) ? (cell.current ? 2 : 1) : 0
            border.color: Theme.accent
        }
        contentItem: Row {
            leftPadding: Theme.s1
            spacing: 1
            // The piece in its own colour, so White's and Black's moves differ at a glance. A glow of
            // the other colour keeps it visible on a light or a dark panel: black glows white,
            // white glows black. The software renderer (-platform offscreen) has no shader effects: there
            // the piece is plain (with the effect it wasn't drawn at all).
            Image {
                visible: cell.piece !== ""
                anchors.verticalCenter: parent.verticalCenter
                width: 18; height: 18
                source: cell.piece === "" ? "" : Theme.piece(cell.piece)
                fillMode: Image.PreserveAspectFit
                sourceSize: Qt.size(36, 36)
                layer.enabled: visible && GraphicsInfo.api !== GraphicsInfo.Software
                layer.effect: MultiEffect {
                    shadowEnabled: true
                    shadowColor: cell.piece === cell.piece.toLowerCase() ? Theme.pieceGlowOnBlack : Theme.pieceGlowOnWhite
                    shadowHorizontalOffset: 0
                    shadowVerticalOffset: 0
                    shadowBlur: 0.3
                    shadowScale: 1.05
                    blurMax: 4
                }
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: cell.san
                font.pixelSize: Theme.body.pixelSize
                font.weight: cell.current ? Font.DemiBold : Font.Normal
                font.features: { "tnum": 1 }
                color: Theme.textPrimary
            }
            Label {
                visible: cell.mark !== ""
                anchors.verticalCenter: parent.verticalCenter
                text: cell.mark
                font.pixelSize: Theme.body.pixelSize
                font.weight: Font.Bold
                color: Theme.markColor(cell.mark)
            }
        }
        onClicked: ChessConnector.reviewTo(ply)
    }

    delegate: Item {
        id: row
        required property int n
        required property int wPly
        required property string wPiece
        required property string wText
        required property int bPly
        required property string bPiece
        required property string bText
        required property string wMark
        required property string bMark

        width: list.width
        height: 30

        Label {
            id: number
            width: list.numberWidth
            height: parent.height
            leftPadding: Theme.s2
            verticalAlignment: Text.AlignVCenter
            text: row.n + "."
            font.pixelSize: Theme.caption.pixelSize
            font.features: { "tnum": 1 }
            color: Theme.textSecondary
        }
        MoveCell {
            anchors.verticalCenter: parent.verticalCenter
            x: list.numberWidth
            moveNumber: row.n
            ply:   row.wPly
            piece: row.wPiece
            san:   row.wText
            mark:  row.wMark
        }
        MoveCell {
            anchors.verticalCenter: parent.verticalCenter
            x: list.numberWidth + list.cellWidth + Theme.s2
            visible: row.bPly > 0
            moveNumber: row.n
            ply:   row.bPly
            piece: row.bPiece
            san:   row.bText
            mark:  row.bMark
        }
    }
}
