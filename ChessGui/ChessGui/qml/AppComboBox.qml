import QtQuick
import QtQuick.Controls

// The app's drop-down lists: a ComboBox whose open list follows the look (PopupTint).
ComboBox {
    id: box

    // Only while the list is open (`down`): asking for `popup` makes it, and a page has many lists nobody opens.
    readonly property Item _tint: PopupTint {
        parent: box.down ? box.popup.background : null
        width:  parent?.width ?? 0
        height: parent?.height ?? 0
    }
}
