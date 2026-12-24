import QtQuick
import QtTest
import ChessPlusPlus
import ChessGuiTests
import "qrc:/qml"   // AppSettings

// BL-54 step 2: characters on Stockfish (FakeUci here). The setup dialog's Levels | Characters and its list; a
// game against Ember from the dialog to the result: its card, the title, the record (never rated), the statistics,
// the PGN; Rematch and Continue keep it; Play from here offers it; a kept game whose character isn't there any
// more asks, and a plain level goes on.
TestCase {
    id: test
    name: "Characters"
    when: windowShown

    readonly property string line: "e2e4 e7e5 g1f3 b8c6"

    AppDriver { id: app; test: test }

    function initTestCase() { app.start() }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() { app.stop() }

    function openDialog() {
        app.click("computerCard")
        const dialog = app.item("computerDialog")
        tryVerify(() => dialog.opened, 3000, "the vs computer dialog open")
        return dialog
    }

    function test_01_theDialogOffersThem() {
        app.createFirstProfile("Tester")
        tryCompare(Engines, "state", "ok", 5000)
        const dialog = openDialog()
        compare(dialog.vsCharacter, false, "levels at first")
        verify(app.item("computerLevel").visible)
        verify(!app.item("characterPicker").visible)

        app.clickIn("computerOpponents", "computerOpponents_1")
        verify(dialog.vsCharacter)
        verify(!app.item("computerLevel").visible, "no level for a character")
        verify(app.item("characterPicker").visible)
        compare(Characters.available.length, 5)
        compare(dialog.character.characterId, "pip", "the first one until one is picked")
        verify(app.item("characterNote").text.indexOf("aren't rated") > 0, app.item("characterNote").text)
        verify(app.item("computerRules").hasVariant, "a Stockfish character plays Chess960")

        app.clickIn("characterPicker", "character_ember")
        compare(dialog.character.name, "Ember")
        compare(app.item("characterStrength").text, "· Casual")
        verify(app.item("characterBio").text.indexOf("Attacks first") === 0)
        dialog.reject()
        app.waitClosed(dialog)
        compare(AppSettings.vsCharacter, false, "cancelled: nothing remembered")
    }

    // The smallest window (BL-64): all of it fits; the variant and the clock unfolded, it scrolls to them.
    function test_01b_theDialogInASmallWindow() {
        const window = app.window
        const width = window.width, height = window.height
        window.width = window.minimumWidth
        window.height = window.minimumHeight
        const dialog = openDialog()
        app.clickIn("computerOpponents", "computerOpponents_1")
        const flick = app.item("computerDialogBody").contentItem
        app.laidOut()
        tryVerify(() => flick.contentHeight <= flick.height, 3000,
                  "fits: " + flick.contentHeight + " in " + flick.height)
        verify(dialog.height <= window.height, "inside the window: " + dialog.height)
        app.clickIn("characterPicker", "character_merlin")
        compare(dialog.character.name, "Merlin")

        const rules = app.item("computerRules")
        app.clickIn("computerRules", "rulesLine")
        verify(rules.expanded)
        const clock = app.item("rulesClock")   // a dialog's items: the last one, the clock, in view
        const bottom = () => clock.mapToItem(flick, 0, clock.height).y
        tryVerify(() => clock.visible && clock.height > 0 && bottom() <= flick.height + 1, 3000, "scrolled to the clock: " + bottom())
        verify(dialog.height <= window.height, "still inside the window: " + dialog.height)
        app.clickIn("computerRules", "rulesLine")
        verify(!rules.expanded, "folded again")
        dialog.reject()
        app.waitClosed(dialog)
        window.width = width
        window.height = height
    }

    // BL-66: the levels help scrolls there too: its last text can be reached.
    function test_01c_theLevelsHelpInASmallWindow() {
        const window = app.window
        const width = window.width, height = window.height
        window.width = window.minimumWidth
        window.height = window.minimumHeight
        const dialog = openDialog()
        app.clickIn("computerOpponents", "computerOpponents_0")
        dialog.levelsHelpRequested()
        const help = app.item("levelsHelp")
        tryVerify(() => help.opened, 3000, "the levels help open")   // Esc does nothing while it fades in
        const body = app.item("levelsHelpBody")
        tryVerify(() => body.visible && body.contentItem.contentHeight > body.contentItem.height, 3000, "taller than its view")
        const last = app.item("levelsHelpNote")
        const flick = body.contentItem
        flick.contentY = flick.contentHeight - flick.height
        verify(last.mapToItem(flick, 0, last.height).y <= flick.height + 1, "the last text in view")
        keyClick(Qt.Key_Escape)
        tryVerify(() => dialog.opened, 3000, "back in the setup")
        dialog.reject()
        app.waitClosed(dialog)
        window.width = width
        window.height = height
    }

    function test_02_aGameAgainstEmber() {
        const level = ChessConnector.LastLevel
        TestRun.setEngine(line, 0)
        const dialog = openDialog()
        app.clickIn("computerOpponents", "computerOpponents_1")
        app.clickIn("characterPicker", "character_ember")
        app.clickIn("computerSide", "computerSide_0")
        app.click("startComputerGameButton")
        app.waitForPage("game", 10000)
        app.waitClosed(dialog)
        app.waitBoardIdle()

        compare(ChessConnector.GameTitle, "vs Ember")
        compare(ChessConnector.Character.characterId, "ember")
        const card = app.item("opponentCard")
        compare(card.name, "Ember")
        compare(card.detail, "Casual")
        verify(card.avatarUrl.endsWith("/dragon.png"), card.avatarUrl)
        verify(card.avatarTip.indexOf("Plays on FakeUci (Chess++ tests)") > 0, card.avatarTip)
        compare(ChessConnector.LastLevel, level, "the last level stays")

        app.dragPiece("e2", "e4")
        tryCompare(ChessConnector, "MoveCount", 2, 10000, "e4 and Ember's answer")
        app.waitBoardIdle()
        compare(app.pieceAt("e5"), "p")
    }

    // Left and continued: still Ember, its avatar too.
    function test_03_continueKeepsIt() {
        app.leaveToHome()
        const kept = GameLibrary.unfinishedGames[0]
        compare(kept.characterName, "Ember")
        compare(kept.level, 0)
        verify(ChessConnector.continueOnlyGame())
        app.waitForPage("game", 10000)
        app.waitBoardIdle()
        compare(ChessConnector.Character.characterId, "ember")
        compare(app.item("opponentCard").name, "Ember")
        verify(app.item("opponentCard").avatarUrl.endsWith("/dragon.png"))
        app.dragPiece("g1", "f3")
        tryCompare(ChessConnector, "MoveCount", 4, 10000, "Nf3 and Ember's answer")
        app.waitBoardIdle()
    }

    function test_04_theResult_NeverRated() {
        const pgn = ChessConnector.pgn("")
        verify(pgn.indexOf("[Event \"Casual game vs Ember\"]") >= 0, pgn)
        verify(pgn.indexOf("[Black \"Ember (FakeUci (Chess++ tests))\"]") >= 0, pgn)
        ChessConnector.resignGame()
        tryVerify(() => ChessConnector.GameResult !== "", 3000, "resigned")
        compare(GameLibrary.games[0].rated, false)
        compare(GameLibrary.ratedGames, 0)
        const row = UserManager.statistics.find(r => r.kind === "character")
        verify(row !== undefined, "the statistics have Ember")
        compare(row.name, "Ember")
        compare(row.losses, 1)
    }

    // Play from here, while reviewing the finished game: Ember offered, though Levels is chosen last.
    function test_05_playFromHereOffersIt() {
        AppSettings.vsCharacter = false
        ChessConnector.reviewTo(2)
        tryCompare(ChessConnector.PlayFromHere, "characterId", "ember", 2000)
        const dialog = app.item("computerDialog")
        dialog.openFrom(ChessConnector.PlayFromHere)
        tryVerify(() => dialog.opened, 3000)
        verify(dialog.vsCharacter)
        compare(dialog.character.characterId, "ember")
        app.click("startComputerGameButton")
        app.waitClosed(dialog)
        tryCompare(ChessConnector, "MoveCount", 2, 5000)
        app.waitBoardIdle()
        compare(ChessConnector.GameTitle, "vs Ember")
        compare(AppSettings.vsCharacter, false, "Play from here doesn't change the last choice")
        app.dragPiece("g1", "f3")
        tryCompare(ChessConnector, "MoveCount", 4, 10000)
        app.waitBoardIdle()
        compare(GameLibrary.games[0].forkPly, 2)
        compare(GameLibrary.games[0].characterName, "Ember")
    }

    function test_06_rematchKeepsIt() {
        ChessConnector.resignGame()
        tryVerify(() => ChessConnector.GameResult !== "", 3000, "resigned")
        TestRun.setEngine(line, 0)
        ChessConnector.rematch()   // the player is Black now: Ember begins
        tryVerify(() => ChessConnector.GameResult === "", 5000, "the rematch: a new game")
        compare(ChessConnector.Character.characterId, "ember")
        tryCompare(ChessConnector, "MoveCount", 1, 10000, "Ember's first move")
        app.waitBoardIdle()
        compare(app.item("opponentCard").name, "Ember")
        app.leaveToHome()
    }

    // A level's game after it: the robot again, and the dialog remembers each choice.
    function test_07_aLevelAgain() {
        AppSettings.vsCharacter = false
        app.startComputerGame(line, 0)
        app.waitBoardIdle()
        compare(ChessConnector.Character.characterId, undefined)
        compare(ChessConnector.OpponentName, "Robot")
        verify(ChessConnector.GameTitle.indexOf("vs Robot") === 0)
        verify(app.item("opponentCard").avatarUrl.endsWith("/robot.png"), app.item("opponentCard").avatarUrl)
        app.dragPiece("e2", "e4")
        tryCompare(ChessConnector, "MoveCount", 2, 10000)
        app.waitBoardIdle()
        app.leaveToHome()
        compare(GameLibrary.games[0].characterName, "", "no character in a level's record")
        const dialog = openDialog()
        compare(dialog.vsCharacter, false)
        compare(dialog.character.characterId, "ember", "the last one picked")
        dialog.reject()
        app.waitClosed(dialog)
    }

    // The character of a kept game isn't there any more: the window asks, then a level of the bundled engine goes on.
    function test_08_continueWithoutIt() {
        const id = TestRun.addGoneCharacterGame()
        verify(!ChessConnector.continueGame(id), "not yet: the window asks")
        const confirm = app.item("continueWithoutEngineConfirm")
        tryVerify(() => confirm.opened, 3000)
        verify(confirm.text.indexOf("Gone can't play here any more. Continue the game against FakeUci") === 0, confirm.text)
        TestRun.setEngine(line, 0)
        app.clickIn("continueWithoutEngineConfirm", "acceptButton")
        app.waitForPage("game", 10000)
        app.waitClosed(confirm)
        app.waitBoardIdle()
        compare(ChessConnector.OpponentName, "Robot")
        compare(ChessConnector.LastLevel, 3)
        verify(app.item("opponentCard").avatarUrl.endsWith("/robot.png"))
        app.dragPiece("g1", "f3")
        tryCompare(ChessConnector, "MoveCount", 4, 10000, "Nf3 and the robot's answer")
        app.waitBoardIdle()
        ChessConnector.resignGame()
        tryVerify(() => ChessConnector.GameResult !== "", 3000, "resigned")
        const kept = GameLibrary.game(id)
        compare(kept.characterName, "Gone")
        compare(kept.characterPlays, false)
        compare(kept.level, 3)
        compare(kept.rated, false, "begun against a character: never rated")
        app.leaveToHome()
    }
}
