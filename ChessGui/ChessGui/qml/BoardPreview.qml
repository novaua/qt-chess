import QtQuick
import ChessPlusPlus

// A small, still board drawn from a FEN, e.g. the position of each unfinished game on the Online
// page (LI-04). The game board's squares, pieces and last-move tint; from the player's side
// (flipped: Black at the bottom). Not interactive: put a MouseArea over it.
Item {
    id: preview

    property string fen          // only the piece placement is used
    property bool   flipped: false
    property string lastMove     // UCI, e.g. "e2e4": both squares tinted

    implicitWidth: 160
    implicitHeight: width

    // The pieces on the board: { square, piece }, square 0 = a1 … 63 = h8 (the board's own order), piece "N", "n".
    readonly property var _pieces: {
        const pieces = []
        const ranks = (preview.fen || "").split(" ")[0].split("/")
        for (let r = 0; r < Math.min(ranks.length, 8); ++r) {
            let file = 0
            for (const ch of ranks[r]) {
                if (ch >= "1" && ch <= "8") {
                    file += Number(ch)
                } else {
                    if (file < 8)
                        pieces.push({ square: (7 - r) * 8 + file, piece: ch })
                    ++file
                }
            }
        }
        return pieces
    }
    function _square(name) {   // "e4" → 28
        return name.length === 2 ? (name.charCodeAt(1) - 49) * 8 + (name.charCodeAt(0) - 97) : -1
    }
    readonly property var _lastMoveSquares: lastMove.length >= 4
        ? [_square(lastMove.substring(0, 2)), _square(lastMove.substring(2, 4))] : []

    // One item for the light squares, one per dark square, marked square and piece: a page shows many of these
    // boards, and an item for each part of all 64 squares was most of its cost (BL-61).
    Rectangle {
        id: grid
        readonly property real squareSize: Math.floor(Math.min(preview.width, preview.height) / 8)
        // Where a square is drawn: from White's side a1 is at the bottom left, flipped at the top right.
        function squareX(square) { return (preview.flipped ? 7 - square % 8 : square % 8) * squareSize }
        function squareY(square) { return (preview.flipped ? Math.floor(square / 8) : 7 - Math.floor(square / 8)) * squareSize }
        anchors.centerIn: parent
        width: 8 * squareSize; height: width
        color: Theme.squareLight

        Repeater {
            model: 32   // the dark squares: a1 is one, and they look the same from both sides
            delegate: Rectangle {
                required property int index
                readonly property int row: Math.floor(index / 4)   // from the top
                x: (index % 4 * 2 + (row + 1) % 2) * grid.squareSize
                y: row * grid.squareSize
                width: grid.squareSize; height: grid.squareSize
                color: Theme.squareDark
            }
        }
        Repeater {
            model: preview._lastMoveSquares
            delegate: Rectangle {
                required property int modelData
                visible: modelData >= 0
                x: grid.squareX(modelData)
                y: grid.squareY(modelData)
                width: grid.squareSize; height: grid.squareSize
                color: Theme.lastMove
            }
        }
        Repeater {
            model: preview._pieces
            delegate: Image {
                required property var modelData
                x: grid.squareX(modelData.square) + 1
                y: grid.squareY(modelData.square) + 1
                width: grid.squareSize - 2; height: width
                source: Theme.piece(modelData.piece)
                sourceSize.width: width; sourceSize.height: height
                fillMode: Image.PreserveAspectFit
                smooth: true
            }
        }
    }
}
