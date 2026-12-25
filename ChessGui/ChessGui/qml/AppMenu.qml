import QtQuick
import QtQuick.Controls

// The app's menus: a Menu whose surface follows the look (PopupTint).
Menu {
    id: menu

    // In the style's background, without its shadow: the insets are the shadow's room. A property, as a child of
    // the Menu would be an item of it.
    readonly property Item _tint: PopupTint {
        parent: menu.background
        x: -menu.leftInset
        y: -menu.topInset
        width:  (parent?.width ?? 0) + menu.leftInset + menu.rightInset
        height: (parent?.height ?? 0) + menu.topInset + menu.bottomInset
    }
}
