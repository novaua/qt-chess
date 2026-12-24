import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// BL-52 step 3: robot vs robot, two FakeUci engines on one line. There is no dialog for it yet (step 4): the games
// start through ChessConnector. Two characters play to mate, watched only, kept but in no statistics; Rematch swaps
// them; the pause, a review and Continue hold the moves; the clock runs only while one thinks; an engine that
// goes away pauses the game, and Go on starts it again.
TestCase {
    id: test
    name: "Robots"
    when: windowShown

    // Merlin gives both mates: Ember, a weak picker, misses about one in thirty (PickWeakMove).
    readonly property string mate: "f2f3 e7e5 g2g4 d8h4"
    readonly property string whiteMate: "e2e4 e7e5 d1h5 b8c6 f1c4 g8f6 h5f7"
    readonly property string line: "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 f8c5 c2c3 d7d6 b1d2 a7a6 h2h3 h7h6 a2a3 b7b5"
    readonly property var ember:  ({ characterId: "ember" })
    readonly property var merlin: ({ characterId: "merlin" })
    property string otherPath: ""
    property string ownAvatar: ""

    AppDriver { id: app; test: test }

    SignalSpy { id: refused; target: ChessConnector; signalName: "gameActionFailed" }
    SignalSpy { id: asked; target: ChessConnector; signalName: "continueWithoutEngine" }

    function initTestCase() { app.start() }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function start(white, black, limitSec) {
        verify(ChessConnector.startRobotsGame(white, black, limitSec ?? 0, 0))
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameMode, "robots")
    }

    function test_01_twoCharactersPlayToMate() {
        app.createFirstProfile("Tester")
        tryCompare(Engines, "state", "ok", 5000)
        ownAvatar = AvatarProvider.playerUrl
        TestRun.setEngine(mate, 0)
        ChessConnector.RobotsSpeed = ChessConnector.FastRobots
        start(ember, merlin)
        compare(ChessConnector.GameTitle, "Ember vs Merlin")
        compare(ChessConnector.PlayerName, "Ember", "White, at the bottom")
        compare(ChessConnector.OpponentName, "Merlin")
        compare(ChessConnector.PlayerPlaysWhite, true)
        verify(AvatarProvider.playerUrl.endsWith("/dragon.png"), AvatarProvider.playerUrl)
        compare(ChessConnector.MovableColor, 0, "nobody can move")

        tryCompare(ChessConnector, "MoveCount", 4, 15000)
        compare(ChessConnector.ResultText, "Merlin wins by checkmate")
        compare(ChessConnector.EngineThinking, false)
        compare(ChessConnector.MovableColor, 0)
        app.waitBoardIdle()

        const kept = GameLibrary.games[0]
        compare(kept.kind, "robots")
        verify(kept.finished)
        compare(kept.whiteName, "Ember")
        compare(kept.blackName, "Merlin")
        compare(kept.ending, "checkmate")
        compare(kept.rated, false)
        compare(GameLibrary.ratedGames, 0)
        compare(UserManager.statistics.length, 0, "nobody played")
        const pgn = ChessConnector.pgn("")
        verify(pgn.indexOf('[White "Ember (') >= 0 && pgn.indexOf('[Black "Merlin (') >= 0, pgn)
        compare(ChessConnector.pgn(kept.id), pgn, "the same from its record")
    }

    function test_02_rematchSwapsThem() {
        TestRun.setEngine(whiteMate, 0)
        ChessConnector.rematch()
        compare(ChessConnector.GameTitle, "Merlin vs Ember")
        compare(ChessConnector.PlayerPlaysWhite, true, "White stays at the bottom")
        tryCompare(ChessConnector, "ResultText", "Merlin wins by checkmate", 15000)
        compare(GameLibrary.games[0].result, "1-0", "as White now")
        compare(GameLibrary.count, 2)
        app.leaveToHome()
        compare(AvatarProvider.playerUrl, ownAvatar, "the player's own avatar is back")
        compare(GameLibrary.count, 2)
    }

    function test_03_theReplayNamesThem() {
        verify(ChessConnector.openGame(GameLibrary.games[0].id))
        app.waitForPage("game", 10000)
        verify(ChessConnector.GameTitle.startsWith("Merlin vs Ember"), ChessConnector.GameTitle)
        compare(ChessConnector.PlayerName, "Merlin")
        verify(AvatarProvider.playerUrl.endsWith("/wizard.png"), "Merlin's: " + AvatarProvider.playerUrl)
        app.leaveToHome()
        compare(AvatarProvider.playerUrl, ownAvatar)
    }

    function test_04_pauseAndGoOn() {
        TestRun.setEngine(line, 0)
        ChessConnector.RobotsSpeed = ChessConnector.NormalRobots   // `line` lasts until test 6 (after it they repeat: a draw)
        start({ level: 2 }, { level: 5 })
        verify(ChessConnector.PlayerName.endsWith(" level 2"), ChessConnector.PlayerName)
        verify(ChessConnector.OpponentName.endsWith(" level 5"), ChessConnector.OpponentName)
        tryVerify(() => ChessConnector.MoveCount >= 2, 10000)
        ChessConnector.pauseRobots(true)
        compare(ChessConnector.RobotsPaused, true)
        const count = ChessConnector.MoveCount
        wait(1500)
        compare(ChessConnector.MoveCount, count, "paused: no move")
        ChessConnector.resignGame()
        compare(ChessConnector.GameResult, "", "nobody can resign for them")
        ChessConnector.pauseRobots(false)
        tryVerify(() => ChessConnector.MoveCount >= count + 2, 10000, "they go on")
    }

    // An earlier move is looked at: the game waits, also for more than one move, and goes on after it.
    function test_05_aReviewHoldsTheGame() {
        ChessConnector.reviewPrev()
        compare(ChessConnector.ReviewMode, true)
        const held = ChessConnector.PlyCount
        wait(2500)   // the answer held, and what would come after it
        compare(ChessConnector.PlyCount, held)
        compare(ChessConnector.ReviewMode, true, "not taken back to the live position")
        ChessConnector.reviewLast()
        tryVerify(() => ChessConnector.MoveCount > held, 10000, "it goes on")
    }

    function test_06_leftAndContinued_Paused() {
        app.leaveToHome()
        compare(GameLibrary.unfinishedCount, 1)
        const white = GameLibrary.unfinishedGames[0].whiteName
        const plies = GameLibrary.unfinishedGames[0].plyCount   // now: the list's entry follows the game
        verify(ChessConnector.continueOnlyGame())
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameMode, "robots")
        compare(ChessConnector.RobotsPaused, true)
        compare(ChessConnector.PlayerName, white)
        compare(ChessConnector.MoveCount, plies)
        wait(1500)
        compare(ChessConnector.MoveCount, plies, "until Go on")
        ChessConnector.pauseRobots(false)
        tryVerify(() => ChessConnector.MoveCount > plies, 10000, "after Go on: " + ChessConnector.MoveCount)
        compare(GameLibrary.unfinishedCount, 1, "the same record")
        app.leaveToHome()
    }

    // One minute each at a slow pace: the pause between the moves isn't taken from their time.
    function test_07_theClockRunsOnlyWhileOneThinks() {
        ChessConnector.RobotsSpeed = ChessConnector.SlowRobots
        start(ember, merlin, 60)
        tryVerify(() => ChessConnector.MoveCount >= 5, 20000)
        ChessConnector.pauseRobots(true)
        const clock = ChessConnector.Clock
        verify(["01:00", "00:59", "00:58"].indexOf(clock.whiteText) >= 0, clock.whiteText)
        verify(["01:00", "00:59", "00:58"].indexOf(clock.blackText) >= 0, clock.blackText)
        compare(clock.whiteRunning || clock.blackRunning, false)
        verify(AvatarProvider.playerUrl.endsWith("/dragon.png") && AvatarProvider.playerUrl !== ownAvatar, "Ember's")
        app.leaveToHome()
        compare(AvatarProvider.playerUrl, ownAvatar, "the player's own again")
        ChessConnector.RobotsSpeed = ChessConnector.FastRobots
    }

    // Black on an engine of its own, whose file goes away before its first move.
    function test_08_anEngineThatFailsPausesTheGame() {
        otherPath = TestRun.copyFakeEngine("other.exe", ["FAKEUCI_NAME=Other 1 (fake)"])
        verify(Engines.add(otherPath))
        tryVerify(() => Engines.gameEngines.length === 2, 15000, "added")
        const other = Engines.gameEngines.find(e => e.name === "Other 1 (fake)").engineId
        TestRun.setEngine(line, 1000)
        start({ level: 3 }, { level: 3, engineId: other })
        compare(ChessConnector.OpponentName, "Other 1 (fake) level 3")
        tryVerify(() => TestRun.removeFile(otherPath), 5000)
        refused.clear()
        tryCompare(ChessConnector, "RobotsPaused", true, 20000)
        compare(ChessConnector.MoveCount, 1)
        compare(refused.count, 1)
        compare(refused.signalArguments[0][0], "Other 1 (fake) level 3 doesn't answer: the game is paused.")

        TestRun.copyFakeEngine("other.exe", ["FAKEUCI_NAME=Other 1 (fake)"])
        ChessConnector.pauseRobots(false)
        tryVerify(() => ChessConnector.MoveCount >= 3, 20000, "started again")
        app.leaveToHome()
    }

    // That engine taken off the list: Continue asks, then the bundled one takes its place; White is as it was.
    function test_08b_continueWithoutOneOfThem() {
        const kept = GameLibrary.unfinishedGames.find(g => g.blackName === "Other 1 (fake) level 3")
        const id = kept.id, white = kept.whiteName
        Engines.remove(Engines.gameEngines.find(e => e.name === "Other 1 (fake)").engineId)
        asked.clear()
        verify(!ChessConnector.continueGame(id))
        compare(asked.count, 1)
        verify(asked.signalArguments[0][1].indexOf("Other 1 (fake) isn't there any more. Continue the game with ") === 0,
               asked.signalArguments[0][1])
        const confirm = app.item("continueWithoutEngineConfirm")
        tryVerify(() => confirm.opened, 3000)
        app.clickIn("continueWithoutEngineConfirm", "acceptButton")
        app.waitForPage("game", 10000)
        app.waitClosed(confirm)
        compare(ChessConnector.PlayerName, white)
        compare(ChessConnector.OpponentName, white, "the bundled engine at level 3 too")
        verify(ChessConnector.pgn("").indexOf('[Black "FakeUci') >= 0, ChessConnector.pgn(""))
        app.leaveToHome()
    }

    function test_09_whatCantPlay() {
        verify(!ChessConnector.startRobotsGame(ember, { characterId: "nobody" }))
        verify(!ChessConnector.startRobotsGame({ level: 0 }, ember))
        compare(ChessConnector.InGame, false)
    }

    // After them a game with a player is as before: their side, their name, their moves.
    function test_10_aGameWithAPlayerAfterThem() {
        app.startComputerGame("e2e4 e7e5", 0)
        compare(ChessConnector.PlayerName, "Tester")
        app.dragPiece("e2", "e4")
        tryCompare(ChessConnector, "MoveCount", 2, 10000)
        app.leaveToHome()
    }
}
