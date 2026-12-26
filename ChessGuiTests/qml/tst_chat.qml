import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// LI-08 step 1: the online game's chat in ChessConnector (no window for it yet): Lichess is FakeLichess, the
// test says the other side's lines. A game from a challenge: the chat is on, its start phrases, the opponent's
// lines counted unread until the window is open, a phrase sent (its echo not doubled) and its group gone, a
// refused line, Chat off, the game's end (the end phrases, the opponent's reply found by the poll), and
// the chat cleared when the game is left.
TestCase {
    id: test
    name: "Chat"
    when: windowShown

    AppDriver { id: app; test: test }

    SignalSpy { id: received; target: ChessConnector; signalName: "chatLineReceived" }
    SignalSpy { id: failed; target: ChessConnector; signalName: "chatFailed" }

    readonly property string me: FakeLichess.username
    readonly property string game: "chat0001"
    // ChatModel's roles: Qt.UserRole + 1 …
    readonly property int whoRole: 257
    readonly property int titleRole: 258
    readonly property int textRole: 259
    readonly property int kindRole: 260
    readonly property var startPhrases: ["Hello", "Good luck", "Have fun!", "You too!"]
    readonly property var endPhrases: ["Good game", "Well played", "Thank you", "I've got to go", "Bye!"]

    function initTestCase() {
        app.start()
        app.createFirstProfile("Tester")
        TestRun.linkLichess(me)
    }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    // A SignalSpy's arguments of one emission, as an array.
    function args(spy, i) { return Array.from(spy.signalArguments[i]) }
    function rows() { return ChessConnector.Chat.rowCount() }
    function field(row, role) { return ChessConnector.Chat.data(ChessConnector.Chat.index(row, 0), role) }
    function lines() {
        const out = []
        for (let i = 0; i < rows(); ++i)
            out.push(field(i, kindRole) + " " + field(i, whoRole) + ": " + field(i, textRole))
        return out
    }
    function waitRequest(request, timeout) {
        tryVerify(() => FakeLichess.received(request), timeout ?? 3000,
                  request + " (last: " + FakeLichess.requests[FakeLichess.requests.length - 1] + ")")
    }

    // A challenge accepted: the game, and its chat is on with lichess.org's first phrases. The chat so far was asked for.
    function test_01_chatIsOn() {
        FakeLichess.setPlayer("FriendlyRival", "FM", 1712, false)
        FakeLichess.challenge(game, "FriendlyRival", 1712, "white")
        tryVerify(() => app.item("challengeBar").visible, 3000, "the challenge bar")
        app.click("challengeAcceptButton")
        app.waitForPage("game", 10000)
        app.waitBoardIdle()
        verify(ChessConnector.ChatAvailable, "chat is on in a Lichess game")
        verify(!ChessConnector.ChatMuted)
        compare(ChessConnector.ChatPhrases, startPhrases)
        waitRequest("GET /api/board/game/" + game + "/chat")
        compare(rows(), 0)
        compare(ChessConnector.ChatUnread, 0)
    }

    // The opponent says hello: a row, one unread, told once (with their title); a line of the server's own is
    // marked so. Opening the window reads them; a line while it is open isn't unread.
    function test_02_opponentLines() {
        received.clear()
        FakeLichess.say(game, "FriendlyRival", "Hello")
        tryVerify(() => rows() === 1, 3000, "the line came")
        compare(lines(), ["opponent FriendlyRival: Hello"])
        compare(field(0, titleRole), "FM", "the opponent's title")
        compare(ChessConnector.ChatUnread, 1)
        compare(received.count, 1)
        compare(args(received, 0), ["FriendlyRival", "FM", "Hello", false])

        FakeLichess.say(game, "lichess", "FriendlyRival offers a draw")
        tryVerify(() => rows() === 2, 3000)
        compare(field(1, kindRole), "server")
        compare(args(received, 1)[3], true, "told as the server's")
        compare(ChessConnector.ChatUnread, 2)

        ChessConnector.ChatOpen = true
        compare(ChessConnector.ChatUnread, 0, "opening the window reads them")
        FakeLichess.say(game, "FriendlyRival", "glhf")
        tryVerify(() => rows() === 3, 3000)
        compare(ChessConnector.ChatUnread, 0, "a line that comes while the window is open is read")
        compare(received.count, 2, "and not told")
        ChessConnector.ChatOpen = false
    }

    // A phrase goes as a form, its echo from the stream is not a second row, and its group is gone; typed text
    // leaves the groups alone.
    function test_03_phraseSent() {
        ChessConnector.sendChat("Good luck")
        waitRequest("POST /api/board/game/" + game + "/chat")
        compare(FakeLichess.bodyOf("POST /api/board/game/" + game + "/chat"), "room=player&text=Good%20luck")
        tryVerify(() => rows() === 4, 3000)
        wait(300) // the echo comes meanwhile and is dropped
        compare(rows(), 4)
        compare(field(3, kindRole), "mine")
        compare(field(3, textRole), "Good luck")
        compare(ChessConnector.ChatUnread, 0, "our own line is never unread")
        compare(ChessConnector.ChatPhrases, [], "the start group is gone once one of it was said")

        ChessConnector.sendChat("see you in the endgame")
        tryVerify(() => rows() === 5, 3000)
        compare(FakeLichess.bodyOf("POST /api/board/game/" + game + "/chat"), "room=player&text=see%20you%20in%20the%20endgame")
    }

    // Without an echo (the stream says nothing of our line) it is shown all the same; a refused line says why.
    function test_04_noEchoAndRefused() {
        FakeLichess.setChatEchoes(false)
        ChessConnector.sendChat("no echo")
        tryVerify(() => rows() === 6, 3000)
        compare(field(5, textRole), "no echo")
        wait(200)
        compare(rows(), 6)
        FakeLichess.setChatEchoes(true)

        failed.clear()
        FakeLichess.refuseChat(400, "Chat is disabled")
        ChessConnector.sendChat("refused")
        tryCompare(failed, "count", 1, 3000)
        compare(args(failed, 0)[0], "Chat failed: Chat is disabled")
        compare(rows(), 6, "a line that didn't go isn't shown")
        FakeLichess.refuseChat(0)

        ChessConnector.sendChat("   ")
        ChessConnector.sendChat("")
        wait(200)
        compare(rows(), 6, "empty text isn't sent")
    }

    // Chat off: the opponent's lines are dropped, nothing is counted or told, nothing is sent; on again, what
    // was said meanwhile is read from Lichess.
    function test_05_chatOff() {
        received.clear()
        ChessConnector.setChatMuted(true)
        verify(ChessConnector.ChatMuted)
        compare(ChessConnector.ChatPhrases, [])
        FakeLichess.say(game, "FriendlyRival", "are you there?")
        const posts = FakeLichess.requests.filter(r => r.startsWith("POST /api/board/game/" + game + "/chat")).length
        ChessConnector.sendChat("muted")
        wait(300)
        compare(rows(), 6, "dropped")
        compare(ChessConnector.ChatUnread, 0)
        compare(received.count, 0)
        compare(FakeLichess.requests.filter(r => r.startsWith("POST /api/board/game/" + game + "/chat")).length, posts,
                "nothing is sent while it is off")

        ChessConnector.setChatMuted(false)
        tryVerify(() => rows() === 7, 3000, "the chat so far was read")
        compare(field(6, textRole), "are you there?")
        compare(ChessConnector.ChatUnread, 1, "what was said meanwhile is unread")
        ChessConnector.ChatOpen = true   // read it
        ChessConnector.ChatOpen = false
    }

    // The game ends: the stream is closed, the chat goes on: the end phrases, a line sent, and the opponent's
    // reply found by the poll.
    function test_06_afterTheEnd() {
        ChessConnector.setChatPollTiming(100, 100, 100)
        received.clear()
        FakeLichess.endGame(game, "resign", "white")
        tryVerify(() => ChessConnector.ResultText !== "", 3000, "the game is over")
        verify(ChessConnector.ChatAvailable, "chat goes on after the game")
        compare(ChessConnector.ChatPhrases, endPhrases, "lichess.org's phrases for the end")

        ChessConnector.sendChat("Good game")
        tryVerify(() => FakeLichess.bodyOf("POST /api/board/game/" + game + "/chat") === "room=player&text=Good%20game", 3000,
                  "the line posted (last: " + FakeLichess.bodyOf("POST /api/board/game/" + game + "/chat") + ")")
        tryVerify(() => rows() === 8, 3000)
        compare(ChessConnector.ChatPhrases, [], "the end group is gone too")

        FakeLichess.say(game, "FriendlyRival", "gg, thanks")   // the stream is closed: only a poll finds it
        tryVerify(() => rows() === 9, 3000, "the poll brought the opponent's reply")
        compare(field(8, textRole), "gg, thanks")
        compare(ChessConnector.ChatUnread, 1)
        verify(received.count === 1, "told: " + JSON.stringify(received.signalArguments.map(a => Array.from(a))))
    }

    // lichess.org drops emoji and symbols from a line; so do we before sending, and its echo is not a second row.
    // The two spaces left go as one (Viger Chess's rule, on every server: LI-30).
    function test_06b_emojiLine() {
        const before = rows()
        ChessConnector.sendChat("nice \uD83D\uDE00 move \u265F")
        tryVerify(() => rows() === before + 1, 3000)
        wait(300) // the echo comes meanwhile
        compare(rows(), before + 1)
        compare(field(before, textRole), "nice move")
        compare(FakeLichess.bodyOf("POST /api/board/game/" + game + "/chat"), "room=player&text=nice%20move")
        ChessConnector.sendChat("\uD83D\uDE00")
        wait(300)
        compare(rows(), before + 1, "a line of emoji only is not sent")
    }

    // The game is left: the chat is gone, and no poll goes on.
    function test_07_leftTheGame() {
        app.leaveToHome()
        verify(!ChessConnector.ChatAvailable)
        compare(rows(), 0)
        compare(ChessConnector.ChatUnread, 0)
        compare(ChessConnector.ChatPhrases, [])
        wait(300) // a poll's request that was on its way when the game was left
        const asked = FakeLichess.requests.filter(r => r === "GET /api/board/game/" + game + "/chat").length
        wait(500)
        compare(FakeLichess.requests.filter(r => r === "GET /api/board/game/" + game + "/chat").length, asked,
                "no poll after the game was left")
    }

    function chatAsked(id) { return FakeLichess.requests.filter(r => r.endsWith(" /api/board/game/" + id + "/chat")).length }
    function noChat(id, why) {
        verify(!ChessConnector.ChatAvailable, why)
        const button = app.find("chatButton")
        verify(button === null || !button.visible, "no chat button: " + why)
        keyClick(Qt.Key_C)
        verify(!ChessConnector.ChatOpen, "C does nothing: " + why)
        ChessConnector.sendChat("Hello")
        compare(rows(), 0)
    }

    // LI-29: an account in kid mode, just signed in: the profile says so, and its game has no chat, though Lichess
    // would give and take it: nothing is asked for, sent or shown, after the end neither. Turned off, the next answer
    // of /api/account (3 s after the end) opens the chat, with what was said.
    function test_08_kidMode() {
        const kidGame = "chatkid1"
        UserManager.unlinkAccount("lichess")
        FakeLichess.setKidMode(true)
        TestRun.linkLichess(me)
        tryVerify(() => UserManager.currentAccount.kid, 3000, "the account's answer")
        app.chooseFromMenu("accountButton", "profileItem")
        app.waitForPage("profile")
        verify(app.item("kidMode-lichess").visible, "the profile says it")
        app.click("profileBackButton")
        app.waitForPage("home")

        received.clear()
        FakeLichess.challenge(kidGame, "FriendlyRival", 1712, "white")
        tryVerify(() => app.item("challengeBar").visible, 3000, "the challenge bar")
        app.click("challengeAcceptButton")
        app.waitForPage("game", 10000)
        app.waitBoardIdle()
        FakeLichess.say(kidGame, "FriendlyRival", "Hello")
        wait(300)
        noChat(kidGame, "in the game")
        FakeLichess.endGame(kidGame, "resign", "white")
        tryVerify(() => ChessConnector.ResultText !== "", 3000, "the game is over")
        wait(500)   // polls would come every 100 ms (test_06)
        noChat(kidGame, "after the game")
        compare(chatAsked(kidGame), 0, "neither GET nor POST")
        compare(received.count, 0)

        FakeLichess.setKidMode(false)
        tryVerify(() => ChessConnector.ChatAvailable, 6000, "back once kid mode is off")
        tryVerify(() => rows() === 1, 3000, "with what was said")
        verify(app.item("chatButton").visible)
    }

    // LI-29: turned on while a game with an open chat is on the board: the next answer closes it and clears it.
    function test_09_kidModeTurnedOn() {
        const game2 = "chatkid2"
        app.leaveToHome()
        FakeLichess.challenge(game2, "FriendlyRival", 1712, "white")
        tryVerify(() => app.item("challengeBar").visible, 3000, "the challenge bar")
        app.click("challengeAcceptButton")
        app.waitForPage("game", 10000)
        app.waitBoardIdle()
        FakeLichess.say(game2, "FriendlyRival", "Hello")
        tryVerify(() => rows() === 1, 3000)
        ChessConnector.ChatOpen = true
        FakeLichess.setKidMode(true)
        FakeLichess.endGame(game2, "resign", "white")
        tryVerify(() => !ChessConnector.ChatAvailable, 6000, "closed by the account's answer")
        verify(!ChessConnector.ChatOpen, "the window too")
        compare(ChessConnector.ChatUnread, 0)
        noChat(game2, "turned on")
        wait(300)   // a request on its way
        const asked = chatAsked(game2)
        wait(400)
        compare(chatAsked(game2), asked, "no poll any more")
    }

    // LI-29: each game's start asks for the account again, so a change on the site counts from the next game on, not
    // from its end: off opens the chat in the game going on, on closes it.
    function test_10_kidModeAskedAtTheStart() {
        verify(UserManager.currentAccount.kid, "as test_09 left it")
        for (const kid of [false, true]) {
            const id = kid ? "chatkid4" : "chatkid3"
            app.leaveToHome()
            FakeLichess.setKidMode(kid)
            FakeLichess.challenge(id, "FriendlyRival", 1712, "white")
            tryVerify(() => app.item("challengeBar").visible, 3000, "the challenge bar")
            app.click("challengeAcceptButton")
            app.waitForPage("game", 10000)
            tryVerify(() => ChessConnector.ChatAvailable === !kid, 3000, "kid mode " + kid)
            app.waitBoardIdle()
            compare(ChessConnector.ResultText, "", "the game goes on")
            if (kid)
                noChat(id, "turned on before the game")
            FakeLichess.endGame(id, "resign", "white")
            tryVerify(() => ChessConnector.ResultText !== "", 3000, "the game is over")
        }
    }
}
