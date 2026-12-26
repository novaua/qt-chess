import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// BL-22: the broadcast turned on in Settings, then what a browser reads: a two-player game, moves, a takeback, its
// end, the game left; a replay; an online game only once it is over; off again.
TestCase {
    id: test
    name: "Broadcast"
    when: windowShown

    AppDriver { id: app; test: test }

    readonly property string startFen: "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

    function initTestCase() {
        app.start()
        app.createFirstProfile("Tester")
        AppSettings.broadcastPort = 0   // any free one
    }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() {
        AppSettings.broadcast = false
        app.stop()
    }

    // { status, text } of an address under the broadcast's.
    function read(path, base) {
        const request = new XMLHttpRequest()
        request.open("GET", (base ?? Broadcast.url) + path)
        request.send()
        tryVerify(() => request.readyState === XMLHttpRequest.DONE, 5000, path)
        return { status: request.status, text: request.responseText, type: request.getResponseHeader("Content-Type") }
    }
    function game() { return JSON.parse(read("api/game").text) }

    function test_1_turnedOnInSettings() {
        compare(Broadcast.url, "", "off by default")
        app.click("settingsButton")
        app.waitForPage("settings", 5000)
        app.laidOut()
        verify(!app.item("broadcastAddress").visible)
        app.scrollIntoView("broadcastSwitch")
        app.click("broadcastSwitch")
        tryVerify(() => Broadcast.url.startsWith("http://127.0.0.1:"), 3000, Broadcast.error)
        tryVerify(() => app.item("broadcastAddress").visible, 1000)
        app.scrollIntoView("broadcastCopyButton")
        app.click("broadcastCopyButton")
        compare(TestRun.clipboardText(), Broadcast.url)
        app.click("backButton")
        app.waitForPage("home", 5000)
        compare(read("").status, 200)
        compare(game().onBoard, false)
        compare(read("fen").status, 404)
        // BL-73: the page's address of each piece
        verify(read("viewer.js").text.includes("'.svg'"))
        verify(!read("").text.includes(".png"), "the tab's icon")
        for (const color of "wb") {
            for (const piece of "KQRBNP") {
                const picture = read("piece/" + color + piece + ".svg")
                compare(picture.status, 200, color + piece)
                compare(picture.type, "image/svg+xml")
                verify(picture.text.startsWith("<svg"), color + piece)
            }
        }
    }

    function test_2_aGame() {
        app.startTwoPlayerGame()
        compare(read("fen").text.trim(), startFen)
        app.clickMove("f2", "f3")
        app.clickMove("e7", "e5")
        app.clickMove("g2", "g4")
        tryCompare(ChessConnector, "MoveCount", 3, 3000)
        let now = game()
        compare(now.white, "Tester")
        compare(now.turn, "black")
        compare(now.moves.join(" "), "f3 e5 g4")
        compare(now.uci.join(" "), "f2f3 e7e5 g2g4")
        compare(now.lastMove.join(), "g2,g4")
        app.waitBoardIdle()
        app.clickMove("d8", "h4")
        tryVerify(() => ChessConnector.GameResult !== "", 3000)
        now = game()
        compare(now.result, "0-1")
        compare(now.resultText, ChessConnector.ResultText)
        compare(now.check, "e1")
        const pgn = read("pgn").text
        verify(pgn.indexOf('[White "Tester"]') >= 0 && pgn.indexOf("Qh4# 0-1") > 0, pgn)

        app.leaveToHome()
        wait(150)   // the changes of a leave are taken together
        now = game()
        compare(now.onBoard, false)
        compare(now.moves.length, 4, "the last game stays")
    }

    // What the player looks at, move by move.
    function test_3_replay() {
        ChessConnector.openGame(GameLibrary.games[0].id)
        app.waitForPage("game", 10000)
        tryVerify(() => app.find("review_next") !== null, 5000)
        compare(game().ply, 0)
        app.click("review_next")
        const now = game()
        compare(now.ply, 1)
        verify(now.replay)
        compare(now.lastMove.join(), "f2,f3")
        compare(now.moves.length, 4)
        app.leaveToHome()
    }

    // Resigned: who won, and the flag on the loser's king, as on the app's board.
    function test_3b_resigned() {
        app.startTwoPlayerGame()
        app.clickMove("e2", "e4")
        app.waitBoardIdle()
        verify(game().flaggedKing === undefined)
        ChessConnector.resignGame()   // Black, who is to move
        const now = game()
        compare(now.result, "1-0")
        compare(now.resultText, ChessConnector.ResultText)
        compare(now.flaggedKing, "e8")
        app.leaveToHome()
    }

    function test_4_onlineOnlyOnceOver() {
        TestRun.linkLichess(FakeLichess.username)
        tryVerify(() => UserManager.currentAccount.connected, 3000)
        const id = "live0001"
        FakeLichess.addOngoingGame(id, "Friend", "white", "e2e4 e7e5", "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2")
        Online.current.refreshOngoingGames()
        tryVerify(() => Online.current.ongoingGames.length === 1, 3000)
        ChessConnector.continueOnlineGame(id)
        app.waitForPage("game", 10000)
        tryVerify(() => ChessConnector.IsOnlineGame, 3000)
        const now = game()
        verify(now.hidden)
        compare(Object.keys(now).sort().join(), "hidden,onBoard", "nothing else of it")
        compare(read("fen").status, 404)
        compare(read("pgn").status, 404)
        FakeLichess.endGame(id, "resign", "white")
        tryVerify(() => ChessConnector.GameResult !== "", 5000)
        compare(game().moves.join(" "), "e4 e5")
        app.leaveToHome()
    }

    // Resign and leave: the game goes right after its result, and is shown all the same.
    function test_5_onlineResignedAndLeft() {
        const id = "live0002"
        FakeLichess.addOngoingGame(id, "Friend", "white", "d2d4 d7d5", "rnbqkbnr/ppp1pppp/8/3p4/3P4/8/PPP1PPPP/RNBQKBNR w KQkq - 0 2")
        Online.current.refreshOngoingGames()
        tryVerify(() => Online.current.ongoingGames.length === 1, 3000)
        ChessConnector.continueOnlineGame(id)
        app.waitForPage("game", 10000)
        tryVerify(() => ChessConnector.IsOnlineGame, 3000)
        verify(game().hidden)
        app.click("homeButton")
        tryVerify(() => app.item("leaveOnlineDialog").opened, 3000, "Leave the game? asked")
        app.clickIn("leaveOnlineDialog", "resignButton")
        app.waitForPage("home", 5000)
        tryVerify(() => !game().onBoard, 3000, "left: told once things settle")
        const now = game()
        verify(!now.hidden)
        compare(now.moves.join(" "), "d4 d5")
        compare(now.result, "0-1")
    }

    function test_6_off() {
        const url = Broadcast.url
        AppSettings.broadcast = false
        tryCompare(Broadcast, "url", "", 1000)
        compare(read("fen", url).status, 0, "nobody answers")
    }
}
