import QtQuick
import QtQuick.Window
import QtTest
import ChessPlusPlus
import "qrc:/qml"   // AppSettings, Theme

// BL-69: snow behind the pages, only in the Christmas look and with animations; not a flake with Reduce animations or in
// high contrast; the flakes stand while the window is minimised or hidden.
TestCase {
    id: test
    name: "Snow"
    when: windowShown

    AppDriver { id: app; test: test }

    function initTestCase() {
        app.start()
        app.createFirstProfile("Tester")
    }
    function init() {
        AppSettings.look = "christmas"
        Theme.forceReduceMotion = false   // AppDriver starts with Reduce animations on
        Theme.windowsAnimationsOff = false   // whatever this computer's Windows says: GitHub's has them off
    }
    function cleanup() {
        app.afterTest()
        Theme.forceHighContrast = false
        Theme.forceReduceMotion = true
        AppSettings.look = "auto"
    }
    function cleanupTestCase() { app.stop() }

    function flakes(snow) { return (snow ?? app.item("snow")).children.filter(c => c.fallMs !== undefined) }
    function heights(snow) { return flakes(snow).map(f => f.y) }
    Component { id: snowOfItsOwn; Snow {} }

    function test_1_onlyAtChristmasWithAnimations() {
        compare(flakes().length, 32)
        verify(flakes().every(f => f.size >= 3 && f.size <= 8 && f.fallMs >= 13000 && f.fallMs <= 29000))
        verify(Qt.colorEqual(Theme.pageBg, "transparent"))
        Theme.forceReduceMotion = true
        tryVerify(() => flakes().length === 0, 1000, "none with Reduce animations")
        verify(Qt.colorEqual(Theme.pageBg, Theme.windowBg))
        Theme.forceReduceMotion = false
        tryVerify(() => flakes().length === 32, 1000)
        Theme.windowsAnimationsOff = true
        tryVerify(() => flakes().length === 0, 1000, "none with Windows' animations off")
        Theme.windowsAnimationsOff = false
        tryVerify(() => flakes().length === 32, 1000)
        Theme.forceHighContrast = true
        tryVerify(() => flakes().length === 0, 1000, "none in high contrast")
        Theme.forceHighContrast = false
        for (const look of ["classic", "icy"]) {
            AppSettings.look = look
            tryVerify(() => flakes().length === 0, 1000, look)
            verify(Qt.colorEqual(Theme.pageBg, Theme.windowBg), look)
        }
    }

    // The flakes' places are read by stopping them (an Animator tells the item's where it is only then).
    function test_2_standsWhileTheWindowIsNotSeen() {
        const snow = app.item("snow"), window = app.window
        verify(snow.falling)
        const before = heights()
        wait(500)
        window.showMinimized()
        tryVerify(() => !snow.falling, 3000, "minimised")
        const stopped = heights()
        verify(stopped.filter((y, i) => y > before[i]).length > 24, "they fell: " + before + " / " + stopped)
        wait(300)
        compare(heights(), stopped, "still while minimised")
        window.showNormal()
        tryVerify(() => snow.falling, 3000, "back")
        wait(500)
        window.hide()
        tryVerify(() => !snow.falling, 3000, "hidden")
        verify(heights().filter((y, i) => y > stopped[i]).length > 24, "they went on from there")
        window.show()
        tryVerify(() => snow.falling, 3000, "shown again")
    }

    // At the app's start the window has no height yet when the flakes are made: they must not all begin at the top.
    function test_2a_allOverTheWindowFromTheStart() {
        const snow = snowOfItsOwn.createObject(app.window.contentItem)
        compare(snow.height, 0)
        snow.width = 1400
        snow.height = 900
        wait(100)
        snow.falling = false
        const ys = heights(snow)
        compare(ys.length, 32)
        verify(ys.some(y => y < 300) && ys.some(y => y >= 300 && y < 600) && ys.some(y => y >= 600), "at " + ys)
        snow.destroy()
    }

    // Behind the page: seen through each of them, never over a card or the board.
    function test_3_behindThePages() {
        const content = app.window.contentItem, snow = app.item("snow")
        verify(content.children.indexOf(snow) < content.children.indexOf(app.item("pages")))
        app.click("settingsButton")
        app.waitForPage("settings", 5000)
        verify(Qt.colorEqual(app.page().background.color, "transparent"), "Settings")
        app.click("backButton")
        app.waitForPage("home", 5000)
        app.startTwoPlayerGame()
        verify(Qt.colorEqual(app.page().background.color, "transparent"), "the game")
    }
}
