import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus
import "games.js" as Games

// New game for two players on this computer: the opponent (another profile or a Guest), the player's side, then
// the variant (LI-01A) and the clock folded into one line (GameRules).
// Play from here (BL-19): openFrom() starts it from a position of a kept game, whose start it keeps (no Variant row).
AppDialog {
    id: dialog

    property var from: ({})           // Play from here: ChessConnector.PlayFromHere; {} = a new game
    readonly property bool _fromHere: from.gameId !== undefined

    // A new game. chess960: the variant to offer (the result card's New game: the game's own); else the
    // last one chosen.
    function openNew(chess960) {
        from = ({})
        rules.variant.choose(chess960 ?? AppSettings.chess960)
        open()
    }
    // From the position `position` (PlayFromHere): the player takes the side to move.
    function openFrom(position) {
        from = position
        open()
    }

    // Guest first, then every profile except the player's own.
    readonly property var _opponents: [{ id: "", name: "Guest", avatarUrl: "" }].concat(
        UserManager.users.filter(u => u.id !== UserManager.activeUserId))

    title: _fromHere ? "Play from here, two players" : "Two players"
    width: 420
    height: Math.min(implicitHeight, (parent?.height ?? 0) - 2 * Theme.s3)

    onAboutToShow: {
        body.contentItem.contentY = 0
        rules.fold()
        opponents.selected = ""   // Guest
        // A new game: the side chosen here last time, not the last game's (a rematch may have swapped that, #193).
        side.checkedIndex = _fromHere ? (from.whiteToMove ? 0 : 1)
                          : AppSettings.twoPlayerSide >= 0 ? AppSettings.twoPlayerSide : ChessConnector.PlayerPlaysWhite ? 0 : 1
        rules.clock.restore()
    }
    onClosed: from = ({})   // the next open() is a new game
    onAccepted: {
        rules.clock.remember()
        if (_fromHere) {
            ChessConnector.startLocalGameFrom(from.gameId, from.ply, side.checkedIndex === 0, opponents.selected, rules.clock.limitSec, rules.clock.incSec)
        } else {
            rules.variant.remember()
            AppSettings.twoPlayerSide = side.checkedIndex
            ChessConnector.startLocalGame(side.checkedIndex === 0, opponents.selected, rules.clock.limitSec, rules.clock.incSec,
                                          rules.variant.startPosition)
        }
    }

    // Many profiles: the opponents wrap and the dialog would outgrow a small window, so this scrolls.
    ScrollView {
        id: body
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: body.availableWidth
            spacing: Theme.s2

            Label {
                objectName: "fromHereText"
                visible: dialog._fromHere
                text: dialog._fromHere ? Games.fromHereText(dialog.from) : ""
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.s2
            }
            Label { text: "Opponent"; color: Theme.textSecondary; font: Theme.caption }
            OpponentTiles {
                id: opponents
                opponents: dialog._opponents
                onConfirmed: dialog.accept()
                Layout.fillWidth: true
            }

            Label { text: "You play"; color: Theme.textSecondary; font: Theme.caption; Layout.topMargin: Theme.s2 }
            ChoiceRow {
                id: side
                objectName: "twoPlayerSide"
                options: [{ label: "White" }, { label: "Black" }]
            }

            GameRules {
                id: rules
                objectName: "playersRules"
                flick: body.contentItem
                hasVariant: !dialog._fromHere
                Layout.fillWidth: true
                Layout.topMargin: Theme.s3
            }
        }
    }

    footer: DialogButtonBox {
        defaultButton: primaryButton // highlighted (the box sets it, Qt 6.11+)
        Button {
            id: primaryButton
            objectName: "startGameButton"
            text: "Start game"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: "Cancel"
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
