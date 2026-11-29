import QtQuick
import QtTest
import ChessPlusPlus
import "qrc:/qml"   // AppSettings, Theme

// BL-43: Settings → Appearance → Pieces. Classic (the PNGs) by default; a tile picks a set at once, and the
// board and the promotion choices draw it; every tile's 12 pieces load (each set's files are in the build).
TestCase {
    id: test
    name: "PieceSets"
    when: windowShown

    AppDriver { id: app; test: test }

    function initTestCase() {
        app.start()
        app.createFirstProfile("Tester")
    }
    function cleanup() { app.afterTest() }
    function cleanupTestCase() {
        AppSettings.pieceSet = "classic"   // the setting is kept: leave it as it was
        app.stop()
    }

    // The Images under `item`, at any depth.
    function images(item) {
        let found = []
        for (const child of item.children) {
            if (child instanceof Image)
                found.push(child)
            found = found.concat(images(child))
        }
        return found
    }
    // The board's image of a piece of this key ("P" a white pawn).
    function boardImage(key) {
        const pieces = app.item("chessPiecesRptr")
        for (let i = 0; i < pieces.count; ++i) {
            const p = pieces.itemAt(i)
            if (p && p.visible && !p.taken && p.piece === key)
                return findChild(p, "pieceImage")
        }
        return null
    }
    function openSettings() {
        app.click("settingsButton")
        app.waitForPage("settings", 5000)
        app.scrollIntoView("pieceSetPicker")
    }
    function backHome() {
        app.clickIn("settings", "backButton")
        app.waitForPage("home", 5000)
    }

    function test_1_classicByDefault() {
        compare(AppSettings.pieceSet, "classic")
        openSettings()
        for (const set of Theme.pieceSets) {
            const tile = app.item("pieceSet_" + set.id)
            compare(tile.isSelected, set.id === "classic", set.id + " chosen")
            const shown = images(tile)
            compare(shown.length, 12, set.id + ": twelve pieces")
            for (const image of shown)
                tryCompare(image, "status", Image.Ready, 3000, String(image.source))
        }
        backHome()
    }

    function test_2_obsidianOnTheBoard() {
        openSettings()
        app.click("pieceSet_obsidian")
        compare(AppSettings.pieceSet, "obsidian")
        verify(app.item("pieceSet_obsidian").isSelected)
        verify(!app.item("pieceSet_classic").isSelected)
        backHome()

        app.startTwoPlayerGame()
        const pawn = boardImage("P"), knight = boardImage("n")
        verify(pawn !== null && knight !== null, "the pieces' images")
        verify(String(pawn.source).endsWith("pics/pieces/obsidian/wP.svg"), String(pawn.source))
        verify(String(knight.source).endsWith("pics/pieces/obsidian/bN.svg"), String(knight.source))
        tryCompare(pawn, "status", Image.Ready, 3000)
        tryCompare(knight, "status", Image.Ready, 3000)
    }

    // 1. a4 b5 2. axb5 a6 3. bxa6 Bb7 4. axb7 Nc6 5. bxa8: the choices are the set's too.
    function test_3_promotionInTheSet() {
        ChessConnector.applyMoves("a2a4 b7b5 a4b5 a7a6 b5a6 c8b7 a6b7 b8c6")
        tryCompare(ChessConnector, "MoveCount", 8, 3000)
        app.waitBoardIdle()
        app.dragPiece("b7", "a8")
        tryVerify(() => app.find("promoteN") !== null && app.find("promoteN").visible, 3000, "the promotion choices")
        for (const piece of ["Q", "R", "B", "N"]) {
            const choice = app.item("promote" + piece)
            verify(String(choice.source).endsWith("pics/pieces/obsidian/w" + piece + ".svg"), String(choice.source))
            tryCompare(choice, "status", Image.Ready, 3000)
        }
        mouseClick(app.item("promoteN"))
        tryVerify(() => app.find("promotionOptions") === null, 3000, "the promotion choices gone")
        app.waitBoardIdle()
        compare(app.pieceAt("a8"), "N")
    }

    // Back to Classic from the game: the board follows at once.
    function test_4_backToClassic() {
        app.leaveToHome()
        openSettings()
        app.click("pieceSet_classic")
        compare(AppSettings.pieceSet, "classic")
        backHome()
        app.startTwoPlayerGame()
        const pawn = boardImage("P")
        verify(String(pawn.source).endsWith("pics/white/p.png"), String(pawn.source))
    }
}
