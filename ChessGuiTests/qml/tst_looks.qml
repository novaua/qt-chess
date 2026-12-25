import QtQuick
import QtQuick.Controls
import QtTest
import QtCore
import ChessPlusPlus
import "qrc:/qml"   // AppSettings, Theme

// BL-67: Settings → Appearance → Look. Classic without a choice; a look changes the surfaces, the board and the
// Fluent controls' accent at once; Classic comes back to the system's accent; high contrast wins over every look.
// (Offscreen the scheme is always dark: the light colours are checked with the screenshots.)
TestCase {
    id: test
    name: "Looks"
    when: windowShown

    AppDriver { id: app; test: test }
    Component { id: storedSettings; Settings { property string look: "not saved" } }   // as the next start reads them

    property color disabledAccent   // the style's grey, before any look

    function initTestCase() {
        AppSettings.look = "auto"
        app.start()
        disabledAccent = app.window.palette.disabled.accent
        app.createFirstProfile("Tester")
    }
    function cleanup() {
        Theme.forceHighContrast = false
        app.afterTest()
    }
    function cleanupTestCase() {
        AppSettings.look = "auto"   // the setting is kept: leave it as it was
        app.stop()
    }

    function openSettings() {
        app.click("settingsButton")
        app.waitForPage("settings", 5000)
        app.scrollIntoView("lookBox")
    }
    // The nth look of the row, from its list.
    function choose(index) {
        const box = app.item("lookBox")
        app.click("lookBox")
        tryVerify(() => box.popup.opened, 3000, "the list of looks")
        app.laidOut()
        mouseClick(box.popup.contentItem.itemAtIndex(index))
        tryVerify(() => !box.popup.visible, 3000, "the list closed")
        compare(box.currentIndex, index)
    }
    // The accent the Fluent controls draw with, on the page and in the window.
    function verifyAccent(expected) {
        verify(Qt.colorEqual(Theme.accent, expected), "Theme.accent " + Theme.accent)
        verify(Qt.colorEqual(app.window.palette.accent, expected), "the window's " + app.window.palette.accent)
        verify(Qt.colorEqual(app.item("lookBox").palette.accent, expected), "a control's " + app.item("lookBox").palette.accent)
        // A disabled accent button stays grey ("Create profile" without a name).
        verify(!Qt.colorEqual(disabledAccent, expected))
        verify(Qt.colorEqual(app.window.palette.disabled.accent, disabledAccent), "disabled " + app.window.palette.disabled.accent)
    }

    function test_1_classicWithoutAChoice() {
        openSettings()
        compare(Theme.look, "classic")
        compare(app.item("lookBox").displayText, "Classic")
        verify(Qt.colorEqual(Theme.squareDark, "#2F4F4F"))
        verify(Qt.colorEqual(Theme.windowBg, Theme.dark ? "#202020" : "#F3F3F3"))
        verifyAccent(Theme.systemAccent)
        AppSettings.look = "easter"   // of another version
        compare(Theme.look, "classic")
        compare(app.item("lookBox").displayText, "Classic")
    }

    function test_2_aLookChangesAtOnce() {
        choose(2)
        compare(AppSettings.look, "christmas")
        compare(Theme.look, "christmas")
        verify(Qt.colorEqual(app.window.color, Theme.dark ? "#0C1B13" : "#F3F7F1"), "the window " + app.window.color)
        verify(Qt.colorEqual(Theme.squareDark, "#5C9270"))
        compare(Theme.lastMoveFromOpacity, 1)
        verifyAccent(Theme.dark ? "#EFBB4C" : "#1B6440")
        choose(1)
        compare(AppSettings.look, "icy")
        verifyAccent(Theme.dark ? "#6CC3EE" : "#0B6799")
        tryVerify(() => {   // Settings writes a little later
            const stored = storedSettings.createObject(test), look = stored.look
            stored.destroy()
            return look === "icy"
        }, 3000, "kept for the next start")
    }

    function test_3_highContrastWins() {
        Theme.forceHighContrast = true
        compare(Theme.look, "classic")
        verify(Qt.colorEqual(Theme.squareDark, "#2F4F4F"))
        verify(Qt.colorEqual(app.window.palette.accent, Theme.systemAccent))
        compare(app.item("lookBox").displayText, "Icy", "the choice is kept")
        Theme.forceHighContrast = false
        compare(Theme.look, "icy")
    }

    function test_4_classicComesBack() {
        choose(0)
        compare(AppSettings.look, "classic")
        verifyAccent(Theme.systemAccent)
        compare(Theme.lastMoveFromOpacity, 0.7)
    }

    // BL-70: the style paints these grey by itself. Classic keeps the style's own.
    function test_5_dialogsMenusAndLists() {
        const box = app.item("lookBox"), about = app.item("aboutDialog"), card = Theme.dark ? "#14281D" : "#FFFFFF"
        function verifyList(tinted) {
            app.scrollIntoView("lookBox")
            app.click("lookBox")
            tryVerify(() => box.popup.opened, 3000, "the list of looks")
            compare(box._tint.visible, tinted, "the list's own surface")
            if (tinted)
                verify(Qt.colorEqual(box._tint.color, card), "the list " + box._tint.color)
            box.popup.close()
            tryVerify(() => !box.popup.visible, 3000, "the list closed")
        }
        verifyList(false)
        verify(Qt.colorEqual(about.palette.window, Theme.dark ? "#202020" : "#F3F3F3"), "Classic " + about.palette.window)
        choose(2)
        verifyList(true)
        app.scrollIntoView("aboutButton")
        app.click("aboutButton")
        tryVerify(() => about.opened, 3000, "the About dialog open")
        verify(Qt.colorEqual(about.palette.window, Theme.windowBg), "the dialog " + about.palette.window)
        verify(Qt.colorEqual(app.item("aboutDoneButton").palette.accent, Theme.accent), "its button")
        app.clickIn("aboutDialog", "aboutDoneButton")
        app.waitClosed(about)

        app.click("backButton")
        app.waitForPage("home", 5000)
        app.click("accountButton")
        const menu = app.item("accountMenu")
        tryVerify(() => menu.opened, 3000, "the account menu")
        verify(menu._tint.visible, "the menu's own surface")
        verify(Qt.colorEqual(menu._tint.color, card), "the menu " + menu._tint.color)
        verify(menu._tint.width > 100 && menu._tint.height > 60, "over the whole menu")
        AppSettings.look = "classic"
        verify(!menu._tint.visible, "Classic: the style's own")
        menu.close()
        tryVerify(() => !menu.visible, 3000, "the menu closed")
    }
}
