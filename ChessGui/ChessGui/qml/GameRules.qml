import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import "timecontrols.js" as TimeControls

// The setup dialogs' variant and clock, chosen rarely and remembered: folded into one line that says them
// ("Standard · No clock", Change), a click opens the two pickers under it. fold() when the dialog opens anew.
// The last item in its dialog's scrolling view, `flick`, which scrolls to it when it opens.
ColumnLayout {
    id: rules

    property bool expanded: false
    property alias variant: variantPicker
    property alias clock: clockPicker
    property alias rateable: variantPicker.rateable
    property bool hasVariant: true   // false: no Variant row (Play from here, an engine or character without Chess960)
    property Flickable flick: null

    readonly property string summary: {
        const parts = []
        if (hasVariant)
            parts.push(variantPicker.chess960 ? "Chess960" : "Standard")
        parts.push(clock.limitSec === 0 && clock.incSec === 0 ? "No clock"
                   : TimeControls.label(clock.limitSec, clock.incSec) + (clock.speed !== "" ? " " + clock.speed : ""))
        if (hasVariant && variantPicker.chess960 && rateable)
            parts.push("Not rated")
        return parts.join(" · ")
    }

    function fold() { expanded = false }

    spacing: Theme.s2

    onExpandedChanged: if (expanded) revealTimer.restart()
    // The layouts settle in the next frames, the dialog growing with them.
    Timer { id: revealTimer; interval: 200 }
    function _reveal() {
        if (revealTimer.running && flick)
            flick.contentY = Math.max(0, flick.contentHeight - flick.height)
    }
    Connections {
        target: rules.flick
        function onContentHeightChanged() { rules._reveal() }
        function onHeightChanged()        { rules._reveal() }
    }

    AbstractButton {
        id: line
        objectName: "rulesLine"
        hoverEnabled: true
        padding: Theme.s2
        leftPadding: Theme.s3
        rightPadding: Theme.s3
        onClicked: rules.expanded = !rules.expanded
        Accessible.name: (rules.hasVariant ? "Variant and clock: " : "Clock: ") + rules.summary
        Accessible.description: rules.expanded ? "Hide the choices" : "Change"
        Layout.fillWidth: true

        background: Rectangle {
            radius: Theme.radiusCard
            color: line.hovered ? Theme.cardBgHover : Theme.cardBg
            border.color: Theme.cardStroke
            FocusRing { visible: line.visualFocus }
        }
        contentItem: RowLayout {
            spacing: Theme.s2
            Label {
                objectName: "rulesSummary"
                text: rules.summary
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Label {
                text: rules.expanded ? "Done" : "Change"
                color: Theme.accent
            }
            IconImage {
                source: Theme.icon("next")
                rotation: rules.expanded ? -90 : 90
                sourceSize.width: 16; sourceSize.height: 16
                color: Theme.textSecondary
            }
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    VariantPicker {
        id: variantPicker
        allowed: rules.hasVariant
        visible: rules.expanded && rules.hasVariant
        Layout.fillWidth: true
        Layout.topMargin: Theme.s1
    }
    Label {
        visible: rules.expanded
        text: "Clock"
        color: Theme.textSecondary; font: Theme.caption
        Layout.topMargin: Theme.s1
    }
    TimeControlPicker {
        id: clockPicker
        objectName: "rulesClock"
        visible: rules.expanded
        Layout.fillWidth: true
    }
}
