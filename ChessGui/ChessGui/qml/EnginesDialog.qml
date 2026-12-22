import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtCore
import ChessPlusPlus

// Settings → Computer → Change… (BL-06): the chess engines, `Engines` (EngineList). The bundled Stockfish
// first, then the engines added by their path; choose the default (only one whose check passed), Add
// engine… (a file dialog; the full check runs before it is added), Check again, Remove (from the list only:
// no file is deleted). SettingsPage owns it.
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
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(list.implicitHeight, 360)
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
}
