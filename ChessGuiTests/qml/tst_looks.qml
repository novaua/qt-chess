import QtQuick
import QtQuick.Controls
import QtTest
import QtCore
import ChessPlusPlus
import "qrc:/qml"   // AppSettings, Theme

// BL-67: Settings → Appearance → Look. Automatic without a choice (BL-68): Classic, as the driver sets a day out of the
// Christmas season; a look changes the surfaces, the board and the Fluent controls' accent at once; Classic comes back to the system's accent; high contrast wins over every look.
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

    function test_1_automaticWithoutAChoice() {
        openSettings()
        compare(Theme.look, "classic")
        compare(app.item("lookBox").displayText, "Automatic")
        verify(Qt.colorEqual(Theme.squareDark, "#2F4F4F"))
        verify(Qt.colorEqual(Theme.windowBg, Theme.dark ? "#202020" : "#F3F3F3"))
        verifyAccent(Theme.systemAccent)
        AppSettings.look = "easter"   // of another version
        compare(Theme.look, "classic")
        compare(app.item("lookBox").displayText, "Automatic")
    }

    function test_2_aLookChangesAtOnce() {
        choose(3)
        compare(AppSettings.look, "christmas")
        compare(Theme.look, "christmas")
        verify(Qt.colorEqual(app.window.color, Theme.dark ? "#0C1B13" : "#F3F7F1"), "the window " + app.window.color)
        verify(Qt.colorEqual(Theme.squareDark, "#5C9270"))
        compare(Theme.lastMoveFromOpacity, 1)
        verifyAccent(Theme.dark ? "#EFBB4C" : "#1B6440")
        choose(2)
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
        choose(1)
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
        choose(3)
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

    // BL-69: only at Christmas, over every page, and a click on it reaches what lies under it.
    Component { id: probe; MouseArea { property int clicks: 0; z: 1; width: 200; height: 40; onClicked: ++clicks } }
    function test_5a_ribbon() {
        const ribbon = app.item("ribbon"), content = app.window.contentItem
        for (const look of ["classic", "icy"]) {
            AppSettings.look = look
            verify(!ribbon.visible, look)
        }
        AppSettings.look = "christmas"
        verify(ribbon.visible)
        compare(ribbon.mapToItem(content, 0, 0), Qt.point(0, 0))
        compare(ribbon.width, content.width)
        compare(ribbon.height, 3)

        app.waitForPage("home", 5000)
        const under = probe.createObject(content)   // over the page, under the ribbon
        for (const y of [0, 2, 3])
            mouseClick(content, 50, y)
        compare(under.clicks, 3, "clicks up to the window's edge")
        under.visible = false   // destroy() waits, and it covers the back button
        under.destroy()

        app.click("settingsButton")
        app.waitForPage("settings", 5000)
        verify(ribbon.visible, "over a page with a background of its own")
        const picture = grabImage(content)
        verify(Qt.colorEqual(picture.pixel(10, 1), Theme.ribbonRed), "red " + picture.pixel(10, 1))
        verify(Qt.colorEqual(picture.pixel(35, 1), Theme.ribbonGold), "gold " + picture.pixel(35, 1))
        verify(Qt.colorEqual(picture.pixel(50, 1), Theme.accent), "the accent " + picture.pixel(50, 1))
        verify(Qt.colorEqual(picture.pixel(87, 1), Theme.ribbonRed), "again after 77 px " + picture.pixel(87, 1))
        Theme.forceHighContrast = true
        verify(!ribbon.visible, "high contrast wins")
        Theme.forceHighContrast = false
        app.click("backButton")
        app.waitForPage("home", 5000)
    }

    // BL-68: Automatic is Christmas from 1 December to 14 January, and never touches a look chosen by hand.
    function test_6_christmasByItselfInTheSeason() {
        const at = (year, month, day) => Theme.clock = () => new Date(year, month - 1, day, 12)
        AppSettings.look = "auto"
        for (const day of [[2026, 11, 30, "classic"], [2026, 12, 1, "christmas"], [2026, 12, 31, "christmas"], [2027, 1, 1, "christmas"],
                           [2027, 1, 14, "christmas"], [2027, 1, 15, "classic"], [2027, 7, 1, "classic"]]) {
            at(day[0], day[1], day[2])
            compare(Theme.look, day[3], day.slice(0, 3).join("-"))
        }
        // Midnight while the app runs: the same clock, another day.
        let now = new Date(2026, 10, 30, 23, 59, 59)
        Theme.clock = () => now
        compare(Theme.look, "classic")
        now = new Date(2026, 11, 1, 0, 0, 0)
        Theme.readDay()   // what the timer does each minute
        compare(Theme.look, "christmas")
        verify(Theme._dayTimer.running)
        verify(Qt.colorEqual(app.window.palette.accent, Theme.dark ? "#EFBB4C" : "#1B6440"), "the controls too")
        compare(AppSettings.look, "auto", "the setting stays Automatic")

        AppSettings.look = "easter"   // of another version: as Automatic
        compare(Theme.look, "christmas")
        AppSettings.look = "classic"
        compare(Theme.look, "classic", "chosen by hand")
        AppSettings.look = "icy"
        compare(Theme.look, "icy")
        at(2027, 7, 1)
        AppSettings.look = "christmas"
        compare(Theme.look, "christmas", "chosen out of the season")
        AppSettings.look = "auto"
        at(2026, 12, 24)
        Theme.forceHighContrast = true
        compare(Theme.look, "classic", "high contrast wins")
    }
}
