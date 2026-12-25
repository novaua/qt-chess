import QtQuick
import QtQuick.Controls
import ChessPlusPlus
import "lichess.js" as Lichess

// An unfinished online game (a row of Online.current.ongoingGames, or of Online.ongoingGames with its
// `server`, LI-21) as a GameCard: Continue rejoins it on its server (ChessConnector.continueOnlineGame), or
// its server's page (lichess.org) opens a game the Board API can't play here. On the Online page and in the
// Continue list (BL-17). A right click on it opens a menu (LI-10): Continue, Open on <its host>, Copy link.
GameCard {
    id: card

    property var game
    readonly property string serverId: game?.server ?? ""   // "": the current server's row
    readonly property var server: (serverId !== "" ? Online.client(serverId)?.server : Online.current?.server) ?? null
    readonly property string url: server ? server.gameUrl(game?.gameId ?? "", "") : ""
    property bool serverLabel: false   // "Lichess · " before the details, beside other kinds of games

    fen: game.fen
    flipped: game.color === "black"
    lastMove: game.lastMove
    title: Lichess.gameTitle(game)
    playerToMove: game.isMyTurn
    details: (serverLabel ? (server?.name ?? "") + " · " : "") + Lichess.gameDetails(game)
    playable: game.canPlayHere
    actionText: playable ? "Continue" : "Open on " + (server?.webHost ?? "")
    actionIcon: playable ? "play" : "link"
    actionTip: playable ? "" : "This kind of game can't be played in Chess++ yet"
    busy: ChessConnector.StartingOnlineGame
    starting: ChessConnector.StartingGameId === game.gameId && (serverId === "" || serverId === (Online.current?.server.id ?? ""))
    objectName: "ongoingGame_" + (game?.gameId ?? "")
    hasMenu: true
    sideInDetails: false
    onMenuRequested: openMenu()

    onActivated: {
        if (playable)
            ChessConnector.continueOnlineGame(game.gameId, card.serverId)
        else
            Qt.openUrlExternally(card.url)
    }

    // The menu where the card was right-clicked (also on its board and its button: they take only the
    // left button); at the action button for openMenu(): the Menu key or Shift+F10 on it (and the scene).
    function openMenu() { gameMenu.popup(card, Theme.s3, card.height - Theme.s3) }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (eventPoint) => gameMenu.popup(card, eventPoint.position)
    }
    AppMenu {
        id: gameMenu
        objectName: "gameMenu"
        MenuItem {
            objectName: "gameMenuContinue"
            text: "Continue"
            icon.source: Theme.icon("play")
            visible: card.playable
            height: visible ? implicitHeight : 0
            enabled: !card.busy && !card.starting
            onTriggered: card.activated()
        }
        MenuItem {
            objectName: "gameMenuOpen"
            text: "Open on " + (card.server?.webHost ?? "")
            icon.source: Theme.icon("link")
            onTriggered: Qt.openUrlExternally(card.url)
        }
        MenuItem {
            objectName: "gameMenuCopyLink"
            text: "Copy link"
            icon.source: Theme.icon("copy")
            onTriggered: AppInfo.copyToClipboard(card.url, "Link copied")
        }
    }
}
