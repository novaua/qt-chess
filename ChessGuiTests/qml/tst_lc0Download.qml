import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests

// ui-test-runs: 2
// BL-53 step 3: Lc0 and the Maia networks from (fake) GitHub, by clicks alone. Lc0 joins the engines' list; the three
// networks come in one job (cancelled, one that fails, Try again for the rest) and bring their characters; run 2, the next start: its update keeps them;
// Remove deletes the downloads and offers Lc0 again.
TestCase {
    id: test
    name: "Lc0Download"
    when: windowShown

    readonly property string lc0: "fakeuci-1"   // its id in the list: the exe is FakeUci's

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
        tryVerify(() => app.item("enginesDialog").opened, 3000)
    }
    function closeEngines() {
        const dialog = app.item("enginesDialog")
        app.clickIn("enginesDialog", "enginesDoneButton")
        app.waitClosed(dialog)
        app.click("backButton")
        app.waitForPage("home")
    }
    function answer(button) {
        const question = app.item("downloadConfirm")
        tryVerify(() => question.opened, 5000, "the question")
        app.clickIn("downloadConfirm", button)
        app.waitClosed(question)
    }
    function folderOf(path) { return path.substring(0, path.lastIndexOf("\\")) }
    function maiaButton() { return app.item("getMaia_" + lc0) }

    function test_1_run1_lc0JoinsTheList() {
        onlyInRun(1)
        app.createFirstProfile("Tester")
        tryCompare(Engines, "state", "ok", 5000)
        FakeDownloads.setLc0("0.31.0")
        openEngines()
        tryVerify(() => app.item("download_lc0").state === "offer", 10000)
        verify(app.item("downloadText_lc0").text.indexOf("the Maia characters need it") > 0)
        app.clickIn("download_lc0", "downloadButton_lc0")
        const question = app.item("downloadConfirm")
        tryVerify(() => question.opened, 5000)
        compare(question.title, "Download Lc0 0.31.0?")
        verify(question.text.indexOf("github.com/LeelaChessZero/lc0") > 0, question.text)
        answer("acceptButton")
        tryCompare(Engines, "count", 2, 30000)
        tryCompare(app.item("enginesMessage"), "text", "Lc0 0.31.0 is here, in the list of engines.")
        verify(!app.item("download_lc0").visible, "nothing more to offer")
        compare(app.item("engineState_" + lc0).text, "Checked")
        verify(Engines.bundled, "Stockfish stays the one in use")
        verify(app.item("engine_" + lc0).download.endsWith(" MB"))
    }

    function test_2_run1_theMaiaNetworksCancelled() {
        onlyInRun(1)
        app.scrollIntoView("getMaia_" + lc0)
        compare(maiaButton().text, "Get the Maia networks")
        app.click("getMaia_" + lc0)
        const question = app.item("downloadConfirm")
        tryVerify(() => question.opened, 5000)
        verify(question.text.indexOf("3 networks") === 0, question.text)
        verify(question.text.indexOf("github.com/CSSLab/maia-chess") > 0, question.text)
        verify(question.text.indexOf("GNU GPL 3") > 0, question.text)
        answer("cancelButton")
        compare(FakeDownloads.networkRequests(), 0, "nothing downloaded without the click")

        FakeDownloads.hold()
        app.click("getMaia_" + lc0)
        answer("acceptButton")
        tryCompare(EngineDownloads, "running", true, 2000)
        tryCompare(app.item("maiaText_" + lc0), "text", "Downloading maia-1100.pb.gz (1 of 3)…")
        app.scrollIntoView("cancelMaia_" + lc0)
        app.click("cancelMaia_" + lc0)
        tryCompare(EngineDownloads, "running", false, 2000)
        compare(maiaButton().text, "Get the Maia networks")
        compare(app.find("network_maia-1100.pb.gz"), null)
    }

    function test_3_run1_oneFailsAndTheRestIsTriedAgain() {
        onlyInRun(1)
        FakeDownloads.setMissing("maia-1500.pb.gz")
        app.scrollIntoView("getMaia_" + lc0)
        app.click("getMaia_" + lc0)
        answer("acceptButton")
        tryVerify(() => maiaButton().visible && maiaButton().text === "Try again", 20000)
        verify(app.item("maiaText_" + lc0).text.indexOf("doesn't have the file") > 0, app.item("maiaText_" + lc0).text)
        verify(app.find("network_maia-1100.pb.gz") !== null, "the one that came stays")
        FakeDownloads.setMissing("")
        const asked = FakeDownloads.networkRequests()
        app.scrollIntoView("getMaia_" + lc0)
        app.click("getMaia_" + lc0)
        tryVerify(() => !EngineDownloads.running && app.find("network_maia-1900.pb.gz") !== null, 20000)
        compare(FakeDownloads.networkRequests(), asked + 2, "only the two that were missing")
        verify(!maiaButton().visible)
        verify(app.item("enginesMessage").text.indexOf("The Maia networks are here") === 0)
        closeEngines()
        compare(Characters.available.length, 8)
        verify(Engines.choose(lc0))
    }

    // Run 2, the next start: a newer Lc0 is out.
    function test_4_run2_anUpdateKeepsThem() {
        onlyInRun(2)
        FakeDownloads.setLc0("0.32.1")
        if (app.pageName() === "login")
            app.pickProfile("Tester")
        app.waitForPage("home")
        tryCompare(Engines, "name", "Lc0 v0.31.0", 10000)
        const old = Engines.path
        openEngines()
        tryVerify(() => app.item("download_lc0").state === "offer", 10000)
        compare(app.item("downloadButton_lc0").text, "Update")
        FakeDownloads.setBroken(true)
        app.clickIn("download_lc0", "downloadButton_lc0")
        answer("acceptButton")
        tryCompare(app.item("download_lc0"), "state", "failed", 10000)
        compare(Engines.path, old, "the old one stays")
        FakeDownloads.setBroken(false)
        app.clickIn("download_lc0", "downloadButton_lc0")   // Try again: asked before
        tryCompare(Engines, "name", "Lc0 v0.32.1", 30000)
        compare(Engines.count, 2)
        compare(app.item("engineState_" + lc0).text, "In use")
        verify(!app.item("download_lc0").visible)
        verify(!maiaButton().visible, "its networks stayed")
        tryVerify(() => TestRun.filesIn(folderOf(old)).length === 0, 5000, "the old version is deleted")
    }

    function test_5_run2_removeDeletesTheDownloads() {
        onlyInRun(2)
        const engine = Engines.path
        const network = app.item("network_maia-1100.pb.gz").modelData
        compare(network.download, "1 MB")
        app.scrollIntoView("networkRemove_maia-1100.pb.gz")
        app.click("networkRemove_maia-1100.pb.gz")
        tryVerify(() => app.find("network_maia-1100.pb.gz") === null, 3000)
        compare(TestRun.filesIn(folderOf(network.path)).length, 2)
        verify(maiaButton().visible, "offered again")

        app.scrollIntoView("engineRemove_" + lc0)
        app.click("engineRemove_" + lc0)
        tryCompare(Engines, "count", 1, 3000)
        verify(Engines.bundled)
        tryVerify(() => TestRun.filesIn(folderOf(engine)).length === 0, 5000, "deleted")
        tryVerify(() => TestRun.filesIn(folderOf(network.path)).length === 0, 5000)
        tryVerify(() => app.item("download_lc0").visible, 3000, "offered again")
        closeEngines()
        compare(Characters.available.length, 5)
    }
}
