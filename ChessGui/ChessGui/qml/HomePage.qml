import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus
import "games.js" as Games

// Home: who is playing (account menu), Continue, and the ways to start a game. Each card opens a
// setup dialog or starts right away; ChessGame.qml owns the dialogs and answers the signals.
Page {
    id: page
    objectName: "home"

    signal computerGameRequested()
    signal twoPlayerGameRequested()
    signal onlineGameRequested()
    signal robotsGameRequested()    // BL-52: robot vs robot
    signal continueRequested()      // BL-17: the one unfinished game, or the list of them all (ChessGame.continueGames)
    signal gamesRequested()         // BL-19: the Games page (every kept local game)
    signal settingsRequested()
    signal profileRequested()
    signal switchUserRequested()
    signal recentMessagesRequested(Item anchor)
    property int unseenMessages: 0   // the dot on the account button (BL-13 step 3)
    property bool continueBusy: false // Continue is rejoining the one Lichess game

    readonly property var _levels: ChessConnector.Levels

    // BL-17: every unfinished game, the kept local ones (BL-19: vs the robot and two players) and the
    // online ones (LI-04) of every server the profile is signed in to (LI-21: a server without its token has
    // none). Continue opens the only one directly, else the list of them all.
    readonly property var _onlineGames: Online.ongoingGames
    readonly property var _challenges: Online.incomingChallenges   // every server's (LI-21)
    readonly property string _serverName: Online.current?.server.name ?? ""   // "Lichess"
    // The online games' server when they are all of one ("Lichess"), else "online".
    readonly property string _gamesServerName: {
        const names = [...new Set(_onlineGames.map(g => g.serverName))]
        return names.length === 1 ? names[0] : "online"
    }
    readonly property var _localGames: GameLibrary.unfinishedGames
    readonly property int _myTurnCount: _onlineGames.filter(g => g.isMyTurn).length
    readonly property int _pendingCount: _localGames.length + _onlineGames.length
    readonly property string _continueText: {
        const n = _onlineGames.length
        const games = n + " " + _gamesServerName + (n === 1 ? " game" : " games")
        const turn = _myTurnCount === 0 ? "waiting for " + (n === 1 ? "your opponent" : "your opponents")
                   : n === 1 ? "your turn" : "your turn in " + _myTurnCount
        if (_localGames.length > 0)
            return Games.continueText(_localGames) + (n > 0 ? " · " + games + (_myTurnCount > 0 ? ", " + turn : "") : "")
        return n === 0 ? "" : games + " · " + turn
    }

    // A fresh list each time Home shows (back from a game, Settings, the profile): an opponent may
    // have moved or ended a game meanwhile.
    StackView.onActivated: Online.refreshOngoingGames()   // every signed-in server's

    // Transparent: the window's photo shows through (ChessGame.qml, BL-11).
    background: Item {}

    header: CommandBar {
        messageArea: barFill   // the window's short messages show over it
        ToolButton {
            id: accountButton
            objectName: "accountButton"
            text: UserManager.activeUserName
            Accessible.name: "Account: " + text + (page.unseenMessages > 0 ? ", " + page.unseenMessages + (page.unseenMessages === 1 ? " new message" : " new messages") : "")
            // Own content: the style tints the icon and draws the text in icon.color, and the
            // avatar must keep its colours.
            contentItem: Row {
                spacing: Theme.s2
                Image {
                    source: AvatarProvider.playerUrl
                    width: Theme.iconSizeCard; height: Theme.iconSizeCard
                    fillMode: Image.PreserveAspectFit
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {
                    text: accountButton.text
                    font: Theme.bodyStrong
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {   // the rating vs the robot (BL-19 step 5), once a game is rated
                    objectName: "homeRating"
                    visible: GameLibrary.ratedGames > 0
                    text: "Rating " + Games.ratingText(GameLibrary.rating, GameLibrary.ratingProvisional)
                    font: Theme.caption
                    color: Theme.textSecondary
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {   // the Lichess blitz rating, once linked
                    visible: text !== ""
                    text: UserManager.currentAccount.connected && UserManager.currentAccount.ratings.blitz
                          ? (Online.current?.server.name ?? "") + " " + UserManager.currentAccount.ratings.blitz.rating : ""
                    font: Theme.caption
                    color: Theme.textSecondary
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            ToolTip.visible: hovered
            ToolTip.text: "Profile and switch user"
            ToolTip.delay: 400
            onClicked: accountMenu.popup(accountButton, 0, accountButton.height)

            NewMessagesDot { count: page.unseenMessages }

            AppMenu {
                id: accountMenu
                objectName: "accountMenu"
                MenuItem {
                    objectName: "profileItem"
                    text: "Profile"
                    icon.source: Theme.icon("person")
                    onTriggered: page.profileRequested()
                }
                MenuItem {
                    objectName: "switchUserItem"
                    text: "Switch user"
                    icon.source: Theme.icon("sign-out")
                    onTriggered: page.switchUserRequested()
                }
                MenuSeparator {}
                RecentMessagesMenuItem {
                    count: page.unseenMessages
                    onTriggered: page.recentMessagesRequested(accountButton)
                }
            }
        }

        Item { id: barFill; Layout.fillWidth: true }

        IconButton {
            objectName: "settingsButton"
            icon.source: Theme.icon("settings")
            tip: "Settings (Ctrl+,)"
            onClicked: page.settingsRequested()
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: Math.max(height, content.implicitHeight + 2 * Theme.s5)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: content
            width: Math.min(flick.width - 2 * Theme.s5, 640)
            x: (flick.width - width) / 2
            y: Math.max(Theme.s5, (flick.height - implicitHeight) / 2)   // centred while it fits
            spacing: Theme.s2

            Label {
                text: "Chess++"
                font: Theme.title
            }
            Label {
                text: "Hi " + UserManager.activeUserName + ", what would you like to play?"
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.s3
            }

            HomeCard {
                objectName: "continueCard"
                visible: page._pendingCount > 0
                // Busy only when it rejoins the game itself (the one game, on Lichess): with two or
                // more it opens the list, whatever is starting elsewhere.
                readonly property bool _rejoining: page.continueBusy && page._pendingCount === 1 && page._localGames.length === 0
                enabled: !_rejoining
                busy: _rejoining
                text: page._pendingCount > 1 ? "Continue a game"
                    : page._localGames.length > 0 ? "Continue game" : "Continue online game"
                description: _rejoining ? "Connecting to " + page._gamesServerName + "…" : page._continueText
                icon.source: Theme.icon("play")
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.s2
                onClicked: page.continueRequested()
            }

            GridLayout {
                id: cards
                columns: content.width >= 440 ? 2 : 1
                columnSpacing: Theme.s2
                rowSpacing: Theme.s2
                Layout.fillWidth: true

                HomeCard {
                    objectName: "computerCard"
                    text: "Play vs computer"
                    shortcut: "Ctrl+N"
                    description: page._levels.length + " levels" + (Characters.available.length > 0 ? ", or a character with a style of its own"
                                 : ", from " + page._levels[0].name.toLowerCase() + " to " + page._levels[page._levels.length - 1].name.toLowerCase())
                    icon.source: Theme.icon("robot")
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    onClicked: page.computerGameRequested()
                }
                HomeCard {
                    objectName: "twoPlayersCard"
                    text: "Two players"
                    description: "Take turns on this computer"
                    icon.source: Theme.icon("two-players")
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    onClicked: page.twoPlayerGameRequested()
                }
                HomeCard {
                    objectName: "onlineCard"
                    visible: Online.available   // LI-18: no online server's plugin, no online play
                    text: "Play online"
                    // BL-10: the challenges waiting for an answer are on the Online page; LI-21: every
                    // server's, with its name when one isn't the Online page's.
                    readonly property string _challengesText: {
                        const n = page._challenges.length
                        if (n === 0)
                            return ""
                        const current = Online.current?.server.id ?? ""
                        const others = [...new Set(page._challenges.filter(c => c.server !== current).map(c => c.serverName))]
                        const servers = page._challenges.some(c => c.server === current) ? [page._serverName].concat(others) : others
                        return (n === 1 ? "1 challenge waiting for you" : n + " challenges waiting for you")
                             + (others.length > 0 ? " on " + servers.join(" and ") : "")
                    }
                    description: _challengesText !== "" ? _challengesText
                               : UserManager.currentAccount.connected ? "Find an opponent or challenge a friend"
                               : UserManager.currentAccount.needsReconnect ? page._serverName + " sign-in expired: reconnect to play"
                               : "Link your " + page._serverName + " account to play"
                    dimmed: !UserManager.currentAccount.connected && _challengesText === ""
                    icon.source: Theme.icon("globe")
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    onClicked: page.onlineGameRequested()
                }
                HomeCard {
                    objectName: "robotsCard"
                    visible: AppSettings.robotGames   // Settings → Computer
                    text: "Robot vs robot"
                    description: "Watch two robots play each other"
                    icon.source: Theme.icon("two-robots")
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    onClicked: page.robotsGameRequested()
                }
                HomeCard {
                    // BL-19: the games library; every local game is kept from its first move.
                    objectName: "gamesCard"
                    text: "Games"
                    shortcut: "Ctrl+O"
                    description: GameLibrary.count === 0 ? "Your games are kept here as you play them"
                               : GameLibrary.count + (GameLibrary.count === 1 ? " game" : " games")
                                 + (GameLibrary.unfinishedCount > 0 ? " · " + GameLibrary.unfinishedCount + " unfinished" : "")
                                 + " · replay or continue"
                    dimmed: GameLibrary.count === 0
                    icon.source: Theme.icon("folder-open")
                    // An odd number of cards: this one takes the last row.
                    Layout.columnSpan: cards.columns === 2 && AppSettings.robotGames === Online.available ? 2 : 1
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    onClicked: page.gamesRequested()
                }
            }
        }
    }
}
