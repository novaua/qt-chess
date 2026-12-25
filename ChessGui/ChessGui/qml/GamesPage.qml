import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus
import "games.js" as Games

// The games library (BL-19): every local game of the profile, vs the robot or between two players,
// kept from its first move, and every Lichess game finished here (LI-14; its card's menu has the game and its
// analysis on lichess.org, Copy link too). A finished game opens as a replay (Open); an unfinished one
// goes on (Continue); the menu's Delete removes it for good. Pushed over Home (Home's Games card, Ctrl+O); Back
// pops it. A game that opens replaces it by the game page (ChessGame.qml route()). The filters show
// one kind of game and one ending, newest or oldest first (BL-62); Export PGN saves one game as a file (the
// window's file dialog). Only the rows of cards in view are made (BL-61).
Page {
    id: page
    objectName: "library"

    signal backRequested()
    signal exportRequested(string gameId)

    // The page's own dialog is open: the window's shortcuts wait (ChessGame._dialogOpen).
    readonly property bool dialogOpen: deleteConfirm.visible

    // The filter buttons, in their order: which kept games each one shows.
    readonly property var _filters: [
        { label: "All",         shows: g => true },
        { label: "vs Robot",    shows: g => g.kind === "computer" },
        { label: "Two players", shows: g => g.kind === "local" },
        { label: "Online",      shows: g => g.kind === "online" },    // LI-14: finished online games, of every server
        { label: "Unfinished",  shows: g => !g.finished },
    ].concat(_robotsShown ? [{ label: "Robots", shows: g => g.kind === "robots" }] : [])   // BL-52
    // With the setting off too while there are such games, and while it is chosen (the last one deleted).
    readonly property bool _robotsShown: AppSettings.robotGames || filter === 5 || _allGames.some(g => g.kind === "robots")
    property int filter: 0
    readonly property bool _unfinishedOnly: filter === 4
    // How the shown games ended (GameRecord::ending()); "" all of them, the unfinished ones too.
    readonly property var _endings: [
        { label: "Any ending",   ending: "" },
        { label: "Checkmate",    ending: "checkmate" },
        { label: "Out of time",  ending: "time" },
        { label: "Resigned or left", ending: "resignation" },
        { label: "Draw",         ending: "draw" },
    ]
    property int endingFilter: 0
    readonly property string _ending: _unfinishedOnly ? "" : _endings[endingFilter].ending
    property bool oldestFirst: false
    readonly property var _allGames: GameLibrary.games
    readonly property var _games: {
        const shown = _allGames.filter(g => _filters[filter].shows(g) && (_ending === "" || g.ending === _ending))
        return oldestFirst ? shown.reverse() : shown   // the library's order is newest first
    }
    readonly property int _unfinished: GameLibrary.unfinishedCount

    background: Rectangle { color: Theme.windowBg }

    header: CommandBar {
        messageArea: barFill   // the window's short messages show over it
        IconButton {
            objectName: "backButton"
            icon.source: Theme.icon("back")
            tip: "Back (Esc)"
            onClicked: page.backRequested()
        }
        Label {
            id: barFill
            text: "Games"
            font: Theme.bodyStrong
            Layout.fillWidth: true
        }
    }

    // The cards' rows, one entry each: rows are added and removed at the end, so the page stays where it was
    // scrolled when a game goes (a new model would start it at the top again).
    ListModel { id: rows }
    readonly property int _rowCount: Math.ceil(_games.length / list.columns)
    function _syncRows() {
        if (rows.count > page._rowCount)
            rows.remove(page._rowCount, rows.count - page._rowCount)
        while (rows.count < page._rowCount)
            rows.append({})
    }
    on_RowCountChanged: _syncRows()
    Component.onCompleted: _syncRows()

    ListView {
        id: list
        objectName: "gamesList"
        readonly property real contentWide: Math.min(width - 2 * Theme.s5, 960)
        // Cards about 220 wide (a board big enough to read), up to four in a row.
        readonly property int columns: Math.max(1, Math.min(4, Math.floor((contentWide + Theme.s3) / (220 + Theme.s3))))
        readonly property real cardWidth: (contentWide - (columns - 1) * Theme.s3) / columns
        anchors.fill: parent
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: rows
        currentIndex: -1   // no current row: it would be kept made when scrolled away

        header: Item {
            width: list.width
            implicitHeight: headerColumn.implicitHeight + Theme.s5 + Theme.s3
            // It grows when the filters wrap, after the first layout too: the list then keeps its cards where they
            // are, and a page at its top would hide the header's first line.
            property real _heightBefore: 0
            onHeightChanged: {
                if (list.contentY <= 1 - _heightBefore)
                    Qt.callLater(list.positionViewAtBeginning)
                _heightBefore = height
            }

            ColumnLayout {
                id: headerColumn
                width: list.contentWide
                x: (list.width - width) / 2
                y: Theme.s5
                spacing: Theme.s3

                Label {
                    objectName: "gamesSummary"
                    text: page._allGames.length === 0
                          ? "No games yet. Every game you play against the robot or with another player at this computer is kept here from its first move, and every online game you finish here."
                          : page._allGames.length + (page._allGames.length === 1 ? " game" : " games")
                            + (page._unfinished === 0 ? "" : " · " + page._unfinished + " unfinished")
                            + " · the last " + GameLibrary.keepCount + " finished games are kept"
                            + (page._allGames.some(g => g.kind === "robots")
                               ? ", and the last " + GameLibrary.robotsKeepCount + " between robots" : "")
                    color: Theme.textSecondary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                Flow {
                    visible: page._allGames.length > 0
                    spacing: Theme.s3
                    Layout.fillWidth: true

                    ChoiceRow {
                        objectName: "gamesFilter"
                        // Six of them don't fit the narrowest window at the style's width.
                        buttonWidth: page._robotsShown && list.contentWide < 640
                                     ? Math.floor((list.contentWide - (options.length - 1) * spacing) / options.length) : 0
                        options: page._filters
                        checkedIndex: page.filter
                        onCheckedIndexChanged: page.filter = checkedIndex
                    }
                    Row {   // they go to a line of their own together
                        spacing: Theme.s3
                        AppComboBox {
                            objectName: "gamesEnding"
                            width: 170
                            enabled: !page._unfinishedOnly   // those haven't ended
                            model: page._endings
                            textRole: "label"
                            currentIndex: page.endingFilter
                            onActivated: index => page.endingFilter = index
                            Accessible.name: "How the game ended"
                        }
                        AppComboBox {
                            objectName: "gamesOrder"
                            width: 150
                            model: ["Newest first", "Oldest first"]
                            currentIndex: page.oldestFirst ? 1 : 0
                            onActivated: index => page.oldestFirst = index === 1
                            Accessible.name: "Order"
                        }
                    }
                }

                Label {
                    objectName: "gamesFilterEmpty"
                    visible: page._allGames.length > 0 && page._games.length === 0
                    text: page._ending !== "" ? "No games here with this ending."
                          : ["", "No games against the robot.", "No two-player games.",
                             "No online games yet. An online game you finish here is kept.", "No unfinished games.",
                             "No robot vs robot games."][page.filter]
                    color: Theme.textSecondary
                    Layout.fillWidth: true
                }
            }
        }

        delegate: Item {
            id: row
            required property int index
            readonly property int first: index * list.columns
            width: list.width
            implicitHeight: cards.implicitHeight + (index === list.count - 1 ? Theme.s5 : Theme.s3)

            Row {
                id: cards
                x: (list.width - list.contentWide) / 2
                spacing: Theme.s3

                Repeater {
                    model: page._games.slice(row.first, row.first + list.columns)
                    delegate: GameCard {
                        id: card
                        required property var modelData
                        required property int index
                        objectName: "gameCard_" + (row.first + index)
                        width: list.cardWidth
                        fen: modelData.fen
                        flipped: !modelData.playerPlaysWhite
                        lastMove: modelData.lastMove
                        watched: modelData.kind === "robots"
                        title: Games.title(modelData)
                        playerToMove: !modelData.finished && modelData.kind === "computer" && modelData.playerToMove
                        waitingText: modelData.finished ? Games.resultWithRating(modelData) : Games.turnWord(modelData)
                        details: Games.details(modelData)
                        details2: Games.dayAndMoves(modelData)
                        actionText: modelData.finished ? "Open" : "Continue"
                        actionIcon: modelData.finished ? "folder-open" : "play"
                        onActivated: {
                            if (modelData.finished) ChessConnector.openGame(modelData.id)
                            else                    ChessConnector.continueGame(modelData.id)
                        }

                        // Its menu: its "…" button, a right click, or the Menu key on its button.
                        hasMenu: true
                        onMenuRequested: gameMenu.show(card, Theme.s3, height - Theme.s3)
                        TapHandler {
                            acceptedButtons: Qt.RightButton
                            onTapped: (eventPoint) => gameMenu.show(card, eventPoint.position.x, eventPoint.position.y)
                        }
                    }
                }
            }
        }
    }

    // A game's menu: an online one's page and analysis on its server and its link (LI-14, as OngoingGameCard's),
    // Export PGN, Delete. One for all cards (BL-61).
    AppMenu {
        id: gameMenu
        objectName: "gameMenu"
        property var game: ({})
        readonly property bool online: game.kind === "online"
        function show(card, x, y) {
            game = card.modelData
            popup(card, x, y)
        }
        MenuItem {
            objectName: "gameMenuOpen"
            visible: gameMenu.online
            height: visible ? implicitHeight : 0
            text: "Open on " + (gameMenu.game.gameHost ?? "")
            icon.source: Theme.icon("link")
            onTriggered: Qt.openUrlExternally(gameMenu.game.gameUrl)
        }
        MenuItem {
            objectName: "gameMenuAnalysis"
            // where its server has the page (its traits); unknown without its plugin
            visible: gameMenu.online && (Online.client(gameMenu.game.server ?? "")?.server.traits.analysisPage ?? false)
            height: visible ? implicitHeight : 0
            text: "Open the analysis on " + (gameMenu.game.gameHost ?? "")
            icon.source: Theme.icon("analyse")
            onTriggered: Qt.openUrlExternally(gameMenu.game.gameUrl + "/analysis")
        }
        MenuItem {
            objectName: "gameMenuCopyLink"
            visible: gameMenu.online
            height: visible ? implicitHeight : 0
            text: "Copy link"
            icon.source: Theme.icon("copy")
            onTriggered: AppInfo.copyToClipboard(gameMenu.game.gameUrl, "Link copied")
        }
        MenuSeparator {
            visible: gameMenu.online
            height: visible ? implicitHeight : 0
        }
        MenuItem {
            objectName: "gameMenuExport"
            text: "Export PGN…"
            icon.source: Theme.icon("export")
            onTriggered: page.exportRequested(gameMenu.game.id)
        }
        MenuItem {
            objectName: "gameMenuDelete"
            text: "Delete…"
            icon.source: Theme.icon("delete")
            onTriggered: {
                deleteConfirm.gameId = gameMenu.game.id
                deleteConfirm.gameTitle = (gameMenu.game.kind === "robots" ? "" : "vs ") + Games.title(gameMenu.game)
                deleteConfirm.open()
            }
        }
    }

    ConfirmDialog {
        id: deleteConfirm
        objectName: "deleteGameConfirm"
        property string gameId
        property string gameTitle
        title: "Delete this game?"
        text: "The game " + (gameTitle !== "" ? gameTitle + " " : "") + "and its moves are removed for good."
        acceptText: "Delete"
        onAccepted: GameLibrary.remove(gameId)
    }
}
