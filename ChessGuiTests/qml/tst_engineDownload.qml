import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests

// ui-test-engine: none
// ui-test-runs: 2
// BL-53 step 2: Stockfish from (fake) GitHub. Run 1, no engine: Settings' Download Stockfish opens the Engines dialog
// and asks; Cancel at the question and during the download; a broken file and Try again; then the app has its engine and a game
// against it. Run 2, the next start: the downloaded one plays; offline and Try again; the update, with the dialog closed,
// and the old version deleted.
TestCase {
    id: test
    name: "EngineDownload"
    when: windowShown

    AppDriver { id: app; test: test }

    function initTestCase() { app.start() }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function onlyInRun(run) {
        if (TestRun.run !== run)
            skip("run " + run + " only (this is run " + TestRun.run + ")")
    }
    function row() { return app.item("download_stockfish") }
    function text() { return app.item("downloadText_stockfish").text }
    function openSettings() {
        app.click("settingsButton")
        app.waitForPage("settings")
        app.scrollIntoView("manageEnginesButton")
    }
    function closeEngines() {
        const dialog = app.item("enginesDialog")
        app.clickIn("enginesDialog", "enginesDoneButton")
        app.waitClosed(dialog)
    }
    function answer(button) {
        const question = app.item("downloadConfirm")
        tryVerify(() => question.opened, 5000, "the question")
        app.clickIn("downloadConfirm", button)
        app.waitClosed(question)
    }

    // ── Run 1 ──
    function test_1_run1_askedBeforeItStarts() {
        onlyInRun(1)
        app.createFirstProfile("Tester")
        tryCompare(AppInfo, "engineState", "missing", 10000)
        FakeDownloads.setStockfish("18")
        openSettings()
        verify(app.item("engineRow").description.indexOf("Download Stockfish") > 0)
        app.click("downloadStockfishButton")
        const question = app.item("downloadConfirm")
        tryVerify(() => question.opened, 5000, "asked once the version is known")
        compare(question.title, "Download Stockfish 18?")
        verify(question.text.indexOf("github.com/official-stockfish/Stockfish") > 0, question.text)
        verify(question.text.indexOf("GNU GPL 3") > 0, question.text)
        keyClick(Qt.Key_Escape)   // the question's, not the dialog's under it
        app.waitClosed(question)
        verify(app.item("enginesDialog").opened)
        compare(FakeDownloads.zipRequests(), 0, "nothing downloaded without the click")
        compare(row().state, "offer")
    }

    function test_2_run1_cancelled() {
        onlyInRun(1)
        FakeDownloads.hold()
        app.clickIn("download_stockfish", "downloadButton_stockfish")
        answer("acceptButton")
        tryVerify(() => EngineDownloads.progress > 0.3, 10000, "half of it is here")
        compare(row().state, "running")
        verify(text().indexOf("Downloading: ") === 0, text())
        verify(app.item("downloadBar_stockfish").visible)
        app.clickIn("download_stockfish", "downloadCancel_stockfish")
        tryCompare(EngineDownloads, "running", false, 2000)
        compare(row().state, "offer")
        compare(AppInfo.engineState, "missing")
    }

    function test_3_run1_failedThenTriedAgain() {
        onlyInRun(1)
        TestRun.useDownloadedEngine()
        FakeDownloads.setBroken(true)
        app.clickIn("download_stockfish", "downloadButton_stockfish")
        answer("acceptButton")
        tryVerify(() => row().state === "failed", 10000)
        verify(text().indexOf("SHA-256") > 0, text())
        compare(app.item("downloadButton_stockfish").text, "Try again")
        compare(AppInfo.engineState, "missing")
        FakeDownloads.setBroken(false)
        app.clickIn("download_stockfish", "downloadButton_stockfish")
        tryCompare(AppInfo, "engineState", "ok", 30000)
        compare(Engines.name, "Stockfish 18")
        verify(Engines.bundled, "the app's own, not one more in the list")
        compare(Engines.count, 1)
        tryVerify(() => !row().visible, 2000, "nothing more to offer")
        verify(app.item("enginesMessage").text.indexOf("Stockfish 18 is here") === 0)
        closeEngines()
        compare(app.item("engineRow").description, "Stockfish 18 · in use")
        verify(!app.item("downloadStockfishButton").visible)
        app.click("backButton")
        app.waitForPage("home")
    }

    function test_4_run1_aGameAgainstIt() {
        onlyInRun(1)
        app.startComputerGame("e2e4 e7e5", 0)
        app.clickMove("e2", "e4")
        app.waitPiece("e5", "p", 10000)
        verify(ChessConnector.RobotEngineBundled, "so the game is rated")
        compare(ChessConnector.RobotEngineName, "Stockfish 18")
        app.waitBoardIdle()
        app.leaveToHome()
    }

    // ── Run 2 ──
    function test_5_run2_foundAtTheNextStartAndOffline() {
        onlyInRun(2)
        tryCompare(AppInfo, "engineState", "missing", 10000)   // the run's CHESS_ENGINE_PATH wins over the downloaded one
        TestRun.useDownloadedEngine()
        Engines.probe()
        tryCompare(AppInfo, "engineState", "ok", 10000)
        compare(Engines.name, "Stockfish 18")
        if (app.pageName() === "login")
            app.pickProfile("Tester")
        app.waitForPage("home")
        FakeDownloads.setStockfish("19")
        FakeDownloads.setOnline(false)
        openSettings()
        app.click("manageEnginesButton")
        tryVerify(() => app.find("download_stockfish")?.state === "unreachable", 10000)
        verify(!app.find("downloadConfirm")?.visible)
        FakeDownloads.setOnline(true)
        app.clickIn("download_stockfish", "downloadButton_stockfish")
        tryVerify(() => row().state === "offer", 10000)
        verify(row().update)
        compare(app.item("downloadButton_stockfish").text, "Update")
    }

    function test_6_run2_updatedWithTheDialogClosed() {
        onlyInRun(2)
        const old = Engines.path
        FakeDownloads.hold()
        app.clickIn("download_stockfish", "downloadButton_stockfish")
        answer("acceptButton")
        tryVerify(() => EngineDownloads.progress > 0.3, 10000)
        closeEngines()
        verify(EngineDownloads.running, "goes on")
        FakeDownloads.release()
        app.waitMessage("Stockfish 19 is here: the robot plays it from the next game on.", 30000)
        compare(Engines.name, "Stockfish 19")
        verify(Engines.path !== old)
        compare(TestRun.filesIn(old.substring(0, old.lastIndexOf("\\"))).length, 0, "the old version is deleted")
        app.click("backButton")
        app.waitForPage("home")
    }
}
