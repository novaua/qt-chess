import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import ChessPlusPlus

// The game: command bar, the board between the two player cards, and the moves beside it (wide
// window) or in a sheet at the bottom (narrow). The result shows at the top of the moves panel, or (narrow) as a
// card at the bottom of the page: never over the middle of the board, where the final position is (BL-64).
// ChessGame.qml owns the dialogs and answers the signals.
Page {
    id: page
    objectName: "game"

    property bool rematchPending: false   // a Lichess rematch challenge waits for the opponent
    // The window's InfoBars under the command bar (an offer, a challenge, a lost connection, "Check"):
    // with the cards above and below the board, the board and the cards start below them, so no bar
    // covers the opponent's card. With the player column (BL-13), the bars go between its cards
    // (barsArea) and the board keeps its size.
    property real infoBarsHeight: 0
    property int unseenMessages: 0   // the dot on More (BL-13 step 3)
    signal recentMessagesRequested(Item anchor)
    // The board's middle, in the page's coordinates: the command bar's messages centre on it.
    readonly property real boardCenterX: contentItem.x + area.x + area.boardX + area.boardSize / 2
    // The free space between the column's cards, in the page's coordinates; empty without the column.
    readonly property rect barsArea: area.side
        ? Qt.rect(contentItem.x + area.x + area.boardX - area.columnW,
                  contentItem.y + area.y + topCard.y + topCard.height + Theme.s4,
                  Theme.playerColumnWidth,
                  Math.max(0, bottomCard.y - topCard.y - topCard.height - 2 * Theme.s4))
        : Qt.rect(0, 0, 0, 0)

    signal homeRequested()
    signal newGameRequested()      // the result card: a new game of the same kind
    signal exportPgnRequested()
    signal playFromHereRequested(var position, bool robot) // position: ChessConnector.PlayFromHere
    signal resignRequested()
    signal levelsHelpRequested(var robot)   // robot: one of ChessConnector.Robots, its card clicked; else null
    signal settingsRequested()
    signal profileRequested()
    signal switchUserRequested()
    signal checkShown()            // the page opened on a position with the king in check (Continue)
    signal lowTimeShown()          // our clock went low; not before the page has opened (a Lichess game rejoined)
    signal firstMoveNudge()        // LI-28: the player's first move hasn't come for a while (the window: sound, flash)

    // LI-08: the chat button has a strip of its own, 56 px (right of the moves panel in a wide window, above
    // the moves sheet's handle in a narrow one), so it covers nothing. The chat's panel is open above it: the
    // window's shortcuts (Esc among them) wait while it is (`dialogOpen`), and its own Esc closes it.
    readonly property bool chatStrip: ChessConnector.ChatAvailable
    readonly property real chatStripSize: chatStrip ? 56 : 0
    // The strip is at the right (wide window), or in a narrow one too when the board is limited by the height and the
    // strip costs it nothing (640x560); else above the handle.
    readonly property bool chatStripRight: chatStrip && (area.wide
        || page.width - 2 * Theme.s4 - chatStripSize >= page.contentItem.height - Theme.sheetHandleHeight - Theme.s2
                                                      - Theme.s4 - 2 * (Theme.playerCardHeight + Theme.s2))
    readonly property bool chatStripBottom: chatStrip && !chatStripRight
    readonly property bool dialogOpen: chatPopup.visible
    function openChat() { ChessConnector.ChatOpen = true }
    function toggleChat() { ChessConnector.ChatOpen = !ChessConnector.ChatOpen }
    Connections {
        target: ChessConnector
        function onChatChanged() { if (!ChessConnector.ChatAvailable) ChessConnector.ChatOpen = false }
    }

    readonly property string mode: ChessConnector.GameMode
    readonly property bool gameOver: ChessConnector.GameResult !== ""
    // BL-52: two robots play, the player only watches.
    readonly property bool _robotsPlaying: mode === "robots" && !gameOver
    readonly property var _speeds: [{ name: "Slow",   text: "a move every 7 seconds" },   // ChessConnector.RobotsPace
                                    { name: "Normal", text: "a move every 3 seconds" },
                                    { name: "Fast",   text: "a move every second" }]
    property bool _resultShown: false       // a beat after the game ends and the board has settled
    property bool _resultPending: false     // the result waits for the board to settle (gate idle)
    property bool _resultCardClosed: false  // the narrow window's card
    readonly property bool pieceDragging: chessBoard.dragging   // Esc puts the piece back, doesn't leave
    // A premove waits, or its dots show: Esc cancels it, doesn't leave
    readonly property bool premovePending: ChessConnector.PremoveFrom >= 0 || ChessConnector.PremoveDots
    property alias board: chessBoard                            // for ScreenshotScene's drag scene
    // BL-11: each moves panel (beside the board, or in the sheet) is made once the page's layout has
    // settled (its first frame is being prepared, LayoutGate), when it is first shown, and then kept:
    // a window resized across the wide/narrow size doesn't rebuild it.
    LayoutGate { id: layoutGate; onOpenChanged: page._makeMovesPanel() }
    property bool _sidePanelMade: false
    property bool _sheetPanelMade: false
    function _makeMovesPanel() {
        if (!layoutGate.open) return
        if (area.wide) _sidePanelMade = true
        else           _sheetPanelMade = true
    }

    function flipBoard() { chessBoard.angle = chessBoard.angle === 0 ? 180 : 0 }
    // The command bar's More menu, made on the first click (BL-11; also the more-menu scene).
    function openMoreMenu() {
        if (!moreButton.moreMenu)
            moreButton.moreMenu = moreMenuComponent.createObject(moreButton)
        moreButton.moreMenu.popup(moreButton, moreButton.width - moreButton.moreMenu.width, moreButton.height)
    }
    function _facePlayer() { chessBoard.angle = ChessConnector.PlayerPlaysWhite ? 0 : 180 }
    // BL-19 step 7: the engine analyses the game; its progress and then the summary are in the moves
    // panel (the sheet opens in a narrow window), so the narrow window's card goes.
    function analyse() {
        if (!ChessConnector.analyseGame(""))
            return
        _resultCardClosed = true
        sheetOpen = !area.wide
    }

    // The narrow window's card's Review: the card goes, the sheet opens. Here, not in the card's handler,
    // which goes with the card.
    function _reviewResult() {
        _resultCardClosed = true
        sheetOpen = true
        ChessConnector.reviewFirst()
    }

    // Play from here (BL-19 step 4b): while reviewing a playable position, the review bar's button
    // opens this menu under it (above it near the window's bottom: the sheet handle). Made on the
    // first click.
    readonly property bool canPlayFromHere: ChessConnector.PlayFromHere.gameId !== undefined
    property Menu fromHereMenu: null
    function openFromHereMenu(button) {
        if (!fromHereMenu)
            fromHereMenu = fromHereMenuComponent.createObject(page)
        const below = button.mapToItem(page, 0, button.height).y + fromHereMenu.implicitHeight <= page.height
        fromHereMenu.popup(button, 0, below ? button.height : -fromHereMenu.implicitHeight)
    }
    Component {
        id: fromHereMenuComponent
        AppMenu {
            objectName: "playFromHereMenu"
            MenuItem {
                objectName: "playFromHereRobotItem"
                text: "vs computer…"
                icon.source: Theme.icon("robot")
                onTriggered: page.playFromHereRequested(ChessConnector.PlayFromHere, true)
            }
            MenuItem {
                objectName: "playFromHereTwoPlayersItem"
                text: "Two players…"
                icon.source: Theme.icon("two-players")
                onTriggered: page.playFromHereRequested(ChessConnector.PlayFromHere, false)
            }
        }
    }

    // BL-11: tells the start's timing that the game is up (created: the page itself is a step). Before
    // the page is in the window (no Window.window yet), once it is.
    function _reportShown(created) {
        if (page.Window.window) ChessConnector.gameShown(page.Window.window, created)
        else                    Qt.callLater(() => { if (page) ChessConnector.gameShown(page.Window.window, created) })   // left at once: no page
    }

    Component.onCompleted: {
        _facePlayer()
        _resultShown = gameOver
        _movesWhenOpened = ChessConnector.MoveCount
        _syncMoveTiming()
        openTimer.start()
        page._reportShown(true)   // BL-11: the start's timing line, at the next frame
    }
    Component.onDestruction: {
        ChessConnector.setBoardSettled(false)
        ChessConnector.ChatOpen = false   // LI-08: the chat window is the game's
    }

    // A resumed game may start in check. Say so when the board first settles — the page open for a
    // second, the board turned to the player, and nothing waiting to be shown. Not while the saved
    // moves are replayed or just before a held robot answer; a move made meanwhile announces its own
    // check itself.
    property int _movesWhenOpened: -1   // set once when the page opens
    property bool _checkAsked: false
    Connections {
        target: ChessConnector
        function onBoardIdle() {
            if (page._resultPending)
                page._showResultSoon()   // the mating move has finished its slide
            if (page._checkAsked) return
            page._checkAsked = true
            if (ChessConnector.MoveCount === page._movesWhenOpened
                    && ChessConnector.CheckedKing >= 0 && !page.gameOver)
                page.checkShown()
        }
    }

    // ── The board has settled (BL-14): the page has been open for a second, the board isn't turning
    // and it shows the live position (not an earlier move). The move gate may then show a held robot
    // answer.
    property bool _openSecondPassed: false
    readonly property bool _boardSettled: _openSecondPassed && !chessBoard.turning && !ChessConnector.ReviewMode
    // Reported when the binding itself changes: a handler of ReviewMode's or turning's signal may run
    // before the binding is updated and would report the old value. On the next pass, because the gate
    // may play a held move at once, which changes ReviewMode while the binding is being updated.
    on_BoardSettledChanged: Qt.callLater(page._reportSettled)
    function _reportSettled() { ChessConnector.setBoardSettled(page._boardSettled) }
    // Reduce animations: pieces don't slide, so the gate needs no slide time (it keeps the pause).
    function _syncMoveTiming() { ChessConnector.setMoveTiming(Theme.reduceMotion ? 0 : Theme.slow) }

    Timer {
        id: openTimer
        interval: 1000
        onTriggered: {
            ChessConnector.pageOpened()   // before a held move plays
            page._openSecondPassed = true
            if (page._lowTimeHeld)
                page.lowTimeShown()
        }
    }
    property bool _lowTimeHeld: false   // the clock went low while the page was opening
    Connections {
        target: ChessConnector.Clock
        function onLowTime() {
            if (page._openSecondPassed) page.lowTimeShown()
            else                        page._lowTimeHeld = true
        }
    }
    Connections {
        target: Theme
        function onReduceMotionChanged() { page._syncMoveTiming() }
    }

    // ── LI-28: the player's first move doesn't come: after a random 20–40 s of silence, once per game, the
    // player's pieces that can move wiggle (not with Reduce animations) and the window plays the low-time sound
    // and flashes the taskbar button. Only if "Nudge before my first move" is on (AppSettings.nudgeFirstMove).
    // For the player White in a game against the robot or online (a game with the AI, a challenge, Quick
    // pairing), and for the player Black where the server awaits the first move (Quick pairing: the game is
    // aborted when its time runs out, LI-26: the delay is half then, 10–20 s). Not in a two-player game. The
    // silence starts again when the board stops showing that position (a review, the board turning); never for
    // the opponent's first move.
    readonly property bool _firstMoveTimed: ChessConnector.FirstMoveSeconds >= 0
    readonly property bool _whiteFirstMove: ChessConnector.PlayerPlaysWhite && ChessConnector.MoveCount === 0
                                            && (mode === "computer" || mode === "online")
    readonly property bool _awaitingMyFirstMove: AppSettings.nudgeFirstMove && !gameOver && mode !== "replay"
                                                 && _playerToMove && (_firstMoveTimed || _whiteFirstMove) && _boardSettled
    property int firstMoveNudgeMs: _nudgeDelay()   // the UI tests shorten it
    function _nudgeDelay() { return 20000 + Math.floor(Math.random() * 20001) }
    property bool _nudged: false
    Timer {
        id: firstMoveNudgeTimer
        interval: page._firstMoveTimed ? page.firstMoveNudgeMs / 2 : page.firstMoveNudgeMs
        running: page._awaitingMyFirstMove && !page._nudged
        onTriggered: {
            page._nudged = true
            if (!Theme.reduceMotion && !chessBoard.dragging)
                chessBoard.wiggle(ChessConnector.movableSquares())
            page.firstMoveNudge()
        }
    }

    Connections {
        target: ChessConnector
        function onNewGameStarted() {
            page._facePlayer()
            page.sheetOpen = false
            // A new game on the open page (BL-18: e.g. a Lichess game joined in progress): its position
            // is the one the page "opens" on, and a check in it is told when the board is idle.
            page._movesWhenOpened = ChessConnector.MoveCount
            page._checkAsked = false
            page._reportShown(false)
            page._nudged = false   // LI-28: once per game
            page.firstMoveNudgeMs = page._nudgeDelay()
        }
        function onPlayerPlaysWhiteChanged() { page._facePlayer() }
        function onReviewStateChanged() {
            // No live animation to wait for while reviewing: a result that arrives then shows now.
            if (page._resultPending && ChessConnector.ReviewMode)
                page._showResultSoon()
        }
        // Undo after mate / resign vs Robot resumes the game: the result goes away again.
        function onGameResultChanged() {
            if (ChessConnector.GameResult !== "") {
                page._resultCardClosed = false
                page._resultPending = true
                // A resignation, a draw or a timeout comes with no move; a mate comes with one,
                // which marks the board busy in the same call. Ask on the next pass, once it has.
                Qt.callLater(page._resultIdleCheck)
            } else {
                resultTimer.stop()
                page._resultPending = false
                page._resultShown = false
            }
        }
    }

    // The card comes a beat after the board has settled, so the last move (and a mate) is seen first.
    function _showResultSoon() {
        page._resultPending = false
        resultTimer.restart()
    }
    function _resultIdleCheck() {
        // While reviewing, the gate deliberately stays not-ready: the card must not wait for it.
        if (page._resultPending && (ChessConnector.isBoardIdle() || ChessConnector.ReviewMode))
            page._showResultSoon()
    }

    Timer {
        id: resultTimer
        interval: 600
        onTriggered: page._resultShown = true
    }

    background: Rectangle { color: Theme.pageBg }

    header: CommandBar {
        messageArea: barFill   // the window's short messages show over it
        IconButton {
            objectName: "homeButton"
            icon.source: Theme.icon("home")
            tip: "Home (Esc)"
            onClicked: page.homeRequested()
        }
        Rectangle {
            Layout.preferredWidth: 1; Layout.preferredHeight: 24
            color: Theme.divider
        }
        Label {
            text: ChessConnector.GameTitle
            font: Theme.bodyStrong
            elide: Text.ElideRight
            id: barFill
            Layout.fillWidth: true
            Layout.leftMargin: Theme.s2
        }

        IconButton {
            visible: page.mode === "replay"
            objectName: "prevButton"
            icon.source: Theme.icon("prev"); tip: "Previous move (←)"
            onClicked: ChessConnector.movePrev()
        }
        IconButton {
            visible: page.mode === "replay"
            objectName: "nextButton"
            icon.source: Theme.icon("next"); tip: "Next move (→)"
            onClicked: ChessConnector.moveNext()
        }
        IconButton {
            // vs Robot this also takes back the last moves of a finished game, which resumes it.
            visible: page.mode === "computer" || (page.mode === "online" && !page.gameOver)
            enabled: !ChessConnector.Clock.timeUp // a flag ends the game for good
                     && !ChessConnector.TakebackUsed // Viger Chess: one request per own move (LI-33)
            objectName: "undoButton"
            icon.source: Theme.icon("undo")
            tip: page.mode === "online" ? "Propose takeback (Ctrl+Z)" : "Undo move (Ctrl+Z)"
            onClicked: ChessConnector.requestTakeback()
        }
        // BL-52, robot vs robot: how long from move to move, and Pause / Go on.
        ToolButton {
            id: speedButton
            objectName: "robotsSpeedButton"
            visible: page._robotsPlaying
            text: page._speeds[ChessConnector.RobotsSpeed].name
            icon.source: Theme.icon("clock")
            Accessible.name: "Speed: " + text
            ToolTip.visible: hovered && !speedMenu.visible
            ToolTip.text: "Speed: " + page._speeds[ChessConnector.RobotsSpeed].text
            ToolTip.delay: 400
            onClicked: speedMenu.popup(speedButton, 0, speedButton.height)
            AppMenu {
                id: speedMenu
                Repeater {
                    model: page._speeds
                    MenuItem {
                        required property var modelData
                        required property int index
                        objectName: "robotsSpeed_" + index
                        text: modelData.name + " · " + modelData.text
                        checkable: true
                        checked: ChessConnector.RobotsSpeed === index
                        onTriggered: {
                            if (ChessConnector.RobotsBullet)   // ChessGame.qml passes it on
                                AppSettings.robotsBulletSpeed = index
                            else
                                AppSettings.robotsSpeed = index
                            checked = Qt.binding(() => ChessConnector.RobotsSpeed === index)
                        }
                    }
                }
            }
        }
        Button {
            objectName: "robotsPauseButton"
            visible: page._robotsPlaying
            text: ChessConnector.RobotsPaused ? "Go on" : "Pause"
            icon.source: Theme.icon(ChessConnector.RobotsPaused ? "play" : "pause")
            highlighted: ChessConnector.RobotsPaused
            ToolTip.visible: hovered
            ToolTip.text: ChessConnector.RobotsPaused ? "Go on (P)" : "Pause before the next move (P)"
            ToolTip.delay: 400
            onClicked: ChessConnector.pauseRobots(!ChessConnector.RobotsPaused)
        }
        IconButton {
            icon.source: Theme.icon("flip-board"); tip: "Flip board (F)"
            onClicked: page.flipBoard()
        }
        IconButton {
            visible: page.mode === "online" && !page.gameOver
            enabled: ChessConnector.CanOfferDraw // Lichess allows one offer per 10 moves
            objectName: "drawButton"
            icon.source: Theme.icon("draw"); tip: "Offer draw"
            onClicked: ChessConnector.offerDraw()
        }
        IconButton {
            visible: page.mode !== "replay" && page.mode !== "robots" && !page.gameOver
            objectName: "resignButton"
            icon.source: Theme.icon("flag"); tip: "Resign"
            onClicked: page.resignRequested()
        }
        IconButton {
            id: moreButton
            objectName: "moreButton"
            icon.source: Theme.icon("more")
            tip: page.unseenMessages > 0 ? "More (" + page.unseenMessages + (page.unseenMessages === 1 ? " new message)" : " new messages)") : "More"
            Accessible.name: tip
            onClicked: page.openMoreMenu()

            NewMessagesDot { count: page.unseenMessages }

            // Made on the first click (BL-11): its items took a tenth of the page's time to build.
            property Menu moreMenu: null
            Component {
                id: moreMenuComponent
                AppMenu {
                    MenuItem {
                        text: "Copy PGN"
                        icon.source: Theme.icon("copy")
                        enabled: ChessConnector.PlyCount > 0
                        onTriggered: ChessConnector.copyPgn()
                    }
                    MenuItem {
                        text: "Export PGN…"
                        icon.source: Theme.icon("export")
                        enabled: ChessConnector.PlyCount > 0
                        onTriggered: page.exportPgnRequested()
                    }
                    MenuItem {
                        objectName: "analyseMenuItem"
                        // LI-14: a finished Lichess game too, once kept (not an aborted one, nor one without a move)
                        visible: page.mode !== "online"
                                 || (page.gameOver && (ChessConnector.CanAnalyse || ChessConnector.AnalysingThisGame
                                                       || ChessConnector.Analysis.depth !== undefined))
                        height: visible ? implicitHeight : 0
                        text: ChessConnector.Analysis.depth !== undefined ? "Analyse again" : "Analyse game"
                        icon.source: Theme.icon("analyse")
                        enabled: ChessConnector.CanAnalyse && AppInfo.engineFound
                        onTriggered: page.analyse()
                    }
                    // LI-14: a finished online game, played here or a kept one replayed: on its server, as far
                    // as it has pages (its traits, LI-18 step 5; a kept game whose plugin is gone: its link).
                    MenuItem {
                        objectName: "lichessGameMenuItem"
                        visible: ChessConnector.OnlineGameUrl !== "" && (ChessConnector.GameServer?.traits.gamePage ?? true)
                                 && (page.gameOver || page.mode === "replay")
                        height: visible ? implicitHeight : 0
                        text: "Open on " + ChessConnector.OnlineGameHost
                        icon.source: Theme.icon("link")
                        onTriggered: Qt.openUrlExternally(ChessConnector.OnlineGameUrl)
                    }
                    MenuItem {
                        objectName: "lichessAnalysisMenuItem"
                        visible: ChessConnector.OnlineGameUrl !== "" && (ChessConnector.GameServer?.traits.analysisPage ?? false)
                                 && (page.gameOver || page.mode === "replay")
                        height: visible ? implicitHeight : 0
                        text: "Open the analysis on " + ChessConnector.OnlineGameHost
                        icon.source: Theme.icon("analyse")
                        onTriggered: Qt.openUrlExternally(ChessConnector.OnlineGameUrl + "/analysis")
                    }
                    // LI-32: during the game too: blocking and reporting a player are on their page.
                    MenuItem {
                        objectName: "opponentProfileMenuItem"
                        visible: ChessConnector.OpponentProfileUrl !== ""
                        height: visible ? implicitHeight : 0
                        text: "Open opponent's profile"
                        icon.source: Theme.icon("link")
                        onTriggered: Qt.openUrlExternally(ChessConnector.OpponentProfileUrl)
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: "Computer levels"
                        icon.source: Theme.icon("robot")
                        onTriggered: page.levelsHelpRequested(null)
                    }
                    RecentMessagesMenuItem {
                        count: page.unseenMessages
                        onTriggered: page.recentMessagesRequested(moreButton)
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: "Settings"
                        icon.source: Theme.icon("settings")
                        onTriggered: page.settingsRequested()
                    }
                    MenuItem {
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
                }
            }
        }
    }

    // ── Status for the move panel and the sheet ──
    readonly property bool _playerToMove: (ChessConnector.IsWhiteMove === 1) === ChessConnector.PlayerPlaysWhite
    readonly property string status: {
        if (gameOver)                      return ChessConnector.ResultText
        if (mode === "replay")             return "Move " + ChessConnector.ShownPly + " of " + ChessConnector.PlyCount
        if (mode === "robots" && ChessConnector.RobotsPaused) return "Paused"
        if (ChessConnector.EngineThinking)   // "Robot", or a character's name; two robots: the one to move
            return (mode === "robots" && _playerToMove ? ChessConnector.PlayerName : ChessConnector.OpponentName) + " is thinking…"
        return (_playerToMove ? ChessConnector.PlayerName : ChessConnector.OpponentName) + " to move"
    }
    // The move on the board, e.g. "12. Nf3" or "12… exd5"
    readonly property string shownMove: ChessConnector.ShownMove
    // Reviewing earlier moves of the game (a saved game has no live end, so not there).
    readonly property string reviewText: !ChessConnector.ReviewMode ? ""
        : ChessConnector.ShownPly === 0 ? "Viewing the start position"
        : "Viewing " + shownMove + (ChessConnector.ShownAnalysis.mark ?? "")
    // The review bar's text: the review's, or a replay's place ("Move 5 of 40"; it has no live end).
    readonly property string reviewBarText: mode === "replay" ? status : reviewText

    readonly property bool canRematch: gameOver && ChessConnector.CanRematch && !rematchPending
    // How it ended, as ResultCard says it: "You won" only where one player is at the board (not two players or robots).
    readonly property string _outcome: {
        const result = ChessConnector.GameResult.split(" ")[0]   // "1-0 White won on time"
        if (result === "*")       return "aborted"
        if (result === "1/2-1/2") return "draw"
        if (mode !== "computer" && mode !== "online") return "decided"
        return (result === "1-0") === ChessConnector.PlayerPlaysWhite ? "won" : "lost"
    }
    readonly property string _resultIcon: _outcome === "lost" ? "flag" : _outcome === "draw" ? "draw"
                                        : _outcome === "aborted" ? "info" : "trophy"
    // The narrow window's card is closed: the sheet's handle has a Result button.
    readonly property bool _resultHidden: gameOver && _resultShown && _resultCardClosed

    // The board flipped away from the player: the player's card goes on top.
    readonly property bool _flipped: chessBoard.angle !== (ChessConnector.PlayerPlaysWhite ? 0 : 180)
    property bool sheetOpen: false

    // A player card bound to the player (bottom) or the opponent (top).
    component SideCard: PlayerCard {
        property bool isPlayer
        objectName: isPlayer ? "playerCard" : "opponentCard"
        readonly property bool white: isPlayer === ChessConnector.PlayerPlaysWhite
        readonly property var level: ChessConnector.Levels[ChessConnector.LastLevel - 1]
        readonly property bool isRobot: !isPlayer && page.mode === "computer"
        readonly property var character: ChessConnector.Character   // BL-54: {} vs a level
        readonly property bool isCharacter: isRobot && character.characterId !== undefined
        readonly property var robot: ChessConnector.Robots[white ? 0 : 1]   // BL-52: one of two; undefined in other games

        avatarUrl: isPlayer ? AvatarProvider.playerUrl : AvatarProvider.opponentUrl
        avatarFallback: isPlayer ? "" : AvatarProvider.opponentFallbackUrl   // LI-11: a flair offline
        flair: isPlayer ? ChessConnector.PlayerFlair : ""   // the opponent's flair is their avatar
        name:      robot ? robot.name : isPlayer ? ChessConnector.PlayerName : ChessConnector.OpponentName
        title:     isPlayer ? ChessConnector.PlayerTitle : ChessConnector.OpponentTitle   // LI-07: Lichess's
        // BL-06: another engine than the bundled one is named; the levels' ratings are the bundled one's.
        detail:    robot ? (robot.level === 0 ? robot.strength + " · " + robot.engineName : "Level " + robot.level + (robot.engineBundled ? " · " + ChessConnector.Levels[robot.level - 1].rating : ""))
                 : isCharacter ? character.strength
                 : isRobot ? (ChessConnector.RobotEngineBundled ? "Level " + level.level + " · " + level.rating
                                                                : ChessConnector.RobotEngineName + " · level " + level.level)
                 : isPlayer ? ChessConnector.PlayerDetail : ChessConnector.OpponentDetail
        avatarClickable: !isCharacter && !(robot && robot.level === 0)   // no level to explain
        avatarTip: robot ? (robot.level > 0 ? robot.name + " · Level " + robot.level + " — " + ChessConnector.Levels[robot.level - 1].name + "\nClick for level info"
                                       : robot.name + " · " + robot.strength + "\n" + robot.bio + "\nPlays on " + robot.engineName)
                 : isCharacter ? character.name + " · " + character.strength + "\n" + character.bio
                                 + "\nPlays on " + ChessConnector.RobotEngineName
                 : isRobot ? "Robot · Level " + level.level + " — " + level.name + "\n"
                             + (ChessConnector.RobotEngineBundled ? level.rating : ChessConnector.RobotEngineName)
                             + "\nClick for level info"
                           : ""
        pieces:    white ? ChessConnector.CapturedByLight : ChessConnector.CapturedByDark
        firstMoveSeconds: isActive ? ChessConnector.FirstMoveSeconds : -1   // LI-26: the side to move's
        advantage: white ? ChessConnector.MaterialBalance : -ChessConnector.MaterialBalance
        isActive:  !page.gameOver && page.mode !== "replay" && (ChessConnector.IsWhiteMove === 1) === white
        pulsing:   isActive && !ChessConnector.RobotsPaused
        clockText:    white ? ChessConnector.Clock.whiteText : ChessConnector.Clock.blackText
        clockRunning: white ? ChessConnector.Clock.whiteRunning : ChessConnector.Clock.blackRunning
        clockLow:     white ? ChessConnector.Clock.whiteLow : ChessConnector.Clock.blackLow
        onAvatarClicked: page.levelsHelpRequested(robot ?? null)
    }

    Item {
        id: area
        anchors {
            fill: parent
            margins: Theme.s4
            bottomMargin: (wide ? Theme.s4 : Theme.sheetHandleHeight + Theme.s2) + (page.chatStripBottom ? page.chatStripSize : 0)
            rightMargin: Theme.s4 + (page.chatStripRight ? page.chatStripSize : 0)
        }

        // Side panel at width >= 960 or a landscape window (ThemeTokens §5); else the move sheet.
        readonly property bool wide: page.width >= 960 || page.width > page.height * 1.15
        readonly property real gap: Theme.s2
        readonly property real panelW: wide ? Theme.sidePanelWidth + Theme.s4 : 0
        readonly property real columnW: Theme.playerColumnWidth + Theme.s4
        // The board item: its squares take 95 % and the coordinates the edge around them (all of it
        // with the coordinates inside, Theme.boardSquares).
        // The layout is chosen without the InfoBars, so a bar never switches it.
        readonly property real stackedBoard: Math.min(width - panelW, height - 2 * (Theme.playerCardHeight + gap))
        readonly property real sideBoard: Math.min(width - panelW - columnW, height)
        // BL-13: the player cards go to a column left of the board when that gives a clearly bigger
        // board (a window much wider than high), and both cards fit beside its squares (a stacked card
        // with a clock, two lines each of name and detail, and two of captured pieces) with room between them for an InfoBar (a
        // challenge with its buttons: about 140 high; more bars scroll there).
        readonly property real _stackedCardMax: 2 * Theme.s3 + 48 + 72 + 2 * 18 + 4 * Theme.s2
        readonly property real _barsRoom: 140 + 2 * Theme.s4
        readonly property bool side: wide && sideBoard >= stackedBoard + 24
                                     && sideBoard * Theme.boardSquares >= 2 * _stackedCardMax + _barsRoom
        // Stacked: the content starts below the bars (topInset); side: the bars are in the column.
        readonly property real topInset: side ? 0 : page.infoBarsHeight
        readonly property real freeH: height - topInset
        readonly property real boardSize: Math.max(200, side ? sideBoard
                                                             : Math.min(width - panelW, freeH - 2 * (Theme.playerCardHeight + gap)))
        readonly property real squaresSize: boardSize * Theme.boardSquares
        readonly property real inset: (boardSize - squaresSize) / 2   // the coordinates' edge
        onWideChanged: {
            if (wide) page.sheetOpen = false   // the sheet is hidden then
            page._makeMovesPanel()
        }

        // Stacked: card, board, card in a column, centred with the panel beside it. Side: the cards'
        // column, the board and the panel in a row, the cards level with the squares' top and bottom.
        readonly property real stackH: boardSize + 2 * (Theme.playerCardHeight + gap)
        readonly property real stackY: topInset + Math.round((freeH - stackH) / 2)
        readonly property real boardX: side ? (width - columnW - boardSize - panelW) / 2 + columnW
                                            : (width - boardSize - panelW) / 2
        readonly property real boardY: side ? Math.round((height - boardSize) / 2)
                                            : stackY + Theme.playerCardHeight + gap
        readonly property real cardX: Math.round(boardX + inset)   // stacked: centred, on a whole pixel

        SideCard {
            id: topCard
            isPlayer: page._flipped
            stacked: area.side
            clockFirst: true
            x: area.side ? area.boardX - area.columnW : area.cardX
            y: area.side ? area.boardY + area.inset : area.stackY
            width: area.side ? Theme.playerColumnWidth : area.squaresSize
        }

        Item {
            x: area.boardX
            y: area.boardY
            width: area.boardSize
            height: area.boardSize

            ChessBoard {
                id: chessBoard
                anchors.fill: parent
            }

            // No blocker while the robot thinks: a click or a drag then is a premove (LI-05), and
            // ChessConnector plays nothing else on its turn (canPlayerMove / canPremove). The pointer
            // still says it thinks: busy, not wait, as the board takes a premove meanwhile (a hover
            // handler takes no input). Over a piece that can be premoved its open hand shows instead.
            HoverHandler {
                enabled: ChessConnector.EngineThinking && page.mode !== "robots"   // nothing to wait for there
                cursorShape: Qt.BusyCursor
            }
        }

        // The analysis's evaluation of the position shown (BL-19 step 7), left of the squares: in the gap
        // before the player column, or in the page's margin.
        EvalBar {
            visible: ChessConnector.Analysis.depth !== undefined
            x: area.boardX - 13
            y: area.boardY + area.inset
            width: 10
            height: area.squaresSize
            whitePercent: ChessConnector.ShownAnalysis.whitePercent ?? 50
            evalText: ChessConnector.ShownAnalysis.evalText ?? ""
            whiteAtBottom: chessBoard.angle === 0
        }

        SideCard {
            id: bottomCard
            isPlayer: !page._flipped
            stacked: area.side
            x: area.side ? area.boardX - area.columnW : area.cardX
            y: area.side ? area.boardY + area.inset + area.squaresSize - height
                         : area.boardY + area.boardSize + area.gap
            width: area.side ? Theme.playerColumnWidth : area.squaresSize
        }

        // Wide window: the moves beside the board, as tall as the cards and the board (stacked) or
        // the squares (side).
        Rectangle {
            visible: area.wide
            x: area.boardX + area.boardSize + Theme.s4
            y: area.side ? area.boardY + area.inset : area.stackY + area.inset
            width: Theme.sidePanelWidth
            height: area.side ? area.squaresSize : area.stackH - 2 * area.inset
            radius: Theme.radiusCard
            color: Theme.cardBg
            border.color: Theme.cardStroke

            Loader {   // made when first shown (page._makeMovesPanel)
                anchors.fill: parent
                anchors.margins: 1
                active: page._sidePanelMade
                sourceComponent: MovesPanel {
                    status: page.gameOver ? "" : page.status   // over: the result, at the top
                    reviewText: page.reviewBarText
                    canGoLive: page.reviewText !== ""
                    canPlayFromHere: page.canPlayFromHere
                    result: area.wide && page._resultShown ? resultComponent : null
                    onExportRequested: page.exportPgnRequested()
                    onPlayFromHereClicked: button => page.openFromHereMenu(button)
                    onAnalyseRequested: page.analyse()
                }
            }
        }
    }

    // ── The result: one ResultCard at a time, in the moves panel (wide) or in resultCardLoader (narrow) ──
    Component {
        id: resultComponent
        ResultCard {
            objectName: "resultCard"
            inPanel: area.wide
            resultText: ChessConnector.ResultText
            outcome: page._outcome
            iconName: page._resultIcon
            canRematch: page.canRematch
            canAnalyse: ChessConnector.CanAnalyse && AppInfo.engineFound
            canSeekAgain: ChessConnector.CanSeekAgain
            seeking: Online.current?.seeking ?? false
            ratingChange: ChessConnector.PlayerRatingChange
            onAnalyseRequested: page.analyse()
            onRematchRequested: ChessConnector.rematch()
            onNewGameRequested: page.newGameRequested()
            onNewOpponentRequested: ChessConnector.newOpponent()
            onReviewRequested: page._reviewResult()
            onCloseRequested: page._resultCardClosed = true
        }
    }
    // Over the bottom player card and the sheet's handle, clear of the chat button; away while the sheet is open.
    Loader {
        id: resultCardLoader
        active: !area.wide && page._resultShown && !page._resultCardClosed && !page.sheetOpen
        sourceComponent: resultComponent
        readonly property real room: (page.chatStrip ? chatButton.x - Theme.s2 : page.width - Theme.s4) - Theme.s4
        width: Math.min(560, room)
        x: Theme.s4 + Math.round((room - width) / 2)
        y: parent.height - height - Theme.s2
        z: 5
    }

    // ── The chat (LI-08): its button in the strip, its panel above it ──
    ChatButton {
        id: chatButton
        objectName: "chatButton"
        visible: page.chatStrip
        unread: ChessConnector.ChatUnread
        active: ChessConnector.ChatOpen
        x: page.width - width - Theme.s4 - (page.chatStripRight ? 4 : 0)
        y: area.wide ? page.contentItem.height - height - Theme.s4 : sheet.y - height - Theme.s2
        z: 6
        onClicked: page.toggleChat()
    }

    // BL-46: in a narrow window the open panel can lie over board squares and would swallow a click on one without
    // a word. Then a click anywhere else closes the chat (as the moves sheet's scrim does) instead of doing
    // nothing; where the panel is clear of the squares the board stays playable and nothing is caught.
    readonly property bool chatCoversBoard: chatPopup.visible
        && chatPopup.x < area.x + area.boardX + area.inset + area.squaresSize
        && chatPopup.x + chatPopup.width > area.x + area.boardX + area.inset
        && chatPopup.y < area.y + area.boardY + area.inset + area.squaresSize
        && chatPopup.y + chatPopup.height > area.y + area.boardY + area.inset
    MouseArea {
        objectName: "chatDismiss"
        anchors.fill: parent
        visible: page.chatCoversBoard
        z: 6.5
        onPressed: ChessConnector.ChatOpen = false
    }

    ChatPopup {
        id: chatPopup
        visible: ChessConnector.ChatOpen && page.chatStrip
        width: Math.min(implicitWidth, page.width - 2 * Theme.s4)
        height: Math.min(implicitHeight, Math.max(160, chatButton.y - Theme.s2 - Theme.s2))
        x: chatButton.x + chatButton.width - width
        y: chatButton.y - Theme.s2 - height
        z: 7
        onCloseRequested: ChessConnector.ChatOpen = false
    }

    // ── Narrow window: the moves in a sheet at the bottom ──
    MouseArea {
        anchors.fill: parent
        visible: page.sheetOpen && !area.wide
        onClicked: page.sheetOpen = false
        Rectangle { anchors.fill: parent; color: Theme.scrim }
    }

    Rectangle {
        id: sheet
        visible: !area.wide
        // Wider when the handle's buttons need it (reviewing: Play from here and Back to live).
        width: Math.min(page.width - 2 * Theme.s4,
                        Math.max(area.squaresSize, 360, handleRow.implicitWidth - handleStatus.implicitWidth))
        height: page.sheetOpen ? Math.min(page.height * 0.6, 460) : Theme.sheetHandleHeight
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom }
        radius: Theme.radiusCard
        color: Theme.cardBg
        border.color: Theme.cardStroke
        clip: true

        Behavior on height { enabled: !Theme.reduceMotion; NumberAnimation { duration: Theme.slow; easing.type: Easing.OutCubic } }

        // Square bottom corners: the sheet sits on the window edge.
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: Theme.radiusCard
            color: Theme.cardBg
        }

        AbstractButton {
            id: handle
            width: parent.width
            height: Theme.sheetHandleHeight
            hoverEnabled: true
            Accessible.name: page.sheetOpen ? "Hide moves" : "Show moves"
            onClicked: page.sheetOpen = !page.sheetOpen

            background: Rectangle {
                radius: Theme.radiusCard
                color: handle.hovered ? Theme.cardBgHover : "transparent"
            }
            contentItem: RowLayout {
                id: handleRow
                spacing: Theme.s2
                Label {
                    Layout.leftMargin: Theme.s4
                    text: "Moves"
                    font: Theme.bodyStrong
                }
                Label {
                    text: page.shownMove + (ChessConnector.ShownAnalysis.mark ?? "")
                    font.pixelSize: Theme.body.pixelSize
                    font.features: { "tnum": 1 }
                }
                Label {
                    id: handleStatus
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignRight
                    text: page.reviewText !== "" ? page.reviewText : page.status
                    font: Theme.caption
                    color: Theme.textSecondary
                    elide: Text.ElideRight
                }
                Button {
                    id: handleFromHere
                    objectName: "playFromHereHandleButton"
                    visible: page.canPlayFromHere
                    text: "Play from here"
                    icon.source: Theme.icon("play")
                    onClicked: page.openFromHereMenu(handleFromHere)
                }
                Button {
                    visible: page.reviewText !== ""
                    text: "Back to live"
                    onClicked: ChessConnector.reviewLast()
                }
                // The closed result card again: Rematch, New game.
                Button {
                    objectName: "showResultButton"
                    visible: page._resultHidden && page.reviewText === ""
                    text: "Result"
                    icon.source: Theme.icon(page._resultIcon)
                    onClicked: {
                        page._resultCardClosed = false
                        page.sheetOpen = false   // the card waits while the sheet is open
                    }
                }
                IconImage {
                    Layout.rightMargin: Theme.s4
                    source: Theme.icon("next")
                    sourceSize.width: Theme.iconSizeDense; sourceSize.height: Theme.iconSizeDense
                    color: Theme.textSecondary
                    rotation: page.sheetOpen ? 90 : -90
                    Behavior on rotation { enabled: !Theme.reduceMotion; NumberAnimation { duration: Theme.normal } }
                }
            }
        }

        Loader {
            anchors { top: handle.bottom; left: parent.left; right: parent.right; bottom: parent.bottom }
            active: page._sheetPanelMade   // made when first shown (page._makeMovesPanel)
            visible: sheet.height > Theme.sheetHandleHeight
            sourceComponent: MovesPanel {
                showTitle: false   // the handle says "Moves", the status and the review
                onExportRequested: page.exportPgnRequested()
                onAnalyseRequested: page.analyse()
            }
        }
    }
}
