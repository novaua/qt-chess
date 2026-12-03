import QtQuick
import QtQuick.Controls
import ChessPlusPlus

Rectangle {
    id: chessBoard

    property int angle:0;
    rotation:angle;
    color: "transparent"
    readonly property bool turning: chessBoardRotation.running // turning to the other side (pieces turn with it)

    // The squares, in the board's own coordinates: a1 at the bottom left, h8 at the top right.
    // For Black the whole board turns (`rotation`); pieces, dots and labels turn back to stay upright.
    readonly property real squaresSize: Theme.boardSquares * Math.min(width, height)
    readonly property real squareSize: squaresSize / 8
    function squareX(square) { return (square % 8) * squareSize }
    function squareY(square) { return (7 - Math.floor(square / 8)) * squareSize }
    // The square at a point of the squares area (chessBoxes), or -1 outside it.
    function squareAt(x, y) {
        const file = Math.floor(x / squareSize)
        const row = Math.floor(y / squareSize)
        return (file < 0 || file > 7 || row < 0 || row > 7) ? -1 : (7 - row) * 8 + file
    }

    // The piece being dragged (ChessFigures' DragHandler sets it; the drag scene too): its square, its
    // key ("N"), and the pointer in the squares' coordinates. -1: no drag. Esc cancels it.
    property int dragFrom: -1
    property string dragPiece: ""
    property point dragPoint
    property bool dragCancelled: false
    readonly property bool dragging: dragFrom >= 0
    readonly property int dropSquare: dragging ? squareAt(dragPoint.x, dragPoint.y) : -1
    function endDrag() { dragFrom = -1; dragPiece = "" }

    // LI-28: the pieces on these squares wiggle once (ChessFigures); wiggleRun counts the calls, so the same
    // squares again wiggle again.
    property var wiggleSquares: []
    property int wiggleRun: 0
    function wiggle(squares) {
        wiggleSquares = squares
        wiggleRun++
    }

    Shortcut {
        sequence: "Escape"
        enabled: chessBoard.dragging
        onActivated: chessBoard.dragCancelled = true
    }

    Behavior on rotation {
        id:chessBoardBehavior
        enabled: !Theme.reduceMotion
        NumberAnimation {
            id: chessBoardRotation
            easing {
                type: Easing.InElastic
                amplitude: 1.0
                period: 40
            }
        }
    }

    // The layers: squares, pieces, coordinates, move dots, the dragged piece. Made once the page's layout
    // has settled (BL-11, LayoutGate): made with the board, every square, piece and label moved again with
    // each size the page passed through while it was built (200 px, then the real one), a quarter of the
    // game page's time to build.
    LayoutGate { id: layoutGate }
    Loader {
        id: layers
        anchors.fill: parent
        active: layoutGate.open
        sourceComponent: Item {
            id: boardLayers
            // The move marks' state, read once per change for both NavigationLayers (BL-11).
            readonly property var moveTargets: ChessConnector.PossibleMoves
            readonly property var captureTargets: ChessConnector.CaptureSquares
            readonly property bool premoveTargets: ChessConnector.PremoveDots

            ChessBoxes{
                id: chessBoxes
                anchors.centerIn: parent
            }

            // BL-21: the capture targets' corners, under the pieces (the dots: over them, below)
            NavigationLayer {
                objectName: "captureLayer"
                kind: "captures"
                moves: boardLayers.moveTargets
                captures: boardLayers.captureTargets
                premove: boardLayers.premoveTargets
                anchors.fill: chessBoxes
            }

            ChessFigures{
                id:chessPiecesGrid
                objectName:"chessPiecesGrid"
                anchors.fill: chessBoxes

                // A click on a square: select a piece (its moves show as dots), or play the selected
                // piece's move to it.
                TapHandler {
                    onTapped: (eventPoint) => {
                        const square = chessBoard.squareAt(eventPoint.position.x, eventPoint.position.y)
                        if (square >= 0)
                            ChessConnector.figureSelected(square)
                    }
                }
                // A right click cancels a premove, as on Lichess.
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: ChessConnector.cancelPremove()
                }
            }

            // The analysis's arrows of a judged move (the move played, the engine's best), over the pieces.
            MoveArrows {
                anchors.fill: chessBoxes
            }

            // The files and ranks around the squares (the default), or on them (Settings → Board coordinates):
            // only the shown set is made.
            Loader {   // over the squares; the labels go outside its edges
                anchors.fill: chessBoxes
                active: !AppSettings.coordinatesInside
                sourceComponent: Item {
                    // The labels' size: the biggest that fits a label's box (a quarter of a square high), found
                    // once here instead of by each of the 32 (Text.Fit tries sizes; BL-11).
                    Text {
                        id: labelFit
                        visible: false
                        width: chessBoard.squareSize
                        height: width / 4
                        text: "A"
                        fontSizeMode: Text.Fit
                        minimumPixelSize: 2
                        font.pixelSize: 50
                    }

                    MarkerColumn {
                        id:markerColumnLeft
                        pixelSize: labelFit.fontInfo.pixelSize
                        anchors.top: parent.top
                        anchors.topMargin: 0
                        anchors.right: parent.left
                        anchors.rightMargin: 0
                    }

                    MarkerColumn {
                        id:markerColumnRight
                        pixelSize: labelFit.fontInfo.pixelSize
                        anchors.top: parent.top
                        anchors.topMargin: 0
                        anchors.left: parent.right
                        anchors.rightMargin: 0
                    }

                    MarkerRow {
                        id:markerRowTop
                        pixelSize: labelFit.fontInfo.pixelSize
                        antialiasing: true
                        anchors.bottom:  parent.top
                        anchors.bottomMargin: 0
                        anchors.left:  parent.left
                        anchors.leftMargin: 0
                    }

                    MarkerRow {
                        id:markerRowBottom
                        pixelSize: labelFit.fontInfo.pixelSize
                        antialiasing: true
                        anchors.top:  parent.bottom
                        anchors.bottomMargin: 0
                        anchors.left:  parent.left
                        anchors.leftMargin: 0
                    }
                }
            }

            // Coordinates on the squares (Settings → Board coordinates): the files along the bottom rank and
            // the ranks along the left file, as the player sees the board. Laid out in the board's own
            // coordinates (a1 bottom left), so when it is turned for Black they go to rank 8 and the h-file,
            // and each label turns back upright.
            Loader {
                anchors.fill: chessBoxes
                active: AppSettings.coordinatesInside
                sourceComponent: Item {
                    id: insideCoordinates
                    readonly property bool turned: (chessBoard.angle % 360) !== 0
                    readonly property real square: width / 8

                    component Coordinate: Item {
                        id: coordinate
                        property int rank    // 0 = rank 1
                        property int file    // 0 = a-file
                        property alias text: label.text
                        property bool alignRight   // seen from the player: bottom right (files) or top left (ranks)
                        x: file * insideCoordinates.square
                        y: (7 - rank) * insideCoordinates.square
                        width: insideCoordinates.square
                        height: width
                        rotation: insideCoordinates.turned ? 180 : 0
                        Text {
                            id: label
                            anchors {
                                margins: coordinate.width * 0.05
                                right: coordinate.alignRight ? parent.right : undefined
                                bottom: coordinate.alignRight ? parent.bottom : undefined
                                left: coordinate.alignRight ? undefined : parent.left
                                top: coordinate.alignRight ? undefined : parent.top
                            }
                            font.pixelSize: Math.max(8, coordinate.width * 0.2)
                            font.weight: Font.DemiBold
                            // The colour of the other squares: a1 (rank + file even) is dark.
                            color: (coordinate.rank + coordinate.file) % 2 === 0 ? Theme.squareLight : Theme.squareDark
                        }
                    }

                    Repeater {
                        model: 8
                        Coordinate {
                            required property int index
                            rank: insideCoordinates.turned ? 7 : 0
                            file: index
                            text: "abcdefgh"[index]
                            alignRight: true
                        }
                    }
                    Repeater {
                        model: 8
                        Coordinate {
                            required property int index
                            rank: index
                            file: insideCoordinates.turned ? 7 : 0
                            text: index + 1
                            alignRight: false
                        }
                    }
                }
            }

            NavigationLayer{
                id:navigationLayerGrid
                objectName:"navigationLayerGrid"
                moves: boardLayers.moveTargets
                captures: boardLayers.captureTargets
                premove: boardLayers.premoveTargets
                anchors.fill: chessBoxes
            }

            // The dragged piece under the pointer; its own square shows it faded. During a drag in the
            // window's overlay, over the rest of the window: dragged off the board, it stays over the player
            // cards, the moves panel and the command bar (the BL-04 hand test); below a dialog (z), should
            // one open meanwhile. Only during a drag: an overlay with a child item stays visible. The
            // overlay doesn't turn with the board, so the piece is upright as it is.
            Image {
                id: draggedPiece
                parent: chessBoard.dragFrom >= 0 && chessBoard.Overlay.overlay ? chessBoard.Overlay.overlay : chessBoxes
                z: -1
                // The pointer, from the squares' coordinates (dragPoint) to its parent's: when it moves, and
                // on each frame of the drag, as the board may turn (F) or the page's layout move it meanwhile
                // (a mapping is no binding dependency).
                property point center
                function remap() {
                    if (chessBoard.dragFrom >= 0)
                        center = chessBoxes.mapToItem(parent, chessBoard.dragPoint.x, chessBoard.dragPoint.y)
                }
                onParentChanged: remap()
                Connections {
                    target: chessBoard
                    function onDragPointChanged() { draggedPiece.remap() }
                    function onDragFromChanged()  { draggedPiece.remap() }
                }
                FrameAnimation {
                    running: chessBoard.dragging
                    onTriggered: draggedPiece.remap()
                }
                visible: chessBoard.dragging
                x: center.x - width / 2
                y: center.y - height / 2
                width: chessBoard.squareSize
                height: width
                scale: 1.1   // lifted
                rotation: parent === chessBoxes ? chessBoard.angle : 0
                sourceSize: Qt.size(width * scale, height * scale)   // as the board's pieces (BL-45)
                fillMode: Image.PreserveAspectFit
                source: chessBoard.dragPiece ? Theme.piece(chessBoard.dragPiece) : ""
            }
        }
    }

    // Messages (check, saved, …) are InfoBars in ChessGame.qml, not overlays on the board.
    Connections {
        target: ChessConnector
        function onPawnPromotionNotify(index, side) { showPawnPromotionOptions(index, side) }
        function onPawnPromotionCancelled() {
            loader.opacity = 0
            loader.source = ""
        }
    }

    Loader{
        id:loader
        anchors.centerIn: parent
        opacity: 0
        width: parent.height<parent.width?0.5*parent.height:0.5*parent.width
        height:   0.4*width
        // Cancel the board's rotation (180° when playing Black) so the dialog stays upright.
        rotation: -chessBoard.angle

        property int index;
        property int side;

        Behavior on opacity  {
            NumberAnimation {
                easing {
                    type: Easing.InCirc
                    amplitude: 6.0
                    period: 30
                }
            }
        }
    }

    function showPawnPromotionOptions(index, side)
    {
        loader.index=index
        loader.side=side
        loader.source="PawnPromotionOptions.qml";
        loader.opacity=0.8
    }
}
