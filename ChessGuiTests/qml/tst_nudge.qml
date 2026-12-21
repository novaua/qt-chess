import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings, Theme

// LI-28 in the games that are not Lichess's (Lichess's: tst_lichess test_17d / test_17e): the player White who
// hasn't moved for a while is nudged, against the robot (the pieces that can move wiggle, the low-time sound),
// once per game; not the player Black (the robot moves first), not in a two-player game, not with the switch
// "Nudge before my first move" off (Settings, Appearance; on by default).
TestCase {
    id: test
    name: "Nudge"
    when: windowShown

    AppDriver { id: app; test: test }

    property var wiggled: []
    readonly property int wiggledCount: wiggled.length
    function wiggledSquares() { return wiggled.slice().sort((a, b) => a - b) }
    function squares(names) { return names.map(n => app.square(n)).sort((a, b) => a - b) }
    readonly property var whiteMovable: squares(["b1", "g1", "a2", "b2", "c2", "d2", "e2", "f2", "g2", "h2"])
    SignalSpy { id: nudge; signalName: "firstMoveNudge" }
    SignalSpy { id: nudgeSounds; signalName: "played" }

    function initTestCase() {
        app.start()
        app.createFirstProfile("Tester")
    }
    function init() {
        Theme.forceReduceMotion = false   // AppDriver starts with Reduce animations on
        AppSettings.musicEnabled = true
    }
    function cleanup() {
        app.afterTest()
        nudge.target = null
        nudgeSounds.target = null
        Theme.forceReduceMotion = true
        AppSettings.nudgeFirstMove = true
    }
    function cleanupTestCase() { app.stop() }

    // The game page is up: the nudge's delay shortened, the page's pieces watched for a wiggle.
    function watchPage() {
        app.page().firstMoveNudgeMs = 400
        nudge.target = app.page()
        nudge.clear()
        nudgeSounds.target = app.item("gameSounds")
        nudgeSounds.clear()
        tryVerify(() => (app.find("chessPiecesRptr")?.count ?? 0) === 32, 5000, "the pieces")
        wiggled = []
        const pieces = app.item("chessPiecesRptr")
        for (let i = 0; i < pieces.count; ++i) {
            const p = pieces.itemAt(i)
            p.wigglingChanged.connect(() => { if (p.wiggling) test.wiggled = test.wiggled.concat([p.square]) })
        }
    }

    function test_1_settingIsOnByDefaultAndKept() {
        compare(AppSettings.nudgeFirstMove, true, "on by default")
        app.click("settingsButton")
        app.waitForPage("settings")
        app.scrollIntoView("nudgeFirstMoveSwitch")
        const toggle = app.item("nudgeFirstMoveSwitch")
        compare(toggle.checked, true, "shown on")
        app.click("nudgeFirstMoveSwitch")
        tryCompare(toggle, "checked", false, 2000)
        compare(AppSettings.nudgeFirstMove, false)
        app.click("nudgeFirstMoveSwitch")
        tryCompare(toggle, "checked", true, 2000)
        compare(AppSettings.nudgeFirstMove, true)
        app.click("backButton")
        app.waitForPage("home")
    }

    // The player White vs the robot: no clock, no server, and the nudge comes, once.
    function test_2_robotWhite() {
        app.startComputerGame("e2e4 e7e5", 0)
        app.waitBoardIdle()
        watchPage()
        compare(ChessConnector.FirstMoveSeconds, -1, "no time for the first move")
        nudge.wait(5000)
        tryCompare(test, "wiggledCount", Theme.reduceMotion ? 0 : whiteMovable.length, 2000, "White's movable pieces wiggle")
        if (!Theme.reduceMotion)
            compare(wiggledSquares(), whiteMovable)
        verify(nudgeSounds.signalArguments.some(a => a[0] === "lowTime"), "the low-time sound")
        wait(1200)
        compare(nudge.count, 1, "once per game")
        app.leaveToHome()
    }

    // Reduce animations: the sound and the flash, no wiggle.
    function test_3_robotWhiteReduceAnimations() {
        Theme.forceReduceMotion = true
        app.startComputerGame("e2e4 e7e5", 0)
        app.waitBoardIdle()
        watchPage()
        nudge.wait(5000)
        wait(700)
        compare(wiggledSquares(), [], "no wiggle")
        verify(nudgeSounds.signalArguments.some(a => a[0] === "lowTime"), "the sound still")
        app.leaveToHome()
    }

    // The switch off: nothing at all.
    function test_4_switchOff() {
        AppSettings.nudgeFirstMove = false
        app.startComputerGame("e2e4 e7e5", 0)
        app.waitBoardIdle()
        watchPage()
        wait(1500)
        compare(nudge.count, 0, "no nudge")
        compare(wiggledSquares(), [], "no wiggle")
        verify(!nudgeSounds.signalArguments.some(a => a[0] === "lowTime"), "no sound")
        AppSettings.nudgeFirstMove = true
        app.leaveToHome()
    }

    // The player Black: the robot moves first, and the player's own first move has no time and no nudge.
    function test_5_robotBlack() {
        TestRun.setEngine("e2e4 e7e5", 0)
        app.waitForPage("home")
        app.click("computerCard")
        const dialog = app.item("computerDialog")
        tryVerify(() => dialog.opened, 3000, "the vs computer dialog open")
        app.clickIn("computerSide", "computerSide_1")
        app.click("startComputerGameButton")
        app.waitForPage("game", 10000)
        app.waitClosed(dialog)
        tryCompare(ChessConnector, "MoveCount", 1, 5000, "the robot's 1. e4")
        app.waitBoardIdle()
        compare(ChessConnector.PlayerPlaysWhite, false)
        watchPage()
        wait(1500)
        compare(nudge.count, 0, "no nudge for the player Black")
        app.leaveToHome()
    }

    // Two players on one board: no nudge.
    function test_6_twoPlayers() {
        app.startTwoPlayerGame()
        watchPage()
        wait(1500)
        compare(nudge.count, 0, "no nudge in a two-player game")
        app.leaveToHome()
    }
}
