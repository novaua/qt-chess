import QtQuick
import QtQuick.Controls
import ChessPlusPlus
import "games.js" as Games

// LI-15: a finished game of the player's on the online server (a row of RecentGames.games) as a GameCard: Open
// replays it here (ChessConnector.openRecentGame), or its page opens for a variant Chess++ doesn't play. Its
// menu, as a kept online game's: Open on <its host>, Open the analysis there, Copy link.
GameCard {
    id: card

    property var game

    objectName: "recentGame_" + game.id
    fen: game.fen
    flipped: !game.playerPlaysWhite
    title: Games.title(game)
    waitingText: Games.resultWithRating(game)
    // details() says Chess960 itself; another variant's name goes first.
    details: (game.variantName !== "" && !game.chess960 ? game.variantName + " · " : "") + Games.details(game)
    details2: Games.dayAndMoves(game)
    actionText: game.canOpen ? "Open" : "Open on " + game.gameHost
    actionIcon: game.canOpen ? "folder-open" : "link"
    actionTip: game.canOpen ? "" : "Chess++ doesn't play this variant yet"
    hasMenu: true
    onMenuRequested: gameMenu.popup(card, Theme.s3, card.height - Theme.s3)
    onActivated: {
        if (game.canOpen)
            ChessConnector.openRecentGame(game.id)
        else
            Qt.openUrlExternally(game.gameUrl)
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (eventPoint) => gameMenu.popup(card, eventPoint.position)
    }
    AppMenu {
        id: gameMenu
        objectName: "gameMenu"
        MenuItem {
            objectName: "gameMenuOpen"
            text: "Open on " + card.game.gameHost
            icon.source: Theme.icon("link")
            onTriggered: Qt.openUrlExternally(card.game.gameUrl)
        }
        MenuItem {
            objectName: "gameMenuAnalysis"
            visible: Online.client(card.game.server)?.server.traits.analysisPage ?? false
            height: visible ? implicitHeight : 0
            text: "Open the analysis on " + card.game.gameHost
            icon.source: Theme.icon("analyse")
            onTriggered: Qt.openUrlExternally(card.game.gameUrl + "/analysis")
        }
        MenuItem {
            objectName: "gameMenuCopyLink"
            text: "Copy link"
            icon.source: Theme.icon("copy")
            onTriggered: AppInfo.copyToClipboard(card.game.gameUrl, "Link copied")
        }
    }
}
