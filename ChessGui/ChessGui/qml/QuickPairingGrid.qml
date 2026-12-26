import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus
import "timecontrols.js" as TimeControls

// LI-09: lichess.org's quick pairing grid, on the Online page. Each tile is an action: a click seeks a
// random opponent with that clock (seekRequested; Online.current.startSeek). Lichess's Board API seeks only
// Rapid and Classical: without the server's fastSpeeds (its traits, LI-18 step 5) there are no Bullet and Blitz
// tiles (BL-64; the page has a link to the server's site for them). The last tile, Custom, asks for the Seek dialog (customRequested, D2): a clock of
// the player's own, or correspondence. While a seek waits (Online.current.seek), its tile shows a ring and
// the time it has waited (Custom: its clock too), and a click on it cancels the seek; the others wait. One Tab stop: the arrows move between
// the tiles, Enter or Space clicks one. A tile shows its clock and speed only, as lichess.org's: no rating (the
// owner's hand tests, 2026-11-22: "1500?" read as a setting; the ratings are on the Profile page).
// LI-40: a server that takes it (its traits' seekWishes) has lower tiles after Custom: any clock of a speed, or any
// at all ("Surprise me", two cells wide): speedSeekRequested.
GridLayout {
    id: grid

    property bool available: true    // a seek may start now (no game or challenge starting)
    property real customSince: 0     // the Seek dialog's last real-time seek (its `since`): Custom's

    signal seekRequested(int limitSec, int incSec)
    signal speedSeekRequested(string speed)
    signal customRequested()

    readonly property var server: Online.current.server
    readonly property var tiles: TimeControls.presets
        .filter(p => server.traits.fastSpeeds || (p.speed !== "Bullet" && p.speed !== "Blitz"))
        .map(p => Object.assign({ custom: false }, p))
        .concat([{ label: "Custom", limitSec: 0, incSec: 0, speed: "", custom: true }])
        .concat(!server.traits.seekWishes ? [] : TimeControls.anyClocks.map(a => Object.assign({ limitSec: 0, incSec: 0, speed: "", custom: false }, a)))
    readonly property int customIndex: tiles.findIndex(t => t.custom)
    readonly property var seek: Online.current.seek
    readonly property bool seeking: Online.current.seeking
    // The waiting seek's tile: Custom's for the dialog's (even with a tile's clock), else its clock's or speed's.
    readonly property int seekingIndex: {
        if (!seeking)
            return -1
        if (seek.anyClock)
            return tiles.findIndex(t => t.any === seek.speed)
        if (seek.since === customSince)
            return customIndex
        const i = tiles.findIndex(t => !t.custom && !t.any && t.limitSec === seek.limitSec && t.incSec === seek.incrementSec)
        return i >= 0 ? i : customIndex
    }
    readonly property int elapsedSec: Online.current.seekWaitedSec   // counted once, in C++, for every view
    property int current: 0   // the keyboard's tile: 10+0 to start with, on each server
    function _startTile() { current = Math.max(0, tiles.findIndex(t => t.label === "10+0")) }
    onTilesChanged: _startTile()
    Component.onCompleted: _startTile()

    function usable(index) { return index === seekingIndex || (available && !seeking) }
    function activate(index) {
        const tile = tiles[index]
        if (index === seekingIndex)
            Online.current.cancelSeek()
        else if (!usable(index))
            return
        else if (tile.custom)
            customRequested()
        else if (tile.any)
            speedSeekRequested(tile.any)
        else
            seekRequested(tile.limitSec, tile.incSec)
    }
    function move(delta) {
        const next = current + delta
        if (next >= 0 && next < tiles.length)
            current = next
    }

    columns: 3
    columnSpacing: Theme.s2
    rowSpacing: Theme.s2
    uniformCellWidths: true
    activeFocusOnTab: true
    Accessible.role: Accessible.List
    Accessible.name: "Quick pairing"
    Keys.onLeftPressed:  move(-1)
    Keys.onRightPressed: move(1)
    Keys.onUpPressed:    move(-columns)
    Keys.onDownPressed:  move(columns)
    Keys.onReturnPressed: activate(current)
    Keys.onEnterPressed:  activate(current)
    Keys.onSpacePressed:  activate(current)

    Repeater {
        model: grid.tiles
        delegate: Rectangle {
            id: tile
            required property var modelData
            required property int index
            readonly property bool isSeeking: grid.seekingIndex === index
            readonly property bool usable: grid.usable(index)
            readonly property string tip: isSeeking ? "Cancel seeking"
                : modelData.custom ? "Your own clock, or correspondence" : ""

            objectName: "quickTile_" + (modelData.custom ? "custom" : modelData.any ? "any_" + modelData.any : modelData.label)
            Layout.fillWidth: true
            Layout.columnSpan: modelData.any === "any" ? 2 : 1
            Layout.preferredHeight: modelData.any ? 48 : 76
            radius: Theme.radiusCard
            opacity: usable ? 1 : 0.6
            color: isSeeking ? Theme.selectedBg
                 : tileMouse.containsMouse && usable ? Theme.cardBgHover : Theme.layerBg
            border.color: isSeeking ? Theme.accent : Theme.cardStroke
            border.width: isSeeking ? 2 : 1

            Accessible.role: Accessible.Button
            Accessible.name: (modelData.custom ? "Custom" + (isSeeking ? " " + TimeControls.label(grid.seek.limitSec, grid.seek.incrementSec) : "")
                                               : (modelData.label + " " + modelData.speed).trim())
                             + (isSeeking ? ", looking for an opponent, " + TimeControls.elapsed(grid.elapsedSec) : "")
            Accessible.onPressAction: grid.activate(index)

            ToolTip.visible: tip !== "" && tileMouse.containsMouse
            ToolTip.delay: 500
            ToolTip.text: tip

            Column {
                anchors.centerIn: parent
                spacing: 2

                // Custom while its seek waits: that seek's clock ("20+10").
                Text {
                    objectName: "quickTileLabel"
                    text: tile.modelData.custom && tile.isSeeking
                          ? TimeControls.label(grid.seek.limitSec, grid.seek.incrementSec) : tile.modelData.label
                    color: Theme.textPrimary
                    font: tile.modelData.any || (tile.modelData.custom && !tile.isSeeking) ? Theme.bodyStrong : Theme.subtitle
                    anchors.horizontalCenter: parent.horizontalCenter
                }
                // The speed, or while it seeks: the ring and the time it has waited.
                Text {
                    visible: !tile.isSeeking && text !== ""
                    text: tile.modelData.speed
                    color: Theme.textSecondary
                    font: Theme.caption
                    anchors.horizontalCenter: parent.horizontalCenter
                }
                Row {
                    visible: tile.isSeeking
                    spacing: Theme.s1
                    anchors.horizontalCenter: parent.horizontalCenter
                    BusyRing {
                        width: 14
                        height: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        objectName: "quickElapsed"
                        text: TimeControls.elapsed(grid.elapsedSec)
                        color: Theme.textPrimary
                        font: Theme.caption
                    }
                }
            }

            FocusRing { visible: grid.activeFocus && grid.current === tile.index }

            MouseArea {
                id: tileMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: tile.usable ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    grid.current = tile.index
                    grid.activate(tile.index)
                }
            }
        }
    }
}
