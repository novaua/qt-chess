import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// BL-54 step 3: the Maia characters (Lc0 is a FakeUci copy that plays with network files). Without a network the
// setup dialog says what to add; the Engines dialog adds one (a broken one is refused with its reason) and its
// character is offered; a game against it, castling included; no Chess960; Rematch and Continue once its network
// was removed go on at a plain level.
TestCase {
    id: test
    name: "Maia"
    when: windowShown

    readonly property string lc0Name: "Lc0 v0.32.1 (fake)"
    readonly property string net: "maia-1500.pb.gz"
    // Maia castles on ply 8: its policy says e8h8.
    readonly property string line: "e2e4 e7e5 g1f3 g8f6 f1c4 f8c5 d2d3 e8g8"

    AppDriver { id: app; test: test }

    function initTestCase() { app.start() }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function openCharacters() {
        app.click("computerCard")
        const dialog = app.item("computerDialog")
        tryVerify(() => dialog.opened, 3000, "the vs computer dialog open")
        app.clickIn("computerOpponents", "computerOpponents_1")
        verify(dialog.vsCharacter)
        return dialog
    }
    function cancel(dialog) {
        dialog.reject()
        app.waitClosed(dialog)
    }

    function addNetwork(name, text) {
        verify(Engines.addNetwork("fakeuci-1", TestRun.writeTestFile(name, text)))
        tryCompare(Engines, "adding", false, 15000)
    }

    function test_1_withoutANetworkItSaysWhatToAdd() {
        app.createFirstProfile("Tester")
        tryCompare(Engines, "state", "ok", 5000)
        let dialog = openCharacters()
        compare(app.item("networkHint").visible, false, "no Lc0: nothing said")
        cancel(dialog)

        const path = TestRun.copyFakeEngine("lc0", ["FAKEUCI_NAME=" + lc0Name, "FAKEUCI_NETWORKS=1",
                                                         "FAKEUCI_WITHOUT=UCI_Elo UCI_LimitStrength"])
        verify(Engines.add(path))
        tryCompare(Engines, "count", 2, 15000)
        dialog = openCharacters()
        compare(Characters.available.length, 5)
        verify(app.item("networkHint").visible)
        verify(app.item("networkHint").text.indexOf(lc0Name + " can play like a human with a Maia network") === 0)
        cancel(dialog)
    }

    function test_2_theEnginesDialogAddsOne() {
        app.click("settingsButton")
        app.waitForPage("settings")
        app.scrollIntoView("manageEnginesButton")
        app.click("manageEnginesButton")
        const dialog = app.item("enginesDialog")
        tryVerify(() => dialog.opened, 3000, "the Engines dialog open")
        compare(app.item("networks_bundled").visible, false)
        verify(app.item("networks_fakeuci-1").visible)
        verify(app.item("addNetwork_fakeuci-1").enabled)

        // No UI test drives the native file dialog: the path goes to Engines.addNetwork, as its Accept does.
        addNetwork("maia-1100.pb.gz", "broken")
        compare(app.item("enginesMessage").text, "maia-1100.pb.gz wasn't added: The file is truncated.")
        compare(app.find("network_maia-1100.pb.gz"), null)
        addNetwork(net, "a network")
        compare(app.item("enginesMessage").text, net + " was added.")
        tryVerify(() => app.find("network_" + net) !== null, 3000, "listed")
        compare(app.item("networkState_" + net).text, "Checked")
        verify(app.item("networkRemove_" + net).visible)

        app.clickIn("enginesDialog", "enginesDoneButton")
        app.waitClosed(dialog)
        app.click("backButton")
        app.waitForPage("home")
    }

    function test_3_aGameAgainstMaia() {
        TestRun.setEngine(line, 0)
        const dialog = openCharacters()
        compare(app.item("networkHint").visible, false)
        compare(Characters.available.length, 6)
        app.scrollIntoView("character_maia-1500")
        app.clickIn("characterPicker", "character_maia-1500")
        compare(dialog.character.name, "Maia 1500")
        verify(app.item("characterNote").text.indexOf("Plays on " + lc0Name) === 0, app.item("characterNote").text)
        compare(app.item("computerRules").hasVariant, false, "standard chess only")
        AppSettings.chess960 = true   // the last choice
        app.scrollIntoView("computerSide_0")
        app.clickIn("computerSide", "computerSide_0")
        app.click("startComputerGameButton")
        app.waitForPage("game", 10000)
        app.waitClosed(dialog)
        app.waitBoardIdle()
        compare(AppSettings.chess960, true, "kept: this game had no choice")
        AppSettings.chess960 = false
        compare(ChessConnector.GameTitle, "vs Maia 1500")
        compare(ChessConnector.RobotEngineName, lc0Name)
        compare(app.item("opponentCard").detail, "Human-like")

        const mine = [["e2", "e4"], ["g1", "f3"], ["f1", "c4"], ["d2", "d3"]]
        for (let i = 0; i < mine.length; ++i) {
            app.dragPiece(mine[i][0], mine[i][1])
            tryCompare(ChessConnector, "MoveCount", 2 * i + 2, 10000, "Maia's answer to " + mine[i])
            app.waitBoardIdle()
        }
        compare(app.pieceAt("g8"), "k", "it castled")
        compare(app.pieceAt("f8"), "r")
        verify(ChessConnector.pgn("").indexOf("[Black \"Maia 1500 (" + lc0Name + ")\"]") >= 0)
    }

    function test_4_notInAChess960Game() {
        verify(!ChessConnector.startCharacterGame("maia-1500", 0, 0, 0, 3), "refused")
        compare(ChessConnector.GameTitle, "vs Maia 1500", "the game stays")
        ChessConnector.resignGame()
        tryVerify(() => ChessConnector.GameResult !== "", 3000, "resigned")
        compare(GameLibrary.games[0].rated, false)
        // A Chess960 position to play from: only those that play it are offered.
        const dialog = app.item("computerDialog")
        dialog.openFrom({ gameId: "x", ply: 2, move: "", whiteToMove: true, engineId: "", characterId: "ember", chess960: true })
        tryVerify(() => dialog.opened, 3000)
        verify(dialog.vsCharacter)
        compare(app.item("characterPicker").characters.length, 5)
        cancel(dialog)
        dialog.from = ({})
    }

    // Its network removed after the game: the rematch goes on at the level that replaces it, and says so.
    function test_5_aRematchWithoutItsNetwork() {
        Engines.removeNetwork("fakeuci-1", net)
        compare(Characters.available.length, 5)
        TestRun.setEngine(line, 0)
        ChessConnector.rematch()
        tryVerify(() => ChessConnector.GameResult === "", 5000, "the rematch: a new game")
        compare(ChessConnector.Character.characterId, undefined)
        compare(ChessConnector.OpponentName, "Robot")
        compare(ChessConnector.LastLevel, 3)
        verify(ChessConnector.RobotEngineBundled)
        verify(app.item("opponentCard").avatarUrl.endsWith("/robot.png"))
        tryVerify(() => (app.window.messages.message?.text ?? "").indexOf("Maia 1500 can't play here any more") === 0, 3000, "said")
        tryCompare(ChessConnector, "MoveCount", 1, 10000, "the robot's first move")
        app.waitBoardIdle()
        app.leaveToHome()
    }

    function test_6_continueWithoutItsNetwork() {
        addNetwork(net, "a network")
        verify(ChessConnector.startCharacterGame("maia-1500", 0))
        app.waitForPage("game", 10000)
        app.waitBoardIdle()
        app.dragPiece("e2", "e4")
        tryCompare(ChessConnector, "MoveCount", 2, 10000)
        app.waitBoardIdle()
        app.leaveToHome()
        const id = GameLibrary.unfinishedGames.find(g => g.characterName === "Maia 1500").id
        Engines.removeNetwork("fakeuci-1", net)
        verify(!ChessConnector.continueGame(id), "not yet: the window asks")
        const confirm = app.item("continueWithoutEngineConfirm")
        tryVerify(() => confirm.opened, 3000)
        verify(confirm.text.indexOf("Maia 1500 can't play here any more.") === 0, confirm.text)
        confirm.reject()
        app.waitClosed(confirm)
    }

    // Its network goes while the dialog is open: the character that would play is the one shown.
    function test_7_goneWhileChoosing() {
        addNetwork(net, "a network")
        app.waitForPage("home")
        const dialog = openCharacters()
        app.scrollIntoView("character_maia-1500")
        app.clickIn("characterPicker", "character_maia-1500")
        compare(dialog.character.name, "Maia 1500")
        Engines.removeNetwork("fakeuci-1", net)
        compare(app.item("characterPicker").selected, dialog.character.characterId)
        verify(app.item("characterBio").text !== "")
        cancel(dialog)
    }
}
