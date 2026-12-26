import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// LI-18 step 5b: rookrelay beside Lichess. rookrelay is FakeRookrelay (FakeLichess in rookrelay mode, on
// 127.0.0.1): the profile signs in there as a guest at its address, the Online page switches between the
// two servers, a guest's quick pairing is casual and may be Bullet, and a challenge game is played and kept
// with rookrelay's link. Nothing goes to the other server. LI-21: signed in to both, Home shows both servers'
// challenges and games (test_4c).
TestCase {
    id: test
    name: "Rookrelay"
    when: windowShown

    AppDriver { id: app; test: test }
    SignalSpy { id: sounds; signalName: "played" }   // GameSounds' (test_4c)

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
        // Each a line until Connect… is clicked (BL-64).
        verify(app.item("connect-lichess").visible && !app.item("link-lichess").visible, "Lichess's still there")
        verify(!app.item("address-rookrelay").visible && !app.item("guest-rookrelay").visible, "folded")
        app.scrollIntoView("connect-rookrelay")
        app.click("connect-rookrelay")
        app.laidOut()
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
        tryVerify(() => app.item("disconnect-rookrelay").visible, 3000, "the linked account's buttons")
        verify(!app.item("openProfile-rookrelay").visible, "a guest has no page (LI-32)")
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
        verify(!app.item("quickAllowBots").visible && !app.find("quickTile_any_blitz"), "Lichess has neither (LI-40)")
        app.click("serverSwitch_1")
        tryCompare(Online.current.server, "id", "rookrelay", 3000)
        compare(AppSettings.onlineServer, "rookrelay", "remembered")
        verify(UserManager.currentAccount.connected, "the guest's account")
        app.scrollIntoView("quickPairingGrid")
        verify(!app.item("quickRated").visible, "no Rated choice for a guest")
        verify(app.item("guestCasual").visible)
        verify(app.item("quickTile_any_any").visible, "any clock (LI-40)")
        verify(app.item("challengeCard").visible, "the challenge card")
        app.openChallengeCard()
        verify(app.item("challengeButton").visible)
        verify(!app.item("challengeRated").visible, "nor in Challenge a friend (LI-27: rookrelay refuses a guest's)")
        app.scrollIntoView("quickPairingGrid")
        verify(!app.item("fastOnWebButton").visible, "every speed here")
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

    // LI-40: "Allow bots" (a guest is always casual) and any clock of a speed go to /x/seek; "Any blitz" opens the 3+2 game
    // it meets. New opponent seeks the same again.
    function test_3_1_quickPairingWishes() {
        const bots = app.item("quickAllowBots")
        verify(bots.visible && bots.enabled && !bots.checked, "off at first")
        app.scrollIntoView("quickAllowBots")
        app.click("quickAllowBots")
        verify(bots.checked && AppSettings.quickBots, "remembered")
        app.scrollIntoView("quickTile_any_any")
        app.click("quickTile_any_blitz")
        tryVerify(() => FakeRookrelay.seekOpen, 3000, "the seek's request open")
        compare(FakeRookrelay.bodyOf("POST /x/seek"), "speed=blitz&rated=false&allowBots=true")
        verify(app.item("quickTile_any_blitz").isSeeking, "its tile waits")
        verify(!bots.enabled, "no change while it waits")
        verify(app.item("seekIndicator").seekText === "Any blitz · Casual · Bots allowed", app.item("seekIndicator").seekText)
        FakeRookrelay.pairSeek("rrany001", "Stranger", 3, 2)
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameTitle, "Viger Chess · vs Stranger")
        FakeRookrelay.endGame("rrany001", "resign", "white")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")
        ChessConnector.newOpponent()
        tryVerify(() => FakeRookrelay.seekOpen, 3000, "the same seek again")
        compare(FakeRookrelay.bodyOf("POST /x/seek"), "speed=blitz&rated=false&allowBots=true")
        Online.current.cancelSeek()
        app.leaveToHome()

        // Without a wish the Board API's path, as before.
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        verify(app.item("quickAllowBots").checked, "remembered")
        AppSettings.quickBots = false
        verify(!app.item("quickAllowBots").checked)
        app.scrollIntoView("quickPairingGrid")
    }

    // LI-40: who else is waiting. A 3+0 search joins the 5+0 one (after one that is gone); a widened one says "Any blitz".
    function test_3_2_nearSeeks() {
        FakeRookrelay.addNearSeek("gone-1", "Late", 3, 2, "")
        FakeRookrelay.addNearSeek("near_2", "Neighbour", 5, 0, "rrnear01")
        app.click("quickTile_3+0")
        tryVerify(() => app.find("nearSeekPlay_near_2")?.visible, 5000, "the two others are listed")
        app.scrollIntoView("nearSeekPlay_gone-1")
        app.click("nearSeekPlay_gone-1")
        tryVerify(() => app.item("onlineErrorBar").visible, 3000, "it is gone: said")
        verify(Online.current.seeking, "the search waits on")
        tryCompare(Online.current, "seekNearAction", "", 3000)
        app.scrollIntoView("nearSeekPlay_near_2")
        app.click("nearSeekPlay_near_2")
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameTitle, "Viger Chess · vs Neighbour")
        compare(Online.current.seekNearby.length, 0)
        FakeRookrelay.endGame("rrnear01", "resign", "white")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")
        ChessConnector.newOpponent()
        tryVerify(() => FakeRookrelay.seekOpen, 3000)
        compare(FakeRookrelay.bodyOf("POST /api/board/seek"), "time=3&increment=0&rated=false&variant=standard", "the clock asked for, not the one met")
        Online.current.cancelSeek()
        app.leaveToHome()

        app.click("onlineCard")
        app.waitForPage("online", 5000)
        app.scrollIntoView("quickPairingGrid")
        app.click("quickTile_3+0")
        tryVerify(() => app.find("widenSeekButton")?.visible, 5000)
        app.scrollIntoView("widenSeekButton")
        compare(app.item("widenSeekButton").text, "Any blitz")
        app.click("widenSeekButton")
        tryVerify(() => app.item("quickTile_any_blitz").isSeeking, 3000, "its tile waits now")
        verify(FakeRookrelay.received("POST /x/seek/own-Seek_01/widen"))
        verify(!app.item("widenSeekButton").visible, "once")
        FakeRookrelay.pairSeek("rrnear02", "Stranger", 5, 3)
        app.waitForPage("game", 10000)
        FakeRookrelay.endGame("rrnear02", "resign", "white")
        tryVerify(() => app.find("resultCard")?.visible, 3000)
        app.leaveToHome()
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        app.scrollIntoView("quickPairingGrid")
    }

    // LI-34: a name in another alphabet is challenged here (escaped in the path), and is no name on Lichess.
    function test_3a_nameInAnotherAlphabet() {
        const name = "\u041E\u043B\u044C\u0433\u0430"   // Olga in Cyrillic
        verify(!Online.client("lichess").isUsername(name), "not on Lichess")
        app.openChallengeCard()
        app.scrollIntoView("challengeTimeType")
        app.clickIn("online", "challengeTimeType_0")   // Unlimited
        const field = app.item("challengeOpponent")
        field.text = "two words"
        verify(!app.item("challengeButton").enabled, "still refused")
        field.text = name
        verify(app.item("challengeButton").enabled, "a name here")
        app.scrollIntoView("challengeButton")
        app.click("challengeButton")
        waitRequest("POST /api/challenge/%D0%9E%D0%BB%D1%8C%D0%B3%D0%B0")
        const dialog = app.item("challengeDialog")
        tryVerify(() => dialog.opened, 3000, "waiting for the answer")
        FakeRookrelay.declineSent()
        app.waitClosed(dialog)
        field.text = ""
    }

    // LI-39: "Play a bot": none, no card; loaded as the page opens, free ones first. A guest's two clicks start a 5+3
    // game, casual. A bot needs a clock.
    function test_3b_playABot() {
        verify(!app.item("botsCard").visible, "no bots online: no card")
        app.click("onlineBackButton")
        app.waitForPage("home")
        FakeRookrelay.addBot("Ada-bot", 3, true)
        FakeRookrelay.addBot("Dmitri-bot", 1, false, true)
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        tryVerify(() => app.item("botsCard").visible, 3000, "the bots")
        compare(Online.current.bots.map(b => b.name).join(","), "Dmitri-bot,Ada-bot", "the free one first")
        compare(app.item("bot_Ada-bot").Accessible.description, "Level 3 · in a game")
        compare(app.item("bot_Dmitri-bot").Accessible.description, "Level 1")

        app.scrollIntoView("bot_Dmitri-bot")
        app.click("bot_Dmitri-bot")
        const button = app.item("challengeButton")
        compare(app.item("challengeOpponent").text, "Dmitri-bot")
        compare(button.text, "Challenge Dmitri-bot")
        tryVerify(() => {
            const y = button.mapToItem(app.item("online"), 0, 0).y
            return y > 0 && y + button.height <= app.item("online").height
        }, 3000, "its button is in view")
        app.scrollIntoView("challengeTimeType")
        app.clickIn("online", "challengeTimeType_0")
        verify(app.item("botNeedsClock").visible, "no game without a clock")
        verify(!button.enabled)
        app.scrollIntoView("bot_Dmitri-bot")
        app.click("bot_Dmitri-bot")   // the card is open already: the clock is back, the button in view
        verify(button.enabled)
        verify(!app.item("challengeRated").visible, "a guest plays casual")
        verify(!FakeRookrelay.received("GET /api/user/Dmitri-bot"), "so nothing is asked about rated games")
        // An account in the guest's place, the bot already named: asked now, and again with each list.
        FakeRookrelay.setBotRated("Dmitri-bot", true)
        TestRun.setRookrelayKind("user")
        tryVerify(() => app.item("challengeRated").visible, 3000, "an account may ask this bot for a rated game")
        FakeRookrelay.setBotRated("Dmitri-bot", false)
        Online.current.loadBots()   // the card's Refresh
        tryVerify(() => !app.item("challengeRated").visible, 3000, "not any more")
        TestRun.setRookrelayKind("guest")
        app.scrollIntoView("challengeButton")
        wait(300)
        app.click("challengeButton")
        waitRequest("POST /api/challenge/Dmitri-bot")
        const body = FakeRookrelay.bodyOf("POST /api/challenge/Dmitri-bot")
        verify(body.startsWith("clock.limit=300&clock.increment=3&rated=false&"), body)
        tryVerify(() => app.item("challengeDialog").opened, 3000, "waiting for the bot")
        FakeRookrelay.acceptSent()
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameTitle, "Viger Chess · vs Dmitri-bot")
        FakeRookrelay.endGame(ChessConnector.OnlineGameUrl.split("/").pop(), "resign", "white")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")
        app.leaveToHome()
        FakeRookrelay.clearBots()
        app.click("onlineCard")
        app.waitForPage("online", 5000)
        tryVerify(() => !app.item("botsCard").visible, 3000, "gone")
    }

    // LI-41: who is online, loaded as the page opens; "Watch on Viger Chess" opens the game its TV shows at the click.
    function test_3c_onlineNowAndTv() {
        const line = app.item("onlineNow"), watch = app.item("watchTvButton"), page = app.item("online")
        tryCompare(line, "text", "1 person online", 3000)
        verify(!watch.visible, "no games")
        FakeRookrelay.setOnlineNow(12, 7, 3, "tvGame01")
        Online.current.loadOnlineNow()
        tryCompare(line, "text", "12 people and 7 bots online · 3 games", 3000)
        verify(watch.visible)
        compare(watch.text, "Watch on Viger Chess")
        const opened = []
        page.openLink = url => opened.push(url)
        app.scrollIntoView("watchTvButton")
        app.click("watchTvButton")
        tryVerify(() => opened.length === 1, 3000, "its page")
        compare(opened[0], FakeRookrelay.url + "/tvGame01?tv")
        FakeRookrelay.setOnlineNow(12, 7, 3, "")   // over meanwhile
        tryVerify(() => watch.enabled, 3000)
        app.click("watchTvButton")
        tryVerify(() => app.item("onlineErrorBar").visible, 3000, "said")
        compare(opened.length, 1)
        app.item("onlineErrorBar").visible = false
        verify(!FakeLichess.received("GET /x/online") && !FakeLichess.received("GET /x/theme"), "nothing asked of Lichess")
    }

    // LI-41: Automatic follows the site's look, asked for on connecting and each hour; until an answer, or with
    // a name this version doesn't have, it goes by the date; a later call without one changes nothing. A look chosen by hand stays.
    function test_3d_theSitesLook() {
        verify(FakeRookrelay.received("GET /x/theme"), "asked on connecting")
        compare(AppSettings.look, "auto")
        compare(Theme.look, "classic", "no answer: by the date")
        FakeRookrelay.setSiteTheme("icy")
        Online.refreshSiteTheme()
        tryCompare(Theme, "look", "icy", 3000)
        compare(Online.siteThemeServer, "Viger Chess")
        AppSettings.look = "christmas"
        compare(Theme.look, "christmas", "chosen by hand")
        AppSettings.look = "auto"
        compare(Theme.look, "icy")
        FakeRookrelay.setSiteTheme("easter")
        Online.refreshSiteTheme()
        tryCompare(Theme, "look", "classic", 3000)
        FakeRookrelay.setSiteTheme("christmas")
        Theme.clock = () => new Date(2026, 5, 2)   // the next day
        tryCompare(Theme, "look", "christmas", 3000)
        const asked = () => FakeRookrelay.requests.filter(r => r === "GET /x/theme").length
        const before = asked()
        FakeRookrelay.setSiteTheme("")
        Theme.clock = () => new Date(2026, 5, 2, 1)   // an hour later
        tryVerify(() => asked() > before, 3000, "asked again")
        wait(200)
        compare(Theme.look, "christmas", "no answer: the look stays")
        FakeRookrelay.setSiteTheme("classic")
        Theme.clock = () => new Date(2026, 5, 1)
        tryCompare(Theme, "look", "classic", 3000)
    }

    // A challenge on rookrelay, accepted from Home's bar: the game is rookrelay's (its name in the title, its
    // server for the game page), moves both ways, the end; kept with rookrelay's link, a game page but no analysis.
    // LI-30: its chat, the player a guest: the nine phrases only (all of them, kept), typing off; the opponent's line
    // is told by its side.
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
        compare(ChessConnector.GameTitle, "Viger Chess · vs Friend", "its name, LI-31")
        verify(ChessConnector.ChatAvailable, "Viger Chess has chat (LI-30)")
        verify(ChessConnector.ChatPhrasesOnly, "the player is a guest")
        compare(ChessConnector.ChatPhrases.length, 9, "all nine phrases")
        app.click("chatButton")
        tryVerify(() => app.item("chatPopup").visible, 3000, "the chat window")
        verify(!app.item("chatInput").enabled, "nothing typed with a guest")
        compare(app.item("chatInput").placeholderText, "With a guest, only these phrases can be sent")
        ChessConnector.sendChat("hi there")
        app.click("chatPhrase-0")
        waitRequest("POST /api/board/game/rrgame01/chat")
        compare(FakeRookrelay.bodyOf("POST /api/board/game/rrgame01/chat"), "room=player&text=Hello", "only the phrase went")
        tryVerify(() => app.item("chatList").count === 1, 3000, "Hello, once: its echo matched")
        compare(ChessConnector.ChatPhrases.length, 9, "the phrases stay once one is said")
        app.click("chatPhrase-1")
        tryVerify(() => FakeRookrelay.chatLines("rrgame01") === 2, 3000, "Good luck after Hello")
        ChessConnector.ChatOpen = false
        tryVerify(() => !app.item("chatPopup").visible, 3000)
        FakeRookrelay.say("rrgame01", "Friend", "Have fun!")
        tryCompare(ChessConnector, "ChatUnread", 1, 3000, "the opponent's line, by its side")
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
        verify(app.item("opponentProfileMenuItem").visible, "the opponent has an account: their page (LI-32)")
        compare(ChessConnector.OpponentProfileUrl, FakeRookrelay.url + "/@/Friend")
        gameItem.menu.close()
        tryVerify(() => !gameItem.menu.visible, 3000)
        verify(!FakeLichess.requests.some(r => r.indexOf("rrgame01") >= 0), "nothing of it went to Lichess")
        app.leaveToHome()
    }

    // BL-47: Leave the game? Resign before both sides have moved. rookrelay refuses a resign then ("Nobody has
    // moved yet. Abort the game instead."), so the app aborts: the game ends and Home opens.
    function test_4a_leaveBeforeAMove() {
        FakeRookrelay.setProfile("Player", true) // LI-30: two accounts: any text, lichess.org's phrase groups
        FakeRookrelay.challenge("rrgame02", "Friend", 1500, "white")
        tryVerify(() => app.item("challengeBar").visible, 3000, "the challenge bar")
        app.click("challengeAcceptButton")
        app.waitForPage("game", 10000)
        compare(ChessConnector.MoveCount, 0)
        verify(!ChessConnector.ChatPhrasesOnly, "two accounts")
        compare(ChessConnector.ChatPhrases, ["Hello", "Good luck", "Have fun!", "You too!"])
        FakeRookrelay.setProfile("Player", false)
        app.click("homeButton")
        const dialog = app.item("leaveOnlineDialog")
        tryVerify(() => dialog.opened, 3000, "Leave the game? asked")
        app.clickIn("leaveOnlineDialog", "resignButton")
        waitRequest("POST /api/board/game/rrgame02/abort")
        verify(!FakeRookrelay.received("POST /api/board/game/rrgame02/resign"), "no resign was sent")
        app.waitForPage("home", 5000)
        app.waitClosed(dialog)
        compare(FakeRookrelay.status("rrgame02"), "aborted")
    }

    // LI-32: against a guest there is no "Open opponent's profile". The kept game against an account, replayed,
    // has it.
    function test_4a2_opponentProfile() {
        FakeRookrelay.setProfile("Friend", false)
        FakeRookrelay.challenge("rrgame03", "Friend", 1500, "white")
        tryVerify(() => app.item("challengeBar").visible, 3000, "the challenge bar")
        app.click("challengeAcceptButton")
        app.waitForPage("game", 10000)
        FakeRookrelay.setProfile("Friend", true)
        compare(ChessConnector.GameServer.id, "rookrelay")
        compare(ChessConnector.OpponentProfileUrl, "", "a guest has no page")
        app.click("moreButton")
        const profileItem = app.item("opponentProfileMenuItem")
        tryVerify(() => profileItem.menu.opened, 3000, "More")
        verify(!profileItem.visible, "no profile item")
        profileItem.menu.close()
        tryVerify(() => !profileItem.menu.visible, 3000)
        FakeRookrelay.endGame("rrgame03", "resign", "black")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")
        app.leaveToHome()

        verify(ChessConnector.openGame("rookrelay-rrgame01"), "the kept game")
        app.waitForPage("game", 10000)
        compare(ChessConnector.OpponentProfileUrl, FakeRookrelay.url + "/@/Friend", "kept with the game")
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

    // LI-33: a game rejoined after a draw offer and a takeback request: Viger Chess tells both limits, so the
    // buttons are off instead of asking and being refused. Our next move brings the takeback back, the ply the
    // draw; a request of ours turns the takeback off again, and Ctrl+Z's call sends no second one.
    function test_4b2_drawAndTakebackLimits() {
        FakeRookrelay.addOngoingGame("rrlimit1", "Friend", "white", "e2e4 e7e5",
                                     "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2")
        FakeRookrelay.setOfferLimits("rrlimit1", 4, true)
        verify(ChessConnector.continueOnlineGame("rrlimit1", "rookrelay"))
        app.waitForPage("game", 10000)
        const undo = app.item("undoButton"), draw = app.item("drawButton")
        const asked = () => FakeRookrelay.requests.filter(r => r === "POST /api/board/game/rrlimit1/takeback/yes").length
        tryVerify(() => ChessConnector.TakebackUsed, 3000, "told with the rejoined game")
        verify(!undo.enabled, "no second takeback request")
        verify(!draw.enabled, "no draw offer before ply 4")
        ChessConnector.requestTakeback()
        app.waitBoardIdle()
        app.clickMove("g1", "f3")
        tryVerify(() => undo.enabled, 3000, "a new move of ours: a new request")
        compare(asked(), 0, "the one that would be refused wasn't sent")
        verify(!draw.enabled, "ply 3")
        FakeRookrelay.play("rrlimit1", "b8c6")
        tryVerify(() => draw.enabled, 3000, "ply 4")
        app.waitBoardIdle()
        app.click("undoButton")
        tryVerify(() => !undo.enabled, 3000, "used for this move")
        ChessConnector.requestTakeback()
        app.click("drawButton")
        waitRequest("POST /api/board/game/rrlimit1/draw/yes")
        tryVerify(() => !draw.enabled, 3000, "20 half-moves until the next offer")
        compare(asked(), 1, "one request")
        FakeRookrelay.endGame("rrlimit1", "resign", "black")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")
        app.leaveToHome()

        verify(ChessConnector.TakebackUsed, "as the finished game left it")
        app.startTwoPlayerGame()
        verify(!ChessConnector.TakebackUsed, "nothing of it in the next game")
        app.leaveToHome()
    }

    // LI-21: signed in to both servers while the Online page is on rookrelay: Home's challenge bar, its Play
    // online card and the Continue list show Lichess's too (said, and sounded), and Continue and Accept play
    // there: Lichess becomes the current server.
    function test_4c_everyServersOnHome() {
        compare(Online.current.server.id, "rookrelay")
        TestRun.linkLichess(FakeLichess.username)
        tryVerify(() => UserManager.accounts.find(a => a.server === "lichess")?.connected ?? false, 3000, "Lichess linked too")
        tryCompare(FakeLichess, "eventStreamOpen", true, 3000, "Lichess's event stream")
        compare(Online.current.server.id, "rookrelay", "the Online page's server stays")

        // A challenge on Lichess: the bar says where, Home's card counts it, its sound plays.
        sounds.target = app.item("gameSounds")
        sounds.clear()
        FakeLichess.challenge("lc21game", "Rival", 1600, "black")
        const bar = app.item("challengeBar")
        tryVerify(() => bar.visible, 3000, "Lichess's challenge over rookrelay's Home")
        compare(bar.text, "Rival (1600) challenges you on Lichess · 10+5 · Casual · You play White")
        verify(app.item("challengeAcceptButton").visible, "Accept")
        compare(app.item("onlineCard").description, "1 challenge waiting for you on Lichess")
        tryVerify(() => sounds.signalArguments.some(a => a[0] === "challenge"), 3000, "its sound")

        // An unfinished game on each: Continue lists both, each with its server; Lichess's is continued.
        FakeLichess.addOngoingGame("lc21cont", "Slowpoke", "black", "e2e4 e7e5",
                                   "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2")
        FakeRookrelay.addOngoingGame("rr21cont", "Friend", "black", "e2e4",
                                     "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1")
        // The hub skips a client whose list is on its way, and that list may have been made before these games
        // were added (Lichess's, asked when it was linked: BL-51, GitHub's Debug build). Ask once none is.
        tryVerify(() => !Online.ongoingGamesLoading, 5000, "no list on its way")
        Online.refreshOngoingGames()
        tryVerify(() => Online.ongoingGames.length === 2, 3000, "both servers' games: "
                  + Online.ongoingGames.map(g => g.server + "/" + g.gameId).join(","))
        compare(Online.ongoingGames.map(g => g.server + "/" + g.gameId).join(","), "lichess/lc21cont,rookrelay/rr21cont",
                "by the servers' order")
        compare(app.item("continueCard").description, "2 online games · your turn in 1")
        app.click("continueCard")
        app.waitForPage("games", 5000)
        tryVerify(() => app.find("ongoingGame_lc21cont") !== null && app.find("ongoingGame_rr21cont") !== null, 3000, "both cards")
        verify(app.item("ongoingGame_lc21cont").details.startsWith("Lichess · "), app.item("ongoingGame_lc21cont").details)
        verify(app.item("ongoingGame_rr21cont").details.startsWith("Viger Chess · "), app.item("ongoingGame_rr21cont").details)
        const cont = findChild(app.item("ongoingGame_lc21cont"), "actionButton")
        compare(cont.text, "Continue")
        app.laidOut()
        mouseClick(cont)
        tryVerify(() => FakeLichess.received("GET /api/board/game/stream/lc21cont"), 3000, "rejoined on Lichess")
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameServer.id, "lichess")
        compare(Online.current.server.id, "lichess", "Lichess current now")
        tryCompare(ChessConnector, "MoveCount", 2, 3000, "its two moves")
        verify(!FakeRookrelay.requests.some(r => r.indexOf("lc21cont") >= 0), "nothing of it went to rookrelay")
        FakeLichess.endGame("lc21cont", "resign", "black")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")

        // Review of #282: another server's challenge waits while an online game is on the board, finished too
        // (its rematch, its server's page): the game's server stays current until it is left.
        FakeRookrelay.challenge("rr21chal", "Friend", 1500, "white")
        tryVerify(() => Online.incomingChallenges.some(c => c.id === "rr21chal"), 3000, "rookrelay's challenge")
        const rr = Online.incomingChallenges.find(c => c.id === "rr21chal")
        const challenges = app.window.challenges
        verify(!challenges.canAccept(rr), "no Accept beside the finished Lichess game")
        verify(challenges.text(rr).indexOf("Leave this game first to play on Viger Chess.") >= 0, challenges.text(rr))
        verify(!ChessConnector.acceptChallenge("rr21chal", "rookrelay"), "refused")
        compare(Online.current.server.id, "lichess", "the game's server stays current")
        app.leaveToHome()
        verify(challenges.canAccept(rr), "Accept once the game is left")
        Online.client("rookrelay").declineChallenge("rr21chal")
        tryVerify(() => FakeRookrelay.received("POST /api/challenge/rr21chal/decline"), 3000, "declined on rookrelay")
        tryVerify(() => !Online.incomingChallenges.some(c => c.id === "rr21chal"), 3000, "gone")

        // The Online page back on rookrelay: the bar's Accept plays the challenge on Lichess.
        Online.setCurrent("rookrelay")
        tryVerify(() => bar.visible && bar.text.indexOf("on Lichess") >= 0, 3000, "the bar: " + bar.text)
        app.click("challengeAcceptButton")
        tryVerify(() => FakeLichess.received("POST /api/challenge/lc21game/accept"), 3000, "accepted on Lichess")
        app.waitForPage("game", 10000)
        compare(ChessConnector.GameServer.id, "lichess")
        compare(Online.current.server.id, "lichess")
        verify(!FakeRookrelay.received("POST /api/challenge/lc21game/accept"), "not on rookrelay")
        FakeLichess.endGame("lc21game", "resign", "black")
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")
        app.leaveToHome()

        // As it was for the next tests: rookrelay current, Lichess not linked.
        Online.setCurrent("rookrelay")
        UserManager.unlinkAccount("lichess")
        tryVerify(() => !(UserManager.accounts.find(a => a.server === "lichess")?.linked ?? false), 3000, "Lichess unlinked")
        tryVerify(() => Online.ongoingGames.every(g => g.server === "rookrelay"), 3000, "Lichess's games gone with its token")
    }

    // LI-24: the token is revoked on rookrelay's site while the Online page is open: the 401 is said at once
    // (the window's message, kept in Recent messages), and the page shows the sign-in expired, as Home does.
    function test_4d_revokedTokenSaid() {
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
        const text = "Your sign-in to Viger Chess (" + Online.current.server.webHost + ") expired: reconnect in your profile"
        tryCompare(app.item("shortMessage"), "text", text, 3000, "said at once")
        compare(app.recentMessages()[0], text, "kept in Recent messages")
        // Review of #277: said once, not again as the seek's failure ("Quick pairing: Viger Chess sign-in expired").
        verify(FakeRookrelay.received("POST /api/board/seek"), "the seek was asked")
        wait(700)
        compare(app.recentMessages().length, before + 1, "one message: " + app.recentMessages().join(" | "))
        verify(!app.item("onlineErrorBar").visible, "the page's error bar says nothing more: " + app.item("onlineErrorBar").text)
        const card = app.item("accountCard")
        tryVerify(() => card.visible, 3000, "the page says so")
        compare(card.title, "Your Viger Chess sign-in expired")
        verify(app.item("guest-rookrelay").visible, "it can sign in again right here")
        verify(!app.item("quickPairingGrid").visible, "no quick pairing without a sign-in")
        FakeRookrelay.revokeToken(false)
        app.click("onlineBackButton")
        app.waitForPage("home")
        const home = app.item("onlineCard")
        verify(home.description.indexOf("Viger Chess sign-in expired") >= 0, home.description)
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
        tryVerify(() => app.find("link-lichess")?.visible ?? false, 3000, "Link Lichess account on the page itself")
        // Another account's news (its ratings, its sign-in) doesn't drop what is typed here.
        app.item("token-lichess").text = "half-typed"
        UserManager.accountsChanged()
        wait(50)
        compare(app.item("token-lichess").text, "half-typed")
        app.click("onlineBackButton")
        app.waitForPage("home")
    }
}
