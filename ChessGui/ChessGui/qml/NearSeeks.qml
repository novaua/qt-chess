import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus
import "lichess.js" as Lichess
import "timecontrols.js" as TimeControls

// LI-40: who else is waiting, under Quick pairing's "Looking for an opponent…": up to three searches that nearly fit
// (Online.current.seekNearby), each with "Play 5+0", which joins it, and "Any blitz", which widens the player's own
// search to every clock of its speed. Nothing while the server tells neither.
ColumnLayout {
    id: near
    objectName: "nearSeeks"

    readonly property var rows: Online.current.seekNearby
    readonly property string action: Online.current.seekNearAction   // the id being joined, "widen", or ""
    readonly property string anyLabel: TimeControls.anyClocks.find(a => a.any === Online.current.seek.speed)?.label ?? ""
    readonly property bool canWiden: Online.current.seekCanWiden && anyLabel !== ""

    visible: Online.current.seeking && (rows.length > 0 || canWiden)
    spacing: Theme.s2

    function details(row) {
        return [row.botLevel > 0 ? "Bot, level " + row.botLevel : "", row.clock + " " + Lichess.speedName(row.speed),
                row.rated ? "Rated" : "Casual"].filter(t => t !== "").join(" · ")
    }

    Label {
        visible: near.rows.length > 0
        text: "Also waiting"
        font: Theme.caption
        color: Theme.textSecondary
    }
    Repeater {
        model: near.rows
        delegate: RowLayout {
            id: row
            required property var modelData
            objectName: "nearSeek_" + modelData.id
            spacing: Theme.s2
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Label {
                    text: row.modelData.name + (row.modelData.rating > 0 ? " (" + row.modelData.rating + (row.modelData.provisional ? "?" : "") + ")" : "")
                    textFormat: Text.PlainText   // the server's
                    font: Theme.bodyStrong
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    objectName: "nearSeekDetails"
                    text: near.details(row.modelData)
                    textFormat: Text.PlainText
                    font: Theme.caption
                    color: Theme.textSecondary
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
            Button {
                objectName: "nearSeekPlay_" + row.modelData.id
                text: near.action === row.modelData.id ? "Joining…" : "Play " + row.modelData.clock
                enabled: near.action === ""
                Accessible.name: "Play " + row.modelData.clock + " with " + row.modelData.name
                onClicked: Online.current.joinNearSeek(row.modelData.id)
            }
        }
    }
    RowLayout {
        visible: near.canWiden
        spacing: Theme.s2
        Layout.fillWidth: true
        Label {
            text: "Take any clock of this speed instead:"
            font: Theme.caption
            color: Theme.textSecondary
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Button {
            objectName: "widenSeekButton"
            text: near.action === "widen" ? "Widening…" : near.anyLabel
            enabled: near.action === ""
            onClicked: Online.current.widenSeek()
        }
    }
}
