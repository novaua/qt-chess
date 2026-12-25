import QtQuick

// The ribbon along the window's top edge in the Christmas look (BL-69), as on the website: red, gold, the accent, gold,
// again every 77 px. It lies over the pages, takes no room and, without a handler of its own, no clicks.
Rectangle {
    id: ribbon

    readonly property int _repeat: 77

    height: 3
    visible: Theme.look === "christmas"   // never in high contrast: the look is Classic then
    color: Theme.ribbonGold
    clip: true

    Repeater {
        model: ribbon.visible ? Math.ceil(ribbon.width / ribbon._repeat) : 0
        Item {
            required property int index
            x: index * ribbon._repeat
            height: ribbon.height
            Rectangle { width: 32; height: parent.height; color: Theme.ribbonRed }
            Rectangle { x: 38; width: 32; height: parent.height; color: Theme.accent }
        }
    }
}
