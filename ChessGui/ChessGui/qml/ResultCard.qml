import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

// The end of a game: "You won" / "You lost" when one player is at the board, who won and how (with the players'
// names), a rated online game's new rating and its change once the server has told it (LI-20: "Rating 1531 +8", as
// lichess.org), then Rematch and New game (New opponent for a Lichess game from Quick pairing, LI-16).
// In a wide window it is the top of the moves panel (inPanel; Analyse and the review buttons are below it there);
// in a narrow one a card at the bottom of the page, with Review, Analyse and a close button too (BL-64).
Rectangle {
    id: card

    property bool   inPanel: false
    property string resultText          // ChessConnector.ResultText: "Bob wins by checkmate"
    // "won", "lost": the one player at the board; "decided": of two players or two robots; "draw", "aborted"
    property string outcome: "decided"
    property string iconName: "trophy"
    property bool   canRematch: false
    property bool   canAnalyse: false   // BL-19 step 7: a kept game, the engine there
    property bool   canSeekAgain: false // LI-16: New opponent in New game's place
    property bool   seeking: false      // its seek waits: the button says so (Cancel: the command bar's seek icon)
    // LI-20: ChessConnector.PlayerRatingChange, { rating, diff } or {} (none: nothing shown)
    property var    ratingChange: ({})

    readonly property bool hasRatingChange: ratingChange !== undefined && ratingChange.diff !== undefined
    // "+8", "−8" (a minus sign, as lichess.org), "±0"
    readonly property string ratingDiffText: !hasRatingChange ? ""
        : ratingChange.diff > 0 ? "+" + ratingChange.diff
        : ratingChange.diff < 0 ? "−" + (-ratingChange.diff)
        : "±0"

    // "Draw: Bob ran out of time", "Game aborted: Bob didn't move in time": the reason goes under the word.
    readonly property var _parts: /^(Draw|Game aborted): (.*)$/.exec(resultText)
    readonly property string headline: outcome === "won" ? "You won" : outcome === "lost" ? "You lost"
                                     : _parts ? _parts[1] : resultText
    readonly property string detail: outcome === "won" || outcome === "lost" ? resultText : _parts ? _parts[2] : ""
    readonly property real _padding: inPanel ? Theme.s3 : Theme.s4

    signal analyseRequested()
    signal rematchRequested()
    signal newGameRequested()
    signal newOpponentRequested()
    signal reviewRequested()
    signal closeRequested()

    implicitHeight: content.implicitHeight + 2 * _padding
    radius: inPanel ? 0 : Theme.radiusCard
    color: inPanel ? "transparent" : Theme.cardBg
    border.width: inPanel ? 0 : 1
    border.color: Theme.cardStroke

    Accessible.role: inPanel ? Accessible.Grouping : Accessible.Dialog
    Accessible.name: headline + (detail !== "" ? ". " + detail : "")
                     + (hasRatingChange ? ". Rating " + ratingChange.rating + " " + ratingDiffText : "")

    MouseArea { anchors.fill: parent; enabled: !card.inPanel }   // keep clicks off what is under the card

    ColumnLayout {
        id: content
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: card._padding }
        spacing: Theme.s3

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            IconImage {
                objectName: "resultIcon"
                Layout.alignment: Qt.AlignTop
                source: Theme.icon(card.iconName)
                sourceSize.width: 28; sourceSize.height: 28
                color: card.outcome === "won" || card.outcome === "decided" ? Theme.accent : Theme.textSecondary
            }
            // In the panel under each other; on the card in one line, so that it stays low (it covers the board's edge
            // in the smallest window).
            GridLayout {
                Layout.fillWidth: true
                columns: card.inPanel ? 1 : 3
                rowSpacing: 2
                columnSpacing: Theme.s3
                Label {
                    objectName: "resultHeadline"
                    Layout.fillWidth: card.inPanel || card.detail === ""
                    Layout.alignment: Qt.AlignBaseline
                    text: card.headline
                    font: Theme.subtitle
                    wrapMode: Text.Wrap
                }
                Label {
                    objectName: "resultDetail"
                    visible: text !== ""
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignBaseline
                    text: card.detail
                    font: Theme.body
                    color: Theme.textSecondary
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    objectName: "ratingChange"
                    visible: card.hasRatingChange
                    Layout.alignment: Qt.AlignBaseline
                    baselineOffset: ratingLabel.y + ratingLabel.baselineOffset   // a layout has none of its own
                    spacing: Theme.s2
                    Label {
                        id: ratingLabel
                        objectName: "ratingChangeRating"
                        text: card.hasRatingChange ? "Rating " + card.ratingChange.rating : ""
                        font: Theme.body
                        color: Theme.textSecondary
                    }
                    Label {
                        objectName: "ratingChangeDiff"
                        text: card.ratingDiffText
                        font: Theme.bodyStrong
                        color: !card.hasRatingChange || card.ratingChange.diff === 0 ? Theme.textSecondary
                             : card.ratingChange.diff > 0 ? Theme.success : Theme.critical
                    }
                }
            }
            IconButton {
                objectName: "resultCloseButton"
                visible: !card.inPanel
                Layout.alignment: Qt.AlignTop
                dense: true
                icon.source: Theme.icon("close")
                tip: "Close"
                onClicked: card.closeRequested()
            }
        }

        // One row when they fit, else rows of two, or one under the other.
        GridLayout {
            id: buttons
            Layout.fillWidth: true
            readonly property var _shown: [rematchButton, newGameButton, newOpponentButton, reviewButton, analyseButton]
                                          .filter(b => b.visible)
            readonly property real _rowWidth: _shown.reduce((sum, b) => sum + b.implicitWidth + columnSpacing, -columnSpacing)
            columns: _rowWidth <= card.width - 2 * card._padding ? Math.max(1, _shown.length) : _shown.length > 2 ? 2 : 1
            columnSpacing: Theme.s2
            rowSpacing: Theme.s2

            Button {
                id: rematchButton
                objectName: "rematchButton"
                visible: card.canRematch
                text: "Rematch"
                icon.source: Theme.icon("rematch")
                highlighted: true
                Layout.fillWidth: true
                onClicked: card.rematchRequested()
            }
            Button {
                id: newGameButton
                objectName: "newGameButton"
                visible: !card.canSeekAgain
                text: "New game"
                icon.source: Theme.icon("play")
                highlighted: !card.canRematch
                Layout.fillWidth: true
                onClicked: card.newGameRequested()
            }
            BusyButton {
                id: newOpponentButton
                objectName: "newOpponentButton"
                visible: card.canSeekAgain
                idleText: "New opponent"
                idleIcon: Theme.icon("play")
                busy: card.seeking
                busyText: card.inPanel ? "Looking for an opponent…" : "Seeking…"   // short: the card's buttons in one row
                enabled: !card.seeking
                highlighted: !card.canRematch
                Layout.fillWidth: true
                onClicked: card.newOpponentRequested()
            }
            Button {
                id: reviewButton
                objectName: "reviewButton"
                visible: !card.inPanel
                text: "Review"
                icon.source: Theme.icon("first")
                Layout.fillWidth: true
                onClicked: card.reviewRequested()
            }
            Button {
                id: analyseButton
                objectName: "analyseResultButton"
                visible: card.canAnalyse && !card.inPanel
                text: "Analyse"
                icon.source: Theme.icon("analyse")
                Layout.fillWidth: true
                onClicked: card.analyseRequested()
            }
        }
    }
}
