import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// LI-18 step 5b: rookrelay beside Lichess. rookrelay is FakeRookrelay (FakeLichess in rookrelay mode, on
// 127.0.0.1): the profile signs in there as a guest at its address, the Online page switches between the
// two servers, a guest's quick pairing is casual and may be Bullet, and a challenge game is played and kept
// with rookrelay's link. Nothing goes to the other server.
TestCase {
    id: test
    name: "Rookrelay"
    when: windowShown

    AppDriver { id: app; test: test }

    function initTestCase() {
        app.start()
        app.createFirstProfile("Tester")
    }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function rookrelayAccount() { return UserManager.accounts.find(a => a.server === "rookrelay") }
    function waitRequest(request, timeout) {
        tryVerify(() => FakeRookrelay.received(request), timeout ?? 3000,
                  request + " (last: " + FakeRookrelay.requests[FakeRookrelay.requests.length - 1] + ")")
    }

    // The profile's rookrelay row: no browser sign-in, its address, Play as a guest. The guest is linked at
    // that address, and its client plays there: the account, the event stream.
    function test_1_guestAtItsAddress() {
        compare(Online.providers.map(p => p.id).join(","), "lichess,rookrelay", "both plugins, by order")
        app.chooseFromMenu("accountButton", "profileItem")
        app.waitForPage("profile")
        const row = app.item("account-rookrelay")
        verify(row.visible)
        verify(!app.item("link-rookrelay").visible, "no browser sign-in on rookrelay")
        verify(app.item("link-lichess").visible, "Lichess's still there")
        const address = app.item("address-rookrelay")
        verify(address.visible, "its address asked for")
        compare(address.text, "http://127.0.0.1:3000", "the plugin's default")
        address.text = FakeRookrelay.url
        app.scrollIntoView("guest-rookrelay")
        app.click("guest-rookrelay")
        waitRequest("GET /x/health")
        waitRequest("POST /x/guest")
        tryVerify(() => rookrelayAccount()?.connected ?? false, 3000, "linked as a guest")
        compare(rookrelayAccount().username, "Player")
        compare(rookrelayAccount().kind, "guest")
        compare(rookrelayAccount().address, FakeRookrelay.url)
        tryCompare(Online.client("rookrelay").server, "apiUrl", FakeRookrelay.url, 3000, "its client at that address")
        waitRequest("GET /api/account")
        tryCompare(FakeRookrelay, "eventStreamOpen", true, 3000, "its event stream")
        verify(!FakeLichess.received("POST /x/guest") && !FakeLichess.received("GET /api/account"),
               "nothing went to Lichess")
        verify(!UserManager.currentAccount.linked, "the current server is still Lichess, not linked")
        app.click("profileBackButton")
        app.waitForPage("home")
    }

    // The Online page: the switch, Lichess first (not linked), then rookrelay, remembered. A guest has no
    // Rated choice; Bullet and Blitz are tiles like the others there.
    function test_2_serverSwitch() {
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        verify(app.item("serverSwitch").visible, "two servers: the switch")
        compare(Online.current.server.id, "lichess")
        app.click("serverSwitch_1")
        tryCompare(Online.current.server, "id", "rookrelay", 3000)
        compare(AppSettings.onlineServer, "rookrelay", "remembered")
        verify(UserManager.currentAccount.connected, "the guest's account")
        app.scrollIntoView("quickPairingGrid")
        verify(!app.item("quickRated").visible, "no Rated choice for a guest")
        verify(app.item("guestCasual").visible)
        verify(app.item("challengeCard").visible, "the challenge card")
        verify(!app.item("challengeRated").visible, "nor in Challenge a friend (LI-27: rookrelay refuses a guest's)")
        compare(app.item("quickTile_1+0").opacity, 1, "Bullet, as any tile")
        compare(app.item("quickTile_3+0").opacity, 1, "Blitz")
    }

    // A Blitz seek from a guest: casual, to rookrelay only; Cancel closes it.
    function test_3_casualBlitzSeek() {
        compare(AppSettings.quickRated, true, "the setting stays rated (for Lichess)")
        app.click("quickTile_3+0")
        tryVerify(() => FakeRookrelay.seekOpen, 3000, "the seek's request open")
        compare(FakeRookrelay.bodyOf("POST /api/board/seek"), "time=3&increment=0&rated=false&variant=standard")
        verify(!FakeLichess.received("POST /api/board/seek"), "not on Lichess")
        app.click("quickCancelButton")
        tryVerify(() => FakeRookrelay.closedByApp("POST /api/board/seek") === 1, 3000, "the seek closed")
    }

    // A challenge on rookrelay, accepted from Home's bar: the game is rookrelay's (its name in the title, its
    // server for the game page), moves both ways, the end; kept with rookrelay's link, a game page but no analysis.
    function test_4_challengeGame() {
        app.click("onlineBackButton")
        app.waitForPage("home")
        FakeRookrelay.challenge("rrgame01", "Friend", 1500, "white")
        const bar = app.item("challengeBar")
        tryVerify(() => bar.visible, 3000, "the challenge bar")
        app.click("challengeAcceptButton")
        waitRequest("POST /api/challenge/rrgame01/accept")
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameServer.id, "rookrelay")
        compare(ChessConnector.GameTitle, "rookrelay · vs Friend")
        FakeRookrelay.play("rrgame01", "e2e4")
        tryCompare(ChessConnector, "MoveCount", 1, 3000, "1. e4 from rookrelay")
        app.waitBoardIdle()
        app.dragPiece("e7", "e5")
        waitRequest("POST /api/board/game/rrgame01/move/e7e5")
        FakeRookrelay.endGame("rrgame01", "resign", "black")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")

        const kept = GameLibrary.game("rookrelay-rrgame01")
        compare(kept.kind, "online")
        compare(ChessConnector.OnlineGameUrl, FakeRookrelay.url + "/rrgame01")
        app.click("moreButton")
        const gameItem = app.item("lichessGameMenuItem"), analysisItem = app.item("lichessAnalysisMenuItem")
        tryVerify(() => gameItem.menu.opened, 3000, "More")
        verify(gameItem.visible, "Open on its host")
        verify(!analysisItem.visible, "no analysis page on rookrelay")
        gameItem.menu.close()
        tryVerify(() => !gameItem.menu.visible, 3000)
        verify(!FakeLichess.requests.some(r => r.indexOf("rrgame01") >= 0), "nothing of it went to Lichess")
        app.leaveToHome()
    }

    // LI-23: an unfinished game without a clock (an Unlimited challenge): rookrelay lists it as "correspondence",
    // with no time left. It is playable here: its card on the Online page says Continue, which rejoins it.
    function test_4b_noClockGameContinues() {
        FakeRookrelay.addOngoingGame("rrnoclk1", "Friend", "white", "e2e4 e7e5",
                                     "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2")
        FakeRookrelay.setNoClock("rrnoclk1")
        compare(Online.current.server.id, "rookrelay")
        Online.current.refreshOngoingGames()
        tryVerify(() => Online.current.ongoingGames.some(g => g.gameId === "rrnoclk1"), 3000, "the game listed")
        const row = Online.current.ongoingGames.find(g => g.gameId === "rrnoclk1")
        compare(row.speed, "correspondence", "as rookrelay names a game without a clock")
        verify(row.canPlayHere, "playable here")
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        tryVerify(() => app.find("ongoingGame_rrnoclk1") !== null, 3000, "its card")
        app.scrollIntoView("ongoingGame_rrnoclk1")
        const card = app.item("ongoingGame_rrnoclk1")
        compare(card.actionText, "Continue")
        mouseClick(card, card.width / 2, card.height / 2, Qt.RightButton)
        const cont = findChild(card, "gameMenuContinue")
        tryVerify(() => cont.menu.opened, 3000, "the card's menu")
        verify(cont.visible, "Continue in its menu")
        mouseClick(cont)
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameServer.id, "rookrelay")
        compare(ChessConnector.MoveCount, 2, "its two moves")
        app.waitBoardIdle()
        app.clickMove("g1", "f3")
        waitRequest("POST /api/board/game/rrnoclk1/move/g1f3")
        FakeRookrelay.endGame("rrnoclk1", "resign", "black")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")
        app.leaveToHome()
    }

    // LI-24: the token is revoked on rookrelay's site while the Online page is open: the 401 is said at once
    // (the window's message, kept in Recent messages), and the page shows the sign-in expired, as Home does.
    function test_4c_revokedTokenSaid() {
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        compare(Online.current.server.id, "rookrelay")
        verify(UserManager.currentAccount.connected)
        tryCompare(FakeRookrelay, "eventStreamOpen", true, 3000, "its event stream")
        app.scrollIntoView("quickPairingGrid")
        const before = app.recentMessages().length
        FakeRookrelay.revokeToken()
        app.click("quickTile_3+0")   // before the event stream is back: the seek's 401 is the first
        tryVerify(() => UserManager.currentAccount.needsReconnect, 5000, "the 401 heard")
        const text = "Your sign-in to rookrelay (" + Online.current.server.webHost + ") expired: reconnect in your profile"
        tryCompare(app.item("shortMessage"), "text", text, 3000, "said at once")
        compare(app.recentMessages()[0], text, "kept in Recent messages")
        // Review of #277: said once, not again as the seek's failure ("Quick pairing: rookrelay sign-in expired").
        verify(FakeRookrelay.received("POST /api/board/seek"), "the seek was asked")
        wait(700)
        compare(app.recentMessages().length, before + 1, "one message: " + app.recentMessages().join(" | "))
        verify(!app.item("onlineErrorBar").visible, "the page's error bar says nothing more: " + app.item("onlineErrorBar").text)
        const card = app.item("accountCard")
        tryVerify(() => card.visible, 3000, "the page says so")
        verify(card.subtitle.indexOf("expired") >= 0, card.subtitle)
        verify(!app.item("quickPairingGrid").visible, "no quick pairing without a sign-in")
        FakeRookrelay.revokeToken(false)
        app.click("onlineBackButton")
        app.waitForPage("home")
        const home = app.item("onlineCard")
        verify(home.description.indexOf("rookrelay sign-in expired") >= 0, home.description)
    }

    // Back to Lichess on the Online page: remembered too.
    function test_5_backToLichess() {
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        compare(Online.current.server.id, "rookrelay", "the last one chosen")
        app.click("serverSwitch_0")
        tryCompare(Online.current.server, "id", "lichess", 3000)
        compare(AppSettings.onlineServer, "lichess")
        verify(!UserManager.currentAccount.connected, "Lichess isn't linked")
        app.click("onlineBackButton")
        app.waitForPage("home")
    }
}
