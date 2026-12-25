import QtQuick
import QtQuick.Controls

// Base for every modal dialog: centred over the window with a scrim behind it, Enter runs
// accept() and Esc runs reject(). Give it a `footer: DialogButtonBox { … }`; the box's
// Accept/Reject role buttons are wired to accept()/reject() by Dialog itself. The box's
// `defaultButton` is the highlighted one: since Qt 6.11 the box sets `highlighted` on its buttons.
//
// Opened with open(). The app's dialogs live in ChessGame.qml and its parts (ProfileFiles, …); pages ask
// for them through signals. A page's own confirm stays in the page, which then has
// `readonly property bool dialogOpen` for it: the window's shortcuts wait while it is open.
Dialog {
    id: dialog

    property bool acceptEnabled: true   // false: Enter does nothing (e.g. a required field is empty)
    property bool rejectEnabled: true   // false: Esc does nothing (a dialog that can't be cancelled)

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose      // Esc goes through the shortcut below, so it emits rejected()

    // BL-70: the Fluent style paints the button row from this colour, and in dark the body too, so they follow the
    // look. In light it paints the body white: every look's cards are (nearly) white there.
    palette.window: Theme.windowBg

    Overlay.modal: Rectangle { color: Theme.scrim }

    // BL-16: closed by a game that starts (behind "Starting the game…"): at once, without its fade,
    // which would wait for the GUI thread building the game page and leave the dialog on the screen
    // meanwhile. No rejected(): nothing is cancelled. A dialog that is closing already goes on fading.
    function closeAtOnce() {
        if (!opened)
            return
        const fade = exit
        exit = null
        close()
        exit = fade
    }

    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: dialog.opened && dialog.acceptEnabled
        onActivated: dialog.accept()
    }
    Shortcut {
        sequence: "Escape"
        enabled: dialog.opened && dialog.rejectEnabled
        onActivated: dialog.reject()
    }
}
