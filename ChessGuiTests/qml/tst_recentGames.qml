import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests

// LI-15: the Online page's Recent games: folded and not asked for, then the last ten of the server's finished
// games, More, one replayed (not kept), Analyse keeps it, a variant that opens on the site, an error and Refresh.
TestCase {
    id: test
    name: "RecentGames"
    when: windowShown

    AppDriver { id: app; test: test }

    readonly property string listed: "GET /api/games/user/testerchess?"

    function initTestCase() {
        app.start()
        app.createFirstProfile("Tester")
        const mated = "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3"
        FakeLichess.addFinishedGame("recent00", "Loser", "black", "f3 e5 g4 Qh4#", mated, "mate", "black", 10)
        FakeLichess.addFinishedGame("recent01", "Housey", "white", "e4 e5", "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2",
                                    "resign", "black", 20, "crazyhouse")
        for (let n = 2; n < 12; ++n)
            FakeLichess.addFinishedGame("recent" + String(n).padStart(2, "0"), "Rival" + n, "white", "e4 e5 Nf3",
                                        "rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2", "resign", "white", 60 * n)
        TestRun.linkLichess(FakeLichess.username)
        tryVerify(() => UserManager.currentAccount.connected, 3000)
    }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function asked() { return FakeLichess.requests.filter(r => r.startsWith(listed)) }
    function shown() { return RecentGames.games.filter(g => app.find("recentGame_" + g.id) !== null).length }
    function openPage() {
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        app.laidOut()
        app.scrollIntoView("recentGamesCard")
        app.clickIn("recentGamesCard", "foldButton")
    }

    function test_1_tenAndMore() {
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        app.laidOut()
        verify(!app.item("recentGamesCard").expanded)
        compare(asked().length, 0, "folded: not asked for")
        app.scrollIntoView("recentGamesCard")
        app.clickIn("recentGamesCard", "foldButton")
        tryVerify(() => shown() === 10, 3000, "the last ten: " + shown())
        const card = app.item("recentGame_lichess-recent00")
        compare(card.title, "Loser (1700)")
        compare(card.waitingText, "You won")
        compare(card.actionText, "Open")
        verify(card.details.indexOf("Rapid 10+5") >= 0, card.details)
        verify(card.details2.indexOf("As Black") >= 0 && card.details2.indexOf("2 moves") >= 0, card.details2)
        compare(app.item("recentGame_lichess-recent01").actionText, "Open on lichess.org")

        app.scrollIntoView("moreRecentGamesButton")
        app.click("moreRecentGamesButton")
        tryVerify(() => shown() === 12, 3000, "the two before them")
        verify(asked()[1].indexOf("&until=") > 0, asked()[1])
        verify(!app.item("moreRecentGamesButton").visible, "no older ones")
    }

    // Opened, it is only looked at; the pages loaded are there when the page is opened again.
    function test_2_openDoesntKeep() {
        app.scrollIntoView("recentGame_lichess-recent00")
        app.clickIn("recentGame_lichess-recent00", "actionButton")
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameMode, "replay")
        tryVerify(() => app.find("review_last") !== null, 5000, "the moves panel")
        app.click("review_last")
        app.waitPiece("h4", "q")
        compare(ChessConnector.OnlineGameUrl.split("/").pop(), "recent00")
        compare(GameLibrary.count, 0, "not kept")
        verify(ChessConnector.CanAnalyse)
        const pgn = ChessConnector.pgn("")
        verify(pgn.indexOf('[TimeControl "600+5"]') > 0 && pgn.indexOf('[WhiteElo "1700"]') > 0 && pgn.indexOf("recent00") > 0, pgn)
        app.leaveToHome()
        compare(GameLibrary.count, 0)
        openPage()
        tryVerify(() => shown() === 12, 3000)
        compare(asked().length, 2, "not asked again")
    }

    function test_3_analyseKeeps() {
        app.scrollIntoView("recentGame_lichess-recent00")
        app.clickIn("recentGame_lichess-recent00", "actionButton")
        app.waitForPage("game", 10000)
        tryVerify(() => app.find("analyseButton")?.visible, 5000)
        app.click("analyseButton")
        compare(GameLibrary.count, 1)
        const kept = GameLibrary.games[0]
        compare(kept.id, "lichess-recent00")
        compare(kept.opponentName, "Loser")
        tryVerify(() => GameLibrary.games[0].analysed, 20000, "analysed")
        tryVerify(() => Object.keys(ChessConnector.Analysis).length > 0, 3000, "and shown on the board")
        app.leaveToHome()
        // From the list it is the kept one now, with its analysis.
        openPage()
        app.scrollIntoView("recentGame_lichess-recent00")
        app.clickIn("recentGame_lichess-recent00", "actionButton")
        app.waitForPage("game", 10000)
        verify(Object.keys(ChessConnector.Analysis).length > 0)
        app.leaveToHome()
        compare(GameLibrary.count, 1)
    }

    function test_4_errorAndRefresh() {
        openPage()
        FakeLichess.refuseGamesList(500)
        app.scrollIntoView("refreshRecentGamesButton")
        app.click("refreshRecentGamesButton")
        tryVerify(() => app.item("recentGamesCard").subtitle.startsWith("Couldn't load your games"), 3000)
        compare(shown(), 12, "the list stays")
        FakeLichess.refuseGamesList(0)
        app.click("refreshRecentGamesButton")
        tryVerify(() => shown() === 10, 3000, "the first page again")
        compare(app.item("recentGamesCard").subtitle.indexOf("Couldn't"), -1)
    }

    // The account unlinked and linked again with the card unfolded: its games are asked for by themselves.
    function test_5_linkedAgain() {
        const before = asked().length
        UserManager.unlinkAccount("lichess")
        tryVerify(() => !app.item("recentGamesCard").visible, 3000)
        TestRun.linkLichess(FakeLichess.username)
        tryVerify(() => asked().length === before + 1, 5000, "asked once more: " + (asked().length - before))
        app.scrollIntoView("recentGamesCard")
        tryVerify(() => shown() === 10, 3000)
    }
}
