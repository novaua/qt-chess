import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests

// Scenario 1 (docs/UiTestSuitePlan.md §9): the app's first run, on an empty profile folder.
TestCase {
    id: test
    name: "FirstRun"
    when: windowShown

    AppDriver { id: app; test: test }

    function initTestCase() { app.start() }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function inView(name) {
        const item = app.find(name)
        if (!item?.visible) return false
        const top = item.mapToItem(null, 0, 0).y
        return top >= 0 && top + item.height <= app.window.height
    }

    function test_1_welcome() {
        app.waitForPage("welcome")
        compare(UserManager.hasUsers, false)
        verify(app.item("createLocalProfile").visible)
        verify(app.item("continueWith_lichess").visible)
        // The other servers only when asked for (BL-64).
        compare(app.find("continueWith_rookrelay"), null)
        app.click("otherServersButton")
        tryVerify(() => app.find("continueWith_rookrelay") !== null, 3000, "rookrelay, as a guest")
        verify(app.item("welcomeAddress_rookrelay").visible)
        app.click("otherServersButton")
        // In the smallest window they, and an error above them, come into view by themselves.
        app.window.width = app.window.minimumWidth
        app.window.height = app.window.minimumHeight
        app.laidOut()
        app.scrollIntoView("otherServersButton")
        app.click("otherServersButton")
        tryVerify(() => inView("welcomeAddress_rookrelay"), 3000, "the address in view")
        UserManager.linkFailed("rookrelay", "no answer")
        tryVerify(() => inView("welcomeError"), 3000, "the error in view")
        app.window.width = 1400
        app.window.height = 900
        app.laidOut()
        app.click("otherServersButton")
        tryVerify(() => app.find("continueWith_rookrelay") === null, 3000, "folded again")
    }

    function test_2_createProfile() {
        app.createFirstProfile("Tester")
        compare(UserManager.isLoggedIn, true)
        compare(UserManager.userCount, 1)
        compare(UserManager.activeUserName, "Tester")
        verify(app.item("twoPlayersCard").visible, "Home's cards")
    }

    // BL-39: the tests' compiled QML goes to a cache folder of their own (ChessGuiTests-<hash of its path>),
    // not the one the app and every other build would share: a test run never rewrites a running app's.
    function test_3_ownQmlCache() {
        const path = TestRun.qmlCachePath
        verify(/[\\/]qml[\\/]ChessGuiTests-[0-9a-f]{12}$/.test(path), "the tests' own folder: " + path)
        const files = TestRun.filesIn(path)
        verify(files.some(f => f.endsWith(".qmlc")), "the window's QML compiled there: " + files)
    }
}
