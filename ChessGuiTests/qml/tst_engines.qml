import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// BL-06 step 2: other UCI engines. Run 1: Settings → Computer → Manage… lists the bundled engine (FakeUci
// here); an engine added by its path (a FakeUci copy that is "Lc0": no UCI_Elo, no Chess960) is checked,
// chosen, and the robot plays it at level 3 with the picker; its game names it and isn't rated; the setup
// dialog hides Chess960. Then its file goes. Run 2, the next start: the robot plays the bundled engine, the
// window says why, and the choice stays until it is removed.
// Step 3: the setup dialog's Engine box (the default first, the last one picked remembered); a game against the
// bundled engine while Lc0 is the default, and its Rematch keeps it. Run 2: Continue of the Lc0 game, its engine
// gone, asks first, then the bundled engine goes on and the record names both.
// Step 4: Find engines; five found scroll the list to them (BL-56).
// ui-test-runs: 2
TestCase {
    id: test
    name: "Engines"
    when: windowShown

    readonly property string line: "e2e4 e7e5 g1f3 b8c6"
    readonly property string lc0Name: "Lc0 v0.32.1 (fake)"

    AppDriver { id: app; test: test }

    function initTestCase() { app.start() }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function onlyInRun(run) {
        if (TestRun.run !== run)
            skip("run " + run + " only (this is run " + TestRun.run + ")")
    }

    function openEngines() {
        app.click("settingsButton")
        app.waitForPage("settings")
        app.scrollIntoView("manageEnginesButton")
        app.click("manageEnginesButton")
        const dialog = app.item("enginesDialog")
        tryVerify(() => dialog.opened, 3000, "the Engines dialog open")
        return dialog
    }

    function closeEngines() {
        const dialog = app.item("enginesDialog")
        app.clickIn("enginesDialog", "enginesDoneButton")
        app.waitClosed(dialog)
        app.click("backButton")
        app.waitForPage("home")
    }

    function engineState(id) { return app.item("engineState_" + id).text }

    // ── Run 1 ──
    function test_1_run1_theBundledEngineIsListed() {
        onlyInRun(1)
        app.createFirstProfile("Tester")
        tryCompare(Engines, "state", "ok", 5000)
        openEngines()
        compare(Engines.count, 1)
        verify(app.find("engine_bundled") !== null)
        compare(engineState("bundled"), "In use")
        verify(app.find("engineRemove_bundled").visible === false, "the bundled one can't be removed")
        closeEngines()
    }

    function test_2_run1_addAndChooseAnEngine() {
        onlyInRun(1)
        const path = TestRun.copyFakeEngine("lc0", ["FAKEUCI_NAME=" + lc0Name, "FAKEUCI_AUTHOR=The LCZero Authors.",
                                                         "FAKEUCI_WITHOUT=UCI_Elo UCI_LimitStrength UCI_Chess960"])
        openEngines()
        // No UI test drives the native file dialog: the path goes to Engines.add, as its Accept does.
        verify(Engines.add(path))
        tryCompare(app.item("enginesMessage"), "text", lc0Name + " was added.", 15000)
        compare(Engines.count, 2)
        compare(engineState("fakeuci-1"), "Checked")
        verify(Engines.bundled, "added, not chosen")
        app.clickIn("engine_fakeuci-1", "engineChoose_fakeuci-1")
        tryCompare(Engines, "defaultId", "fakeuci-1", 2000)
        compare(engineState("fakeuci-1"), "In use")
        compare(engineState("bundled"), "Checked")
        compare(Engines.bundled, false)
        compare(Engines.name, lc0Name)
        compare(Engines.playsChess960, false)
        compare(Engines.hasStrengthLimit, false)

        // The same file again isn't added twice.
        verify(!Engines.add(path))
        tryVerify(() => app.item("enginesMessage").text.indexOf("in the list already") >= 0, 2000)

        const dialog = app.item("enginesDialog")
        app.clickIn("enginesDialog", "enginesDoneButton")
        app.waitClosed(dialog)
        compare(app.item("engineRow").description, lc0Name + " · in use")
        app.scrollIntoView("aboutButton")
        app.click("aboutButton")
        const aboutDialog = app.item("aboutDialog")
        tryVerify(() => aboutDialog.opened, 3000, "the About dialog open")
        // BL-57: About's sentence goes on after the author: not "The LCZero Authors., which".
        const about = app.item("aboutEngines").text
        verify(about.indexOf(" The robot now plays " + lc0Name + " by The LCZero Authors, which you added.") > 0, about)
        app.clickIn("aboutDialog", "aboutDoneButton")
        app.waitClosed(aboutDialog)
        // BL-64: the shortcuts in a dialog of their own; Esc closes it, not the page.
        app.click("shortcutsButton")
        const shortcuts = app.item("shortcutsDialog")
        tryVerify(() => shortcuts.opened, 3000, "the shortcuts open")
        keyClick(Qt.Key_Escape)
        app.waitClosed(shortcuts)
        compare(app.item("settings").visible, true)
        app.click("backButton")
        app.waitForPage("home")
    }

    // Step 4: Look in a folder… finds an engine by its name (a FakeUci copy a folder down) and
    // leaves out the one in the list already; its Add checks it, then it is listed and off the found list.
    function test_2b_run1_findAnEngineInAFolder() {
        onlyInRun(1)
        const berserk = TestRun.copyFakeEngine("berserk", ["FAKEUCI_NAME=Berserk 13 (fake)"])
        let folder = berserk.substring(0, berserk.lastIndexOf("\\"))   // <data>\test-engines\berserk
        folder = folder.substring(0, folder.lastIndexOf("\\"))           // <data>\test-engines (lc0 there too)
        openEngines()
        verify(app.item("findEnginesButton").enabled)
        compare(app.find("foundTitle").visible, false)
        // No UI test drives the native folder dialog: the folder goes to Engines.find, as its Accept does.
        Engines.find(folder)
        tryCompare(Engines, "finding", false, 20000)
        compare(Engines.foundEngines.length, 1, Engines.findStatus)
        compare(app.item("findStatus").text, "Found 1 engine; 1 is in the list already.")
        verify(app.find("foundTitle").visible)
        app.clickIn("found_0", "foundAdd_0")
        tryCompare(app.item("enginesMessage"), "text", "Berserk 13 (fake) was added.", 15000)
        compare(Engines.count, 3)
        compare(engineState("fakeuci-2"), "Checked")
        compare(Engines.foundEngines.length, 0)
        compare(app.find("foundTitle").visible, false)
        compare(Engines.defaultId, "fakeuci-1", "adding doesn't choose it")
        // Off the list again: the next tests have the bundled engine and Lc0 only.
        app.clickIn("engine_fakeuci-2", "engineRemove_fakeuci-2")
        tryCompare(Engines, "count", 2, 2000)
        closeEngines()
    }

    // BL-56: five found under two engines are more than the list's view holds; the find scrolls it to them.
    function test_2c_run1_aFindScrollsToTheFound() {
        onlyInRun(1)
        const ethereal = TestRun.copyFakeEngine("ethereal", ["FAKEUCI_NAME=Ethereal 14 (fake)"])
        TestRun.copyFakeEngine("igel", ["FAKEUCI_NAME=Igel 3 (fake)"])
        TestRun.copyFakeEngine("koivisto", ["FAKEUCI_NAME=Koivisto 9 (fake)"])
        TestRun.copyFakeEngine("rubichess", ["FAKEUCI_NAME=Koivisto 9 (fake)"])   // the same name
        let folder = ethereal.substring(0, ethereal.lastIndexOf("\\"))
        folder = folder.substring(0, folder.lastIndexOf("\\"))   // berserk (removed from the list) there too
        openEngines()
        const flick = app.item("enginesScroll").contentItem
        compare(flick.contentY, 0)
        Engines.find(folder)
        tryCompare(Engines, "finding", false, 20000)
        compare(Engines.foundEngines.length, 5, Engines.findStatus)
        // The new rows are placed over the next frames (late on a slow PC), and the scroll follows them.
        tryVerify(() => flick.contentHeight > flick.height, 3000, "the list overflows its view")
        // Two of one name show their paths; the others only on hover.
        for (let i = 0; i < 5; ++i) {
            const found = Engines.foundEngines[i]
            compare(app.item("foundPath_" + i).visible, found.name === "Koivisto 9 (fake)", found.path)
        }
        compare(app.item("enginePath_bundled").visible, false)
        const title = app.item("foundTitle")
        const top = () => title.mapToItem(app.item("enginesScroll"), 0, 0).y
        tryVerify(() => flick.contentY > 0 && top() >= 0 && top() + title.height <= flick.height, 3000,
                  "scrolled to Found: contentY " + flick.contentY + ", its title at " + top())
        closeEngines()
    }

    // The setup dialog says which engine plays and has no Chess960 for it; the robot plays it at level 3 with
    // the picker (no UCI_Elo), and the game names it.
    function test_3_run1_playTheChosenEngine() {
        onlyInRun(1)
        TestRun.setEngine(line, 0)
        app.click("computerCard")
        const dialog = app.item("computerDialog")
        tryVerify(() => dialog.opened, 3000)
        compare(app.item("computerRules").hasVariant, false, "no Chess960 for an engine without it")
        verify(app.item("computerEngineNote").visible)
        verify(app.item("computerEngineNote").text.indexOf(lc0Name) >= 0)
        compare(ChessConnector.LastLevel, 3)
        app.clickIn("computerSide", "computerSide_0")
        app.click("startComputerGameButton")
        app.waitForPage("game", 10000)
        app.waitClosed(dialog)
        app.waitBoardIdle()

        compare(ChessConnector.RobotEngineName, lc0Name)
        compare(ChessConnector.RobotEngineBundled, false)
        verify(app.item("opponentCard").detail.indexOf(lc0Name + " · level 3") >= 0, app.item("opponentCard").detail)
        app.dragPiece("e2", "e4")
        tryCompare(ChessConnector, "MoveCount", 2, 10000, "e4 and the robot's answer")
        app.waitBoardIdle()
        compare(app.pieceAt("e5"), "p", "the picker played the engine's best move (its other lines are far worse)")

        app.leaveToHome()
        const kept = GameLibrary.unfinishedGames[0]
        compare(kept.engineName, lc0Name)
        compare(kept.engineBundled, false)
    }

    // BL-06 step 3: the setup's Engine box. Lc0, the default and the last one picked, is offered; the bundled
    // engine picked plays this game, and its Rematch, while the default stays Lc0.
    function test_3b_run1_theSetupPicksTheEngine() {
        onlyInRun(1)
        TestRun.setEngine(line, 0)
        app.click("computerCard")
        const dialog = app.item("computerDialog")
        tryVerify(() => dialog.opened, 3000)
        const box = app.item("computerEngine")
        verify(box.visible, "two engines: a choice")
        compare(box.count, 2)
        compare(box.displayText, lc0Name + " (default)")
        compare(AppSettings.computerEngine, "fakeuci-1", "the last one picked")

        app.click("computerEngine")
        tryVerify(() => box.popup.opened, 3000, "the Engine box's list open")   // a click during its enter animation misses
        app.click("computerEngine_bundled")
        tryCompare(dialog.engine, "engineId", "bundled", 2000)
        compare(box.displayText, "FakeUci (Chess++ tests)")
        compare(app.item("computerEngineNote").visible, false, "the bundled engine's games are rated")
        compare(app.item("computerRules").hasVariant, true, "it plays Chess960")
        app.clickIn("computerSide", "computerSide_0")
        app.click("startComputerGameButton")
        app.waitForPage("game", 10000)
        app.waitClosed(dialog)
        app.waitBoardIdle()
        compare(AppSettings.computerEngine, "bundled")
        compare(Engines.defaultId, "fakeuci-1", "the default stays")
        compare(ChessConnector.RobotEngineBundled, true)
        compare(ChessConnector.RobotEngineName, "FakeUci (Chess++ tests)")
        app.dragPiece("e2", "e4")
        tryCompare(ChessConnector, "MoveCount", 2, 10000, "e4 and the robot's answer")
        app.waitBoardIdle()

        ChessConnector.resignGame()
        tryVerify(() => ChessConnector.GameResult !== "", 3000, "resigned")
        ChessConnector.rematch()
        tryVerify(() => ChessConnector.GameResult === "", 5000, "the rematch: a new game")
        compare(ChessConnector.RobotEngineBundled, true, "Rematch keeps the game's engine")
        compare(ChessConnector.RobotEngineName, "FakeUci (Chess++ tests)")
        app.waitBoardIdle()
        app.leaveToHome()

        app.click("computerCard")
        tryVerify(() => dialog.opened, 3000)
        compare(app.item("computerEngine").displayText, "FakeUci (Chess++ tests)", "the last one picked")
        dialog.reject()
        app.waitClosed(dialog)
    }

    // A drive unplugged: the chosen engine's file is gone when the app starts next.
    function test_4_run1_theEnginesFileGoes() {
        onlyInRun(1)
        const path = Engines.path
        verify(path.indexOf("lc0\\FakeUci.exe") >= 0, path)
        tryVerify(() => TestRun.removeFile(path), 10000, "the robot's engine process has ended")
    }

    // ── Run 2: the app started again ──
    function test_5_run2_theBundledEnginePlaysAndTheWindowSaysWhy() {
        onlyInRun(2)
        app.waitForPage("home")
        tryVerify(() => app.recentMessages().some(t => t.indexOf(lc0Name + " wasn't found at") === 0), 5000,
                  "the window said it: " + app.recentMessages())
        compare(Engines.bundled, true)
        compare(Engines.defaultId, "fakeuci-1", "the choice stays")
        tryCompare(Engines, "state", "ok", 5000)

        openEngines()
        compare(engineState("fakeuci-1"), "Missing")
        compare(engineState("bundled"), "In use")
        app.clickIn("engine_fakeuci-1", "engineRemove_fakeuci-1")
        tryCompare(Engines, "count", 1, 2000)
        compare(Engines.defaultId, "bundled")
        closeEngines()

        // The bundled engine plays Chess960 again.
        app.click("computerCard")
        const dialog = app.item("computerDialog")
        tryVerify(() => dialog.opened, 3000)
        compare(app.item("computerRules").hasVariant, true)
        compare(app.item("computerEngineNote").visible, false)
        compare(app.item("computerEngine").visible, false, "one engine: no choice")
        dialog.reject()
        app.waitClosed(dialog)
    }

    // BL-06 step 3: the Lc0 game of run 1 is continued, its engine gone: the window asks, then the bundled
    // engine goes on, a stretch of its own; the record names both and isn't the bundled engine's alone.
    function test_6_run2_continueWithoutItsEngine() {
        onlyInRun(2)
        const kept = GameLibrary.unfinishedGames.find(g => g.engineName === lc0Name)
        verify(kept !== undefined, "run 1's Lc0 game kept")
        verify(!ChessConnector.continueGame(kept.id), "not yet: the window asks")
        const confirm = app.item("continueWithoutEngineConfirm")
        tryVerify(() => confirm.opened, 3000)
        verify(confirm.text.indexOf(lc0Name + " isn't there any more") === 0, confirm.text)
        verify(confirm.text.indexOf("FakeUci (Chess++ tests)") > 0, confirm.text)
        compare(app.pageName(), "home", "nothing changed yet")

        TestRun.setEngine(line, 0)
        app.clickIn("continueWithoutEngineConfirm", "acceptButton")
        app.waitForPage("game", 10000)
        app.waitClosed(confirm)
        app.waitBoardIdle()
        compare(ChessConnector.MoveCount, 2)
        compare(ChessConnector.RobotEngineName, lc0Name + ", then FakeUci (Chess++ tests)")
        compare(ChessConnector.RobotEngineBundled, false)
        app.dragPiece("g1", "f3")
        tryCompare(ChessConnector, "MoveCount", 4, 10000, "Nf3 and the bundled engine's answer")
        app.waitBoardIdle()
        compare(app.pieceAt("c6"), "n")
        app.leaveToHome()
        const after = GameLibrary.games.find(g => g.id === kept.id)
        compare(after.engineName, lc0Name + ", then FakeUci (Chess++ tests)")
        compare(after.engineBundled, false)
    }
}
