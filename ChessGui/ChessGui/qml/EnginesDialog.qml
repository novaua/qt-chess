import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtCore
import ChessPlusPlus

// Settings → Computer → Change… (BL-06): the chess engines, `Engines` (EngineList). The bundled Stockfish
// first, then the engines added by their path; choose the default (only one whose check passed), Add
// engine… (a file dialog; the full check runs before it is added), Check again, Remove (from the list only:
// no file is deleted). Find engines (step 4): known engines' names in the engines folders and on PATH, or in a
// folder picked (Look in a folder…); those that answered `uci` are listed under "Found", each with Add; a find
// that found any scrolls the list to them.
// An engine that plays with network files (Lc0; BL-54) has its Networks under it: Add network… (a file dialog; it
// is added once the engine played a move with it), Check again, Remove.
// SettingsPage owns it.
AppDialog {
    id: dialog
    objectName: "enginesDialog"

    property string _message       // what the last Add came to
    property bool   _messageFailed: false

    title: "Chess engines"
    width: Math.min(600, parent ? parent.width - 2 * Theme.s5 : 600)

    onAboutToShow: _message = ""   // at open(), so an Add right after it keeps its message

    Connections {
        target: Engines
        function onAddFinished(ok, message) {
            dialog._message = message
            dialog._messageFailed = !ok
        }
        function onFindFinished(found, message) {
            if (found > 0) {
                dialog._showingFound = true
                foundSettle.restart()
            }
        }
    }

    // The Found rows come after the engines and may lie below the list's view (BL-56): a find that found any
    // scrolls to their title, or as far as the list goes. A binding for a moment, not one assignment: the rows
    // just made are placed over the next polishes, and the target follows them; the player's own scroll ends it.
    property bool _showingFound: false
    Timer { id: foundSettle; interval: 1000; onTriggered: dialog._showingFound = false }
    Binding {
        target: scroll.contentItem
        property: "contentY"
        when: dialog._showingFound
        value: Math.max(0, Math.min(foundTitle.y - Theme.s2, scroll.contentItem.contentHeight - scroll.contentItem.height))
        restoreMode: Binding.RestoreNone
    }
    Connections {
        target: scroll.contentItem
        function onMovementStarted() { dialog._showingFound = false }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.s2

        Label {
            text: "The robot and the analysis use the default engine once its check passed, from the next game "
                  + "or analysis on. An engine stays where it is: nothing is copied. Only games against the "
                  + "bundled Stockfish are rated."
            color: Theme.textSecondary
            font: Theme.caption
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        ScrollView {
            id: scroll
            objectName: "enginesScroll"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(list.implicitHeight, 420)
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                id: list
                width: scroll.availableWidth
                spacing: Theme.s2

                Repeater {
                    model: Engines

                    Rectangle {
                        id: row
                        required property string engineId
                        required property string name
                        required property string author
                        required property string path
                        required property bool bundled
                        required property string state
                        required property string error
                        required property string abilities
                        required property bool isDefault
                        required property bool inUse
                        required property bool takesNetworks
                        required property var networks

                        objectName: "engine_" + engineId
                        Layout.fillWidth: true
                        implicitHeight: rowContent.implicitHeight + 2 * Theme.s2
                        radius: Theme.radiusCard
                        color: isDefault ? Theme.selectedBg : Theme.cardBg
                        border.color: isDefault ? Theme.accent : Theme.cardStroke
                        border.width: 1

                        RowLayout {
                            id: rowContent
                            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
                                      leftMargin: Theme.s2; rightMargin: Theme.s2 }
                            spacing: Theme.s2

                            RadioButton {
                                objectName: "engineChoose_" + row.engineId
                                checked: row.isDefault
                                enabled: row.state === "ok" || row.bundled
                                onClicked: {
                                    if (!Engines.choose(row.engineId))
                                        checked = Qt.binding(() => row.isDefault)
                                }
                                Accessible.name: "Use " + row.name
                                Layout.alignment: Qt.AlignTop
                            }

                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1   // what the buttons leave: never squeezes them

                                RowLayout {
                                    spacing: Theme.s2
                                    Layout.fillWidth: true
                                    Label {
                                        text: row.name + (row.bundled ? " (bundled)" : "")
                                        font: Theme.bodyStrong
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    BusyRing {
                                        visible: row.state === "checking"
                                        Layout.preferredWidth: Theme.iconSizeDense
                                        Layout.preferredHeight: Theme.iconSizeDense
                                    }
                                    Label {
                                        objectName: "engineState_" + row.engineId
                                        text: row.state === "ok" ? (row.inUse ? "In use" : "Checked")
                                            : row.state === "checking" ? "Checking…"
                                            : row.state === "missing" ? "Missing" : "Failed"
                                        color: row.state === "ok" ? (row.inUse ? Theme.success : Theme.textSecondary)
                                             : row.state === "checking" ? Theme.textSecondary : Theme.critical
                                        font: Theme.caption
                                    }
                                }
                                Label {
                                    text: row.path
                                    font: Theme.caption
                                    color: Theme.textSecondary
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                Label {
                                    visible: text !== ""
                                    text: row.state === "failed" || row.state === "missing" ? row.error
                                        : row.abilities + (row.author !== "" ? " · by " + row.author : "")
                                    font: Theme.caption
                                    color: row.state === "failed" || row.state === "missing" ? Theme.critical : Theme.textSecondary
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                RowLayout {
                                    objectName: "networks_" + row.engineId
                                    visible: row.takesNetworks || row.networks.length > 0
                                    Layout.fillWidth: true
                                    Layout.topMargin: Theme.s1
                                    Label {
                                        text: "Networks"
                                        font: Theme.bodyStrong
                                        Layout.fillWidth: true
                                    }
                                    Button {
                                        objectName: "addNetwork_" + row.engineId
                                        flat: true
                                        text: "Add network…"
                                        font: Theme.caption
                                        enabled: row.takesNetworks && row.state === "ok" && !Engines.adding
                                        onClicked: {
                                            networkDialog.engineId = row.engineId
                                            networkDialog.open()
                                        }
                                    }
                                }
                                Label {
                                    visible: row.takesNetworks && row.networks.length === 0
                                    text: "maia-1100.pb.gz, maia-1500.pb.gz and maia-1900.pb.gz (github.com/CSSLab/maia-chess) "
                                          + "each bring a character that plays like a human."
                                    font: Theme.caption
                                    color: Theme.textSecondary
                                    wrapMode: Text.Wrap
                                    Layout.fillWidth: true
                                }
                                Repeater {
                                    model: row.networks

                                    ColumnLayout {
                                        id: network
                                        required property var modelData
                                        readonly property bool bad: modelData.state === "failed" || modelData.state === "missing"
                                        objectName: "network_" + modelData.name
                                        spacing: 0
                                        Layout.fillWidth: true

                                        RowLayout {
                                            spacing: 0
                                            Layout.fillWidth: true
                                            Label {
                                                text: network.modelData.name
                                                font: Theme.caption
                                                elide: Text.ElideMiddle
                                                Layout.fillWidth: true
                                                HoverHandler { id: nameHover }
                                                ToolTip.visible: nameHover.hovered
                                                ToolTip.text: network.modelData.path
                                                ToolTip.delay: 400
                                            }
                                            Label {
                                                objectName: "networkState_" + network.modelData.name
                                                text: network.modelData.state === "ok" ? "Checked"
                                                    : network.modelData.state === "checking" ? "Checking…"
                                                    : network.modelData.state === "missing" ? "Missing" : "Failed"
                                                font: Theme.caption
                                                color: network.bad ? Theme.critical : Theme.textSecondary
                                            }
                                            Button {
                                                objectName: "networkCheck_" + network.modelData.name
                                                visible: network.bad   // one that is fine needs none
                                                flat: true
                                                text: "Check again"
                                                font: Theme.caption
                                                enabled: row.state === "ok"
                                                onClicked: Engines.checkNetwork(row.engineId, network.modelData.name)
                                            }
                                            Button {
                                                objectName: "networkRemove_" + network.modelData.name
                                                flat: true
                                                text: "Remove"
                                                font: Theme.caption
                                                onClicked: Engines.removeNetwork(row.engineId, network.modelData.name)
                                                ToolTip.visible: hovered
                                                ToolTip.text: "From the list only: the file stays where it is"
                                                ToolTip.delay: 400
                                            }
                                        }
                                        Label {
                                            visible: network.bad
                                            text: network.modelData.error
                                            font: Theme.caption
                                            color: Theme.critical
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }

                            ColumnLayout {
                                spacing: 0
                                Layout.alignment: Qt.AlignTop
                                Layout.fillWidth: false   // its buttons fill it, not the row
                                Layout.minimumWidth: implicitWidth
                                Button {
                                    objectName: "engineCheck_" + row.engineId
                                    flat: true
                                    text: "Check again"
                                    font: Theme.caption
                                    enabled: row.state !== "checking"
                                    onClicked: Engines.check(row.engineId)
                                    Layout.fillWidth: true
                                }
                                Button {
                                    objectName: "engineRemove_" + row.engineId
                                    visible: !row.bundled
                                    flat: true
                                    text: "Remove"
                                    font: Theme.caption
                                    onClicked: Engines.remove(row.engineId)
                                    ToolTip.visible: hovered
                                    ToolTip.text: "From the list only: the file stays where it is"
                                    ToolTip.delay: 400
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }

                Label {
                    id: foundTitle
                    objectName: "foundTitle"
                    visible: Engines.foundEngines.length > 0
                    text: "Found"
                    font: Theme.bodyStrong
                    Layout.topMargin: Theme.s2
                }
                Repeater {
                    model: Engines.foundEngines

                    Rectangle {
                        id: foundRow
                        required property var modelData
                        required property int index

                        objectName: "found_" + index
                        Layout.fillWidth: true
                        implicitHeight: foundContent.implicitHeight + 2 * Theme.s2
                        radius: Theme.radiusCard
                        color: Theme.cardBg
                        border.color: Theme.cardStroke
                        border.width: 1

                        RowLayout {
                            id: foundContent
                            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
                                      leftMargin: Theme.s2; rightMargin: Theme.s2 }
                            spacing: Theme.s2

                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Label {
                                    text: foundRow.modelData.name
                                    font: Theme.bodyStrong
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: foundRow.modelData.path
                                    font: Theme.caption
                                    color: Theme.textSecondary
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                Label {
                                    visible: text !== ""
                                    text: foundRow.modelData.abilities
                                          + (foundRow.modelData.author !== "" ? " · by " + foundRow.modelData.author : "")
                                    font: Theme.caption
                                    color: Theme.textSecondary
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                            Button {
                                objectName: "foundAdd_" + foundRow.index
                                text: "Add"
                                enabled: !Engines.adding
                                onClicked: Engines.add(foundRow.modelData.path)
                                ToolTip.visible: hovered
                                ToolTip.text: "Checks it first: a few moves against itself"
                                ToolTip.delay: 400
                                Layout.alignment: Qt.AlignVCenter
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            spacing: Theme.s2
            Layout.fillWidth: true
            Button {
                objectName: "findEnginesButton"
                text: "Find engines"
                enabled: !Engines.finding
                onClicked: Engines.find("")
                ToolTip.visible: hovered
                ToolTip.text: "Known engines in the engines folders and on PATH"
                ToolTip.delay: 400
            }
            Button {
                objectName: "lookInFolderButton"
                text: "Look in a folder…"
                enabled: !Engines.finding
                onClicked: folderDialog.open()
            }
            BusyRing {
                visible: Engines.finding
                Layout.preferredWidth: Theme.iconSizeDense
                Layout.preferredHeight: Theme.iconSizeDense
            }
            Label {
                objectName: "findStatus"
                visible: text !== ""
                text: Engines.findStatus
                font: Theme.caption
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }

        RowLayout {
            visible: Engines.adding
            spacing: Theme.s2
            Layout.fillWidth: true
            BusyRing {
                Layout.preferredWidth: Theme.iconSizeDense
                Layout.preferredHeight: Theme.iconSizeDense
            }
            Label {
                objectName: "enginesAdding"
                text: "Checking " + Engines.addingPath + "…"
                font: Theme.caption
                color: Theme.textSecondary
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }
        }
        Label {
            objectName: "enginesMessage"
            visible: !Engines.adding && dialog._message !== ""
            text: dialog._message
            font: Theme.caption
            color: dialog._messageFailed ? Theme.critical : Theme.success
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }

    footer: DialogButtonBox {
        defaultButton: doneButton // highlighted (the box sets it, Qt 6.11+)
        Button {
            objectName: "addEngineButton"
            text: "Add engine…"
            enabled: !Engines.adding
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: fileDialog.open()
        }
        Button {
            id: doneButton
            objectName: "enginesDoneButton"
            text: "Done"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }

    FileDialog {
        id: fileDialog
        title: "Add a UCI chess engine"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Programs (*.exe)", "All files (*)"]
        currentFolder: StandardPaths.writableLocation(StandardPaths.DownloadLocation)
        onAccepted: Engines.add(selectedFile.toString())
    }

    FileDialog {
        id: networkDialog
        property string engineId
        title: "Add a network"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Networks (*.pb.gz *.pb)", "All files (*)"]
        currentFolder: StandardPaths.writableLocation(StandardPaths.DownloadLocation)
        onAccepted: Engines.addNetwork(engineId, selectedFile.toString())
    }

    FolderDialog {
        id: folderDialog
        title: "Look for chess engines in a folder"
        currentFolder: StandardPaths.writableLocation(StandardPaths.DownloadLocation)
        onAccepted: Engines.find(selectedFolder.toString())
    }
}
