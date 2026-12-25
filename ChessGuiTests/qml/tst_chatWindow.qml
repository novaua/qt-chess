import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// LI-08 step 2: the chat's window in an online game against FakeLichess: the button in its own strip (it
// covers neither the board nor the sheet's handle), its badge and sound and the Recent messages line for the
// opponent's words, the panel (what it says, a phrase and a typed line sent, Enter), Esc closing the chat and
// not the game, the C key, Chat off, the end phrases after the game, and no chat in a game against the robot.
TestCase {
    id: test
    name: "ChatWindow"
    when: windowShown

    AppDriver { id: app; test: test }

    SignalSpy { id: soundSpy; signalName: "played" }

    readonly property string me: FakeLichess.username
    readonly property string game: "chatwin01"

    function initTestCase() {
        app.start()
        app.createFirstProfile("Tester")
        TestRun.linkLichess(me)
    }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function chatPosts() { return FakeLichess.requests.filter(r => r.startsWith("POST /api/board/game/" + game + "/chat")).length }
    function lastPost() { return FakeLichess.bodyOf("POST /api/board/game/" + game + "/chat") }
    function typeText(text) {   // a user's typing, a key at a time
        for (const c of text)
            keyClick(c)
    }
    function popup() { return app.item("chatPopup") }
    function listCount() { return app.item("chatList").count }
    function rectOf(item) {   // in the window's coordinates, whatever the item's rotation (the board turns for Black)
        const p = item.mapToItem(null, 0, 0), q = item.mapToItem(null, item.width, item.height)
        return { l: Math.min(p.x, q.x), t: Math.min(p.y, q.y), r: Math.max(p.x, q.x), b: Math.max(p.y, q.y) }
    }
    function overlap(a, b) {   // two items' rectangles meet
        const ra = rectOf(a), rb = rectOf(b)
        return ra.l < rb.r && rb.l < ra.r && ra.t < rb.b && rb.t < ra.b
    }

    function test_01_theButtonHasItsStrip() {
        FakeLichess.setPlayer("FriendlyRival", "FM", 1712, false)
        FakeLichess.challenge(game, "FriendlyRival", 1712, "white")
        tryVerify(() => app.item("challengeBar").visible, 3000, "the challenge bar")
        app.click("challengeAcceptButton")
        app.waitForPage("game", 10000)
        app.waitBoardIdle()
        const button = app.item("chatButton")
        tryVerify(() => button.visible, 3000, "the chat button")
        verify(!popup().visible, "the chat starts closed")
        verify(!app.item("chatBadge").visible)
        verify(!overlap(button, app.grid()), "the button covers no square")

        // A narrow window: the strip is above the moves sheet's handle.
        app.window.width = 640
        app.window.height = 560
        tryVerify(() => app.page().width === 640 && app.page().height < 600, 3000, "the window resized")
        app.laidOut()
        verify(button.visible)
        verify(!overlap(button, app.grid()), "narrow: no square covered")
        verify(button.mapToItem(null, 0, button.height).y <= app.page().height - 44, "narrow: above the handle")
        verify(button.mapToItem(null, button.width, 0).x <= app.window.width, "narrow: inside the window")
        app.window.width = 1400
        app.window.height = 900
        tryVerify(() => app.page().width === 1400, 3000, "the window resized back")
        app.laidOut()
    }

    // The opponent's first words: the badge, a soft sound and Recent messages; nothing over the board.
    function test_02_opponentSpeaks() {
        soundSpy.target = app.item("gameSounds")
        soundSpy.clear()
        FakeLichess.say(game, "FriendlyRival", "Hello")
        tryVerify(() => ChessConnector.ChatUnread === 1, 3000, "one unread")
        const badge = app.item("chatBadge")
        tryVerify(() => badge.visible, 3000, "the badge")
        compare(soundSpy.count, 1)
        compare(soundSpy.signalArguments[0][0], "chat")
        compare(app.recentMessages()[0], "FM FriendlyRival: Hello")
        verify(!app.item("shortMessage").showing, "no message over the board")
    }

    // Opening it: the badge is gone, the line is there, the cursor is in the input.
    function test_03_open() {
        app.click("chatButton")
        tryVerify(() => popup().visible, 3000, "the chat is open")
        verify(!app.item("chatBadge").visible, "read")
        compare(ChessConnector.ChatUnread, 0)
        compare(listCount(), 1)
        const input = app.item("chatInput")
        compare(input.placeholderText, "Please be nice in the chat!")
        compare(input.maximumLength, 140)
        tryVerify(() => input.activeFocus, 3000, "the cursor is in the input")
        compare(app.page().dialogOpen, true, "the window's shortcuts wait")
        // The board is still there to play on: a click on it isn't taken by the chat.
        verify(!overlap(popup(), app.item("chatButton")), "the panel is above the button")
        // A line while it is open is read, and not told.
        soundSpy.clear()
        FakeLichess.say(game, "FriendlyRival", "glhf")
        tryVerify(() => listCount() === 2, 3000)
        compare(ChessConnector.ChatUnread, 0)
        compare(soundSpy.count, 0, "no sound while the chat is open")
    }

    // A phrase is one click; its group goes. A typed line goes with Enter, and the field is emptied.
    function test_04_sending() {
        const first = app.item("chatPhrase-0")
        compare(first.text, "Hello")
        const posts = chatPosts()
        app.click("chatPhrase-1")   // Good luck
        tryVerify(() => chatPosts() === posts + 1, 3000, "the phrase was posted")
        compare(lastPost(), "room=player&text=Good%20luck")
        tryVerify(() => listCount() === 3, 3000, "our line, once")
        tryVerify(() => !app.item("chatPhrases").visible, 3000, "the group is gone")

        const input = app.item("chatInput")
        input.forceActiveFocus()
        typeText("see you there")
        compare(input.text, "see you there")
        keyClick(Qt.Key_Return)
        tryVerify(() => chatPosts() === posts + 2, 3000, "the typed line was posted")
        compare(lastPost(), "room=player&text=see%20you%20there")
        compare(input.text, "")
        tryVerify(() => listCount() === 4, 3000)
        wait(300)
        compare(listCount(), 4, "the echo is not a second row")

        // A refused line says why, under the input.
        FakeLichess.refuseChat(400, "Chat is disabled")
        typeText("nope")
        keyClick(Qt.Key_Return)
        tryVerify(() => app.item("chatError").visible, 3000, "the reason")
        compare(app.item("chatError").text, "Chat failed: Chat is disabled")
        FakeLichess.refuseChat(0)
        typeText("x")
        verify(!app.item("chatError").visible, "typing again clears it")
        input.text = ""
    }

    // Esc closes the chat and the game stays; C opens it again, the cursor in the input.
    function test_05_escapeAndC() {
        keyClick(Qt.Key_Escape)
        tryVerify(() => !popup().visible, 3000, "closed")
        compare(app.pageName(), "game", "Esc closed the chat, not the game")
        keyClick(Qt.Key_C)
        tryVerify(() => popup().visible, 3000, "C opens the chat")
        tryVerify(() => app.item("chatInput").activeFocus, 3000, "with the cursor in the input")
        app.click("chatCloseButton")
        tryVerify(() => !popup().visible, 3000, "the close button")
        compare(app.pageName(), "game")
    }

    // Chat off: the panel says so, the lines aren't shown or counted; on again they come.
    function test_06_chatOff() {
        app.click("chatButton")
        tryVerify(() => popup().visible, 3000)
        app.click("chatSwitch")
        tryVerify(() => ChessConnector.ChatMuted, 3000, "off")
        verify(app.item("chatOffNote").visible)
        verify(!app.item("chatInput").enabled)
        soundSpy.clear()
        FakeLichess.say(game, "FriendlyRival", "while off")
        wait(400)
        compare(ChessConnector.ChatUnread, 0)
        compare(soundSpy.count, 0)
        app.click("chatSwitch")
        tryVerify(() => !ChessConnector.ChatMuted, 3000, "on again")
        tryVerify(() => listCount() === 5, 3000, "what was said meanwhile is read")
        verify(!app.item("chatOffNote").visible)
        keyClick(Qt.Key_Escape)
    }

    // The game ends: the chat stays, with the end phrases.
    function test_07_afterTheEnd() {
        app.click("chatButton")
        tryVerify(() => popup().visible, 3000)
        FakeLichess.endGame(game, "resign", "white")
        tryVerify(() => ChessConnector.ResultText !== "", 3000, "over")
        verify(popup().visible, "the chat stays open")
        tryVerify(() => app.item("chatPhrase-0").text === "Good game", 3000, "the end phrases")
        compare(app.item("chatPhrase-4").text, "Bye!")
        const posts = chatPosts()
        app.click("chatPhrase-1")   // Well played
        tryVerify(() => chatPosts() === posts + 1, 3000)
        compare(lastPost(), "room=player&text=Well%20played")
        keyClick(Qt.Key_Escape)
        tryVerify(() => !popup().visible, 3000)
    }

    // BL-46: in a narrow window the open panel lies over board squares: a click on one closes the chat instead of
    // vanishing; in a wide window the panel is clear of the squares and nothing is caught.
    // The game is over: the narrow window's result card is clear of the chat button (BL-64).
    function test_07b_panelOverTheBoard() {
        app.window.width = 640
        app.window.height = 560
        tryVerify(() => app.page().width === 640 && app.page().height < 600, 3000, "the window resized")
        app.laidOut()
        tryVerify(() => app.find("resultCard")?.visible, 3000, "the result card")
        verify(!overlap(app.item("chatButton"), app.item("resultCard")), "the button is clear of the result card")
        app.click("chatButton")
        tryVerify(() => popup().visible, 3000, "the chat is open")
        verify(overlap(popup(), app.grid()), "narrow: the panel lies over the squares")
        tryVerify(() => app.item("chatDismiss").visible, 3000, "so a click elsewhere is caught")
        const g1 = app.squarePoint("g1")
        mouseClick(app.grid(), g1.x, g1.y)
        tryVerify(() => !popup().visible, 3000, "a click on a covered square closes the chat")
        verify(!app.item("chatDismiss").visible)

        app.window.width = 1400
        app.window.height = 900
        tryVerify(() => app.page().width === 1400, 3000, "the window resized back")
        app.laidOut()
        app.click("chatButton")
        tryVerify(() => popup().visible, 3000)
        verify(!overlap(popup(), app.grid()), "wide: the panel is clear of the squares")
        verify(!app.item("chatDismiss").visible, "wide: the board stays playable")
        keyClick(Qt.Key_Escape)
        tryVerify(() => !popup().visible, 3000)
    }

    // Leaving the game takes the chat with it; a game against the robot has none.
    function test_08_noChatElsewhere() {
        app.leaveToHome()
        tryVerify(() => { const b = app.find("chatButton"); return b === null || !b.visible }, 3000, "no button on Home")
        verify(!ChessConnector.ChatOpen)
        app.startComputerGame("e2e4", 0)
        const button = app.find("chatButton")
        verify(button === null || !button.visible, "no chat against the computer")
        verify(!ChessConnector.ChatAvailable)
    }
}
