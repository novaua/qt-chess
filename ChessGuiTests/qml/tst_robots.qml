import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings, Theme

// BL-52: robot vs robot, two FakeUci engines on one line. Tests 01-10 start the games through ChessConnector, 11 on
// as a user does (the setting, Home's card, the setup, Pause and Speed, the Games page). Two characters play to mate, watched only, kept but in no statistics; Rematch swaps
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
        AppSettings.robotsSpeed = ChessConnector.FastRobots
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

    // Three minutes each, 3 s from move to move: the pause between the moves isn't taken from their time.
    function test_07_theClockRunsOnlyWhileOneThinks() {
        AppSettings.robotsSpeed = ChessConnector.NormalRobots
        start(ember, merlin, 180)
        tryVerify(() => ChessConnector.MoveCount >= 5, 20000)
        ChessConnector.pauseRobots(true)
        const clock = ChessConnector.Clock
        verify(["03:00", "02:59", "02:58"].indexOf(clock.whiteText) >= 0, clock.whiteText)
        verify(["03:00", "02:59", "02:58"].indexOf(clock.blackText) >= 0, clock.blackText)
        compare(clock.whiteRunning || clock.blackRunning, false)
        verify(AvatarProvider.playerUrl.endsWith("/dragon.png") && AvatarProvider.playerUrl !== ownAvatar, "Ember's")
        app.leaveToHome()
        compare(AvatarProvider.playerUrl, ownAvatar, "the player's own again")
        AppSettings.robotsSpeed = ChessConnector.FastRobots
    }

    // Black on an engine of its own, whose file goes away before its first move.
    function test_08_anEngineThatFailsPausesTheGame() {
        otherPath = TestRun.copyFakeEngine("other", ["FAKEUCI_NAME=Other 1 (fake)"])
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

        TestRun.copyFakeEngine("other", ["FAKEUCI_NAME=Other 1 (fake)"])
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
        compare(ChessConnector.PlayerName, white + " (White)")
        compare(ChessConnector.OpponentName, white + " (Black)", "the bundled engine at level 3 too")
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

    // ── The UI (step 4) ──
    function setup() { return app.item("robotsDialog") }
    function seatText(seat, name) { return test.findChild(app.item(seat), name).text }
    function openSetup() {
        app.click("robotsCard")
        tryVerify(() => app.find("robotsDialog")?.opened ?? false, 3000, "the setup open")
        app.laidOut()
    }

    function test_11_theSettingGivesHomeItsCard() {
        compare(AppSettings.robotGames, true, "on by default")
        verify(app.item("robotsCard").visible)
        app.click("settingsButton")
        app.waitForPage("settings")
        app.scrollIntoView("robotGamesSwitch")
        app.click("robotGamesSwitch")
        compare(AppSettings.robotGames, false)
        keyClick(Qt.Key_Escape)
        app.waitForPage("home")
        verify(!app.item("robotsCard").visible)
        AppSettings.robotGames = true
        verify(app.item("robotsCard").visible)
        app.laidOut()
        const cards = app.item("gamesCard").parent
        fuzzyCompare(app.item("gamesCard").width, cards.width, 1, "the fifth card: the whole last row")
    }

    // Ember and Merlin at first; each side is chosen on its own, the swap changes them over; Cancel keeps nothing.
    function test_12_theSetup() {
        openSetup()
        compare(seatText("whiteSeat", "seatName"), "Ember")
        compare(seatText("blackSeat", "seatName"), "Merlin")
        verify(app.item("whiteRobot").visible && !app.item("blackRobot").visible)
        app.clickIn("whiteRobot", "character_foxy")
        compare(seatText("whiteSeat", "seatName"), "Foxy")
        verify(test.findChild(app.item("whiteRobot"), "characterNote").text.indexOf("rated") < 0, "nobody's game to rate")

        app.click("blackSeat")
        verify(!app.item("whiteRobot").visible && app.item("blackRobot").visible)
        app.clickIn("blackRobot", "computerOpponents_0")
        compare(seatText("blackSeat", "seatDetail"), "Level 5 · " + ChessConnector.Levels[4].name)
        compare(seatText("whiteSeat", "seatName"), "Foxy", "White's is its own")

        app.click("swapRobotsButton")
        compare(seatText("blackSeat", "seatName"), "Foxy")
        compare(seatText("whiteSeat", "seatDetail"), "Level 5 · " + ChessConnector.Levels[4].name)
        keyClick(Qt.Key_Escape)
        app.waitClosed(setup())
        compare(AppSettings.robotsWhite, "", "cancelled: nothing remembered")
    }

    // The levels help opens from here too, and picks the level of the side shown.
    function test_13_theLevelsHelp() {
        openSetup()
        app.click("blackSeat")
        app.clickIn("blackRobot", "computerOpponents_0")
        setup().levelsHelpRequested()
        const help = app.item("levelsHelp")
        tryVerify(() => help.opened, 3000)
        verify(help.selectable)
        compare(help.currentLevel, 5)
        help.levelPicked(2)
        tryVerify(() => setup().opened, 3000, "back in the setup")
        app.waitClosed(help)
        compare(seatText("blackSeat", "seatDetail"), "Level 2 · " + ChessConnector.Levels[1].name)
        compare(seatText("whiteSeat", "seatName"), "Ember")
        keyClick(Qt.Key_Escape)
        app.waitClosed(setup())
    }

    // Ember against level 4: watched with Pause / Go on (the button, P) and Speed; no Resign, takeback or draw.
    function test_14_theBoard() {
        TestRun.setEngine(line, 0)
        openSetup()
        app.click("blackSeat")
        app.clickIn("blackRobot", "computerOpponents_0")
        setup().pickLevel(4)
        app.click("startRobotsGameButton")
        app.waitForPage("game", 10000)
        app.waitClosed(setup())
        compare(ChessConnector.GameMode, "robots")
        compare(JSON.parse(AppSettings.robotsWhite).characterId, "ember")
        compare(JSON.parse(AppSettings.robotsBlack).level, 4)
        // Black's card explains its own level, on its own engine.
        compare(ChessConnector.Robots[1].engineId, "bundled")
        app.item("opponentCard").avatarClicked()
        const help = app.item("levelsHelp")
        tryVerify(() => help.opened, 3000)
        compare(help.currentLevel, 4)
        compare(help.engine.engineId, "bundled")
        verify(!help.selectable)
        help.accept()
        app.waitClosed(help)
        compare(help.robot, null)
        compare(app.item("undoButton").visible, false)
        compare(app.item("drawButton").visible, false)
        compare(app.item("resignButton").visible, false)

        const white = app.item("playerCard"), black = app.item("opponentCard")
        compare(white.name, "Ember")
        verify(white.detail !== "", "its strength")
        compare(black.name.indexOf("level"), -1, "the engine's name; its level is beside it: " + black.name)
        verify(black.detail.startsWith("Level 4"), black.detail)

        app.chooseFromMenu("robotsSpeedButton", "robotsSpeed_2")
        compare(AppSettings.robotsSpeed, 2)
        compare(ChessConnector.RobotsSpeed, ChessConnector.FastRobots)
        tryVerify(() => ChessConnector.MoveCount >= 2, 15000)

        app.click("robotsPauseButton")
        compare(ChessConnector.RobotsPaused, true)
        compare(app.item("robotsPauseButton").text, "Go on")
        compare(app.page().status, "Paused")
        const count = ChessConnector.MoveCount
        app.dragPiece("a2", "a3")
        compare(ChessConnector.MoveCount, count, "nobody moves for them")
        wait(1200)
        compare(ChessConnector.MoveCount, count)
        keyClick(Qt.Key_P)
        compare(ChessConnector.RobotsPaused, false)
        tryVerify(() => ChessConnector.MoveCount > count, 10000, "they go on")
        app.leaveToHome()
    }

    // The next setup offers the last choices. To mate: the result says who won, New game opens this setup.
    function test_15_theResult() {
        TestRun.setEngine(mate, 0)
        openSetup()
        compare(seatText("whiteSeat", "seatName"), "Ember")
        compare(seatText("blackSeat", "seatDetail"), "Level 4 · " + ChessConnector.Levels[3].name)
        app.clickIn("whiteRobot", "computerOpponents_1")
        app.click("blackSeat")
        app.clickIn("blackRobot", "computerOpponents_1")
        app.clickIn("blackRobot", "character_merlin")
        app.click("startRobotsGameButton")
        app.waitForPage("game", 10000)
        tryCompare(ChessConnector, "ResultText", "Merlin wins by checkmate", 20000)
        tryVerify(() => app.find("resultCard")?.visible, 5000, "the result")
        compare(app.item("resultHeadline").text, "Merlin wins by checkmate", "nobody at the board: no You won")
        compare(app.item("robotsPauseButton").visible, false)
        compare(app.item("robotsSpeedButton").visible, false)
        app.waitClosed(setup())
        keyClick(Qt.Key_N, Qt.ControlModifier)
        tryVerify(() => setup().opened, 3000, "New game: this setup again")
        compare(seatText("blackSeat", "seatName"), "Merlin")
        keyClick(Qt.Key_Escape)
        app.waitClosed(setup())
        app.leaveToHome()
    }

    // Games: the filter Robots and the card's words; still there with the setting off.
    function test_16_theGamesPage() {
        AppSettings.robotGames = false
        app.click("gamesCard")
        app.waitForPage("library")
        app.click("gamesFilter_5")
        const count = GameLibrary.games.filter(g => g.kind === "robots").length
        compare(app.page()._games.length, count)
        const card = app.item("gameCard_0")
        compare(card.title, "Ember vs Merlin")
        compare(card.waitingText, "Black won")
        compare(card.details, "Robot vs robot")
        verify(app.item("gamesSummary").text.endsWith(", and the last 20 between robots"), app.item("gamesSummary").text)
        app.click("backButton")
        app.waitForPage("home")
        verify(!app.item("robotsCard").visible, "the card is gone, the games stay")
    }

    // The same robot on both sides: its colour tells who is thinking and who won; the card names the engine.
    function test_17_theSameRobotTwice() {
        TestRun.setEngine(mate, 0)
        start(merlin, merlin)
        compare(ChessConnector.PlayerName, "Merlin (White)")
        compare(ChessConnector.OpponentName, "Merlin (Black)")
        compare(app.item("playerCard").name, "Merlin")
        verify(app.item("playerCard").detail.endsWith(" · " + ChessConnector.Robots[0].engineName), app.item("playerCard").detail)
        tryCompare(ChessConnector, "ResultText", "Merlin (Black) wins by checkmate", 20000)
        compare(GameLibrary.games[0].whiteName, "Merlin")
        app.leaveToHome()
    }

    // A Bullet clock (under 3 minutes for 40 moves): Fast, whatever the speed of the other games; chosen apart from it.
    function test_18_bulletIsFast() {
        TestRun.setEngine(line, 0)
        AppSettings.robotsSpeed = ChessConnector.SlowRobots
        start(ember, merlin, 180)
        verify(!ChessConnector.RobotsBullet, "3+0 is Blitz")
        compare(ChessConnector.RobotsSpeed, ChessConnector.SlowRobots)
        app.leaveToHome()
        start(ember, merlin, 60)
        verify(ChessConnector.RobotsBullet)
        compare(ChessConnector.RobotsSpeed, ChessConnector.FastRobots)
        app.chooseFromMenu("robotsSpeedButton", "robotsSpeed_1")
        compare(ChessConnector.RobotsSpeed, ChessConnector.NormalRobots)
        compare(AppSettings.robotsBulletSpeed, ChessConnector.NormalRobots)
        compare(AppSettings.robotsSpeed, ChessConnector.SlowRobots, "the other games' as it was")
        app.leaveToHome()
        compare(ChessConnector.RobotsSpeed, ChessConnector.SlowRobots)
    }
}
