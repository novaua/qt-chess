import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtCore
import ChessPlusPlus

// Settings → Computer → Manage… (BL-06): the chess engines, `Engines` (EngineList). The bundled Stockfish
// first, then the engines added by their path; choose the default (only one whose check passed), Add
// engine… (a file dialog; the full check runs before it is added), Check again, Remove (from the list only,
// but what the app downloaded is deleted: its tooltip says so). Find engines (step 4): known engines' names in the engines folders and on PATH, or in a
// folder picked (Look in a folder…); those that answered `uci` are listed under "Found", each with Add; a find
// that found any scrolls the list to them.
// An engine that plays with network files (Lc0; BL-54) has its Networks under it: Add network… (a file dialog; it
// is added once the engine played a move with it), Check again, Remove; Get the Maia networks (BL-53) while it lacks any.
// An engine's path and author are its name's tooltip (EngineName); its path shows under it too when another
// has the same name, or its check failed. SettingsPage owns it.
// Under the list the engines to download (BL-53, `EngineDownloads`): a row while there is something to offer or it
// runs; its button asks first (downloadConfirm: what, from where, how big, the licence). GitHub is asked for the newest version when
// the dialog opens; a download goes on when it is closed.
AppDialog {
    id: dialog
    objectName: "enginesDialog"

    property string _message       // what the last Add came to
    property bool   _messageFailed: false

    title: "Chess engines"
    width: Math.min(600, parent ? parent.width - 2 * Theme.s5 : 600)
    height: Math.min(implicitHeight, (parent?.height ?? 0) - 2 * Theme.s3)

    // Another usable or found engine has this name too: only the path tells them apart.
    function sharesName(name) {
        return [...Engines.gameEngines, ...Engines.foundEngines].filter(e => e.name === name).length > 1
    }

    function removeHint(download) {
        return download !== "" ? "Deletes the download (" + download + ")" : "From the list only: the file stays where it is"
    }

    // An engine's name; where it is and who made it on hover.
    component EngineName: Label {
        property string path
        property string author
        font: Theme.bodyStrong
        elide: Text.ElideRight
        Layout.fillWidth: true
        HoverHandler { id: nameHover }
        ToolTip.visible: nameHover.hovered && ToolTip.text !== ""
        ToolTip.text: path + (author !== "" ? (path !== "" ? "\n" : "") + "by " + author : "")
        ToolTip.delay: 400
    }

    onAboutToShow: {   // at open(), so an Add right after it keeps its message
        _message = ""
        _wanted = ""
        EngineDownloads.refresh()
    }

    // Enter and Esc are the question's while it is open.
    acceptEnabled: !downloadConfirm.visible
    rejectEnabled: !downloadConfirm.visible

    // Settings' Download Stockfish: the question as soon as the file is known.
    property string _wanted
    function openForDownload(id) {
        open()
        _wanted = id
    }
    function _askDownload(row) {
        _wanted = ""
        downloadConfirm.downloadId = row.downloadId
        downloadConfirm.networksEngine = ""
        downloadConfirm.title = (row.update ? "Update to " : "Download ") + row.name + " " + row.version + "?"
        downloadConfirm.text = row.size + " from <a href=\"https://" + row.source + "\">" + row.source + "</a>.<br><br>"
            + "Free software under the <a href=\"" + row.licenceUrl + "\">" + row.licence + "</a>; its source code is there too."
        downloadConfirm.acceptText = row.update ? "Update" : "Download"
        downloadConfirm.open()
    }
    function _askNetworks(engineId) {
        _wanted = ""   // a late answer from GitHub doesn't change the question
        const maia = EngineDownloads.missingNetworks(engineId)
        downloadConfirm.downloadId = ""
        downloadConfirm.networksEngine = engineId
        downloadConfirm.title = "Download the Maia networks?"
        downloadConfirm.text = (maia.count === 1 ? "One network, " : maia.count + " networks, ") + maia.size
            + " from <a href=\"https://" + maia.source + "\">" + maia.source + "</a>. "
            + "Each brings a character that plays like a human of its strength.<br><br>"
            + "Free software under the <a href=\"" + maia.licenceUrl + "\">" + maia.licence + "</a>; its source code is there too."
        downloadConfirm.acceptText = "Download"
        downloadConfirm.open()
    }

    Connections {
        target: EngineDownloads
        function onFinished(ok, message) {   // a failure is said in its row
            dialog._message = ok ? message : ""
            dialog._messageFailed = false
        }
    }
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
            text: "The robot and the analysis use the chosen engine from the next game on; only games against "
                  + "the bundled Stockfish are rated."
            color: Theme.textSecondary
            font: Theme.caption
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        ScrollView {
            id: scroll
            objectName: "enginesScroll"
            Layout.fillWidth: true
            Layout.fillHeight: true   // less in a low window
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
                        required property string download   // "41 MB": the app's own download, deleted by Remove

                        readonly property bool lacksMaia: (networks, takesNetworks) && EngineDownloads.missingNetworks(engineId).count > 0
                        readonly property bool gettingMaia: EngineDownloads.networksRunning && EngineDownloads.networksEngine === engineId
                        readonly property string maiaError: lacksMaia && !gettingMaia && EngineDownloads.networksEngine === engineId
                                                            ? EngineDownloads.networksError : ""
                        readonly property bool bad: state === "failed" || state === "missing"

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
                                Accessible.description: row.path
                                Layout.preferredWidth: 32   // no text: only its circle
                                Layout.alignment: Qt.AlignTop
                            }

                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1   // what the buttons leave: never squeezes them

                                RowLayout {
                                    spacing: Theme.s2
                                    Layout.fillWidth: true
                                    EngineName {
                                        text: row.name + (row.bundled ? " (bundled)" : "")
                                        path: row.path
                                        author: row.author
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
                                Label {   // two of one name: which is which
                                    objectName: "enginePath_" + row.engineId
                                    visible: dialog.sharesName(row.name)
                                             || (row.bad && row.error.indexOf(row.path) < 0)
                                    text: row.path
                                    font: Theme.caption
                                    color: Theme.textSecondary
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                Label {
                                    visible: text !== ""
                                    text: row.bad ? row.error : row.abilities
                                    font: Theme.caption
                                    color: row.bad ? Theme.critical : Theme.textSecondary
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
                                        objectName: "getMaia_" + row.engineId
                                        visible: row.lacksMaia && !row.gettingMaia
                                        text: row.maiaError !== "" ? "Try again" : "Get the Maia networks"
                                        Accessible.name: row.maiaError !== "" ? "Try again: the Maia networks" : text
                                        font: Theme.caption
                                        enabled: row.state === "ok" && !EngineDownloads.running
                                        onClicked: {
                                            if (row.maiaError !== "")   // asked before
                                                EngineDownloads.downloadNetworks(row.engineId)
                                            else
                                                dialog._askNetworks(row.engineId)
                                        }
                                    }
                                    Button {
                                        objectName: "cancelMaia_" + row.engineId
                                        visible: row.gettingMaia
                                        text: "Cancel"
                                        Accessible.name: "Cancel the download of the Maia networks"
                                        font: Theme.caption
                                        onClicked: EngineDownloads.cancel()
                                    }
                                    Button {
                                        objectName: "addNetwork_" + row.engineId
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
                                    objectName: "maiaText_" + row.engineId
                                    visible: row.gettingMaia || row.maiaError !== "" || (row.takesNetworks && row.networks.length === 0)
                                    text: row.gettingMaia ? EngineDownloads.progressText
                                        : row.maiaError !== "" ? row.maiaError
                                        : "The Maia networks each bring a character that plays like a human."
                                    font: Theme.caption
                                    color: row.maiaError !== "" ? Theme.critical : Theme.textSecondary
                                    wrapMode: Text.Wrap
                                    Layout.fillWidth: true
                                }
                                ProgressBar {
                                    visible: row.gettingMaia
                                    value: EngineDownloads.progress
                                    Accessible.name: "Download of the Maia networks"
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
                                            spacing: Theme.s2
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
                                                text: "Check again"
                                                font: Theme.caption
                                                enabled: row.state === "ok"
                                                onClicked: Engines.checkNetwork(row.engineId, network.modelData.name)
                                            }
                                            Button {
                                                objectName: "networkRemove_" + network.modelData.name
                                                text: "Remove"
                                                font: Theme.caption
                                                onClicked: Engines.removeNetwork(row.engineId, network.modelData.name)
                                                ToolTip.visible: hovered
                                                ToolTip.text: dialog.removeHint(network.modelData.download)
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
                                spacing: Theme.s1
                                Layout.alignment: Qt.AlignTop
                                Layout.fillWidth: false   // its buttons fill it, not the row
                                Layout.minimumWidth: implicitWidth
                                Button {
                                    objectName: "engineCheck_" + row.engineId
                                    text: "Check again"
                                    font: Theme.caption
                                    enabled: row.state !== "checking"
                                    onClicked: Engines.check(row.engineId)
                                    Layout.fillWidth: true
                                }
                                Button {
                                    objectName: "engineRemove_" + row.engineId
                                    visible: !row.bundled
                                    text: "Remove"
                                    font: Theme.caption
                                    onClicked: Engines.remove(row.engineId)
                                    ToolTip.visible: hovered
                                    ToolTip.text: row.download === "" && row.networks.some(n => n.download !== "")
                                                  ? "Its file stays where it is; the networks downloaded for it are deleted"
                                                  : dialog.removeHint(row.download)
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
                                EngineName {
                                    text: foundRow.modelData.name
                                    path: foundRow.modelData.path
                                    author: foundRow.modelData.author
                                }
                                Label {   // two of one name: which is which
                                    objectName: "foundPath_" + foundRow.index
                                    visible: dialog.sharesName(foundRow.modelData.name)
                                    text: foundRow.modelData.path
                                    font: Theme.caption
                                    color: Theme.textSecondary
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                Label {
                                    visible: text !== ""
                                    text: foundRow.modelData.abilities
                                    font: Theme.caption
                                    color: Theme.textSecondary
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                            Button {
                                objectName: "foundAdd_" + foundRow.index
                                text: "Add"
                                Accessible.name: "Add " + foundRow.modelData.name
                                Accessible.description: foundRow.modelData.path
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

        // The engines to download (BL-53).
        Repeater {
            model: EngineDownloads

            Rectangle {
                id: offer
                required property string downloadId
                required property string name
                required property string about
                required property string state
                required property string error
                required property bool update
                required property string version
                required property string size
                required property string source
                required property url page
                required property string licence
                required property url licenceUrl

                readonly property bool bad: state === "failed" || state === "unreachable"
                readonly property bool wanted: state === "offer" && dialog.opened && dialog._wanted === downloadId
                onWantedChanged: if (wanted) Qt.callLater(dialog._askDownload, offer)

                objectName: "download_" + downloadId
                visible: state !== ""
                Layout.fillWidth: true
                implicitHeight: offerContent.implicitHeight + 2 * Theme.s2
                radius: Theme.radiusCard
                color: Theme.cardBg
                border.color: Theme.cardStroke
                border.width: 1

                RowLayout {
                    id: offerContent
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
                              leftMargin: Theme.s2; rightMargin: Theme.s2 }
                    spacing: Theme.s2

                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Label {
                            text: offer.name + (offer.version !== "" ? " " + offer.version : "")
                            font: Theme.bodyStrong
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            objectName: "downloadText_" + offer.downloadId
                            text: offer.state === "running" ? EngineDownloads.progressText
                                : offer.state === "asking" ? "Asking GitHub for the newest version…"
                                : offer.state === "none" ? "No download that fits was found; look on <a href=\"" + offer.page + "\">its own page</a>."
                                : offer.bad ? offer.error
                                : (offer.update ? "Newer than the one here" : offer.about) + " · " + offer.size
                            font: Theme.caption
                            color: offer.bad ? Theme.critical : Theme.textSecondary
                            linkColor: Theme.accent
                            onLinkActivated: link => Qt.openUrlExternally(link)
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        ProgressBar {
                            objectName: "downloadBar_" + offer.downloadId
                            visible: offer.state === "running"
                            value: EngineDownloads.progress
                            Accessible.name: "Download of " + offer.name
                            Layout.fillWidth: true
                        }
                    }
                    BusyRing {   // GitHub's answer, or the steps after the file: nothing to measure there
                        visible: offer.state === "asking" || (offer.state === "running" && EngineDownloads.progress >= 1)
                        Layout.preferredWidth: Theme.iconSizeDense
                        Layout.preferredHeight: Theme.iconSizeDense
                    }
                    Button {
                        objectName: "downloadButton_" + offer.downloadId
                        visible: offer.state === "offer" || offer.bad
                        enabled: offer.state === "unreachable" || !EngineDownloads.running
                        text: offer.bad ? "Try again" : offer.update ? "Update" : "Download"
                        Accessible.name: text + ": " + offer.name
                        onClicked: {
                            if (offer.state === "unreachable")
                                EngineDownloads.refresh()
                            else if (offer.state === "failed")   // asked before
                                EngineDownloads.download(offer.downloadId)
                            else
                                dialog._askDownload(offer)
                        }
                    }
                    Button {
                        objectName: "downloadCancel_" + offer.downloadId
                        visible: offer.state === "running"
                        text: "Cancel"
                        Accessible.name: "Cancel the download of " + offer.name
                        onClicked: EngineDownloads.cancel()
                    }
                }
            }
        }

        // The three ways to add one.
        Flow {
            spacing: Theme.s2
            Layout.fillWidth: true
            Button {
                objectName: "addEngineButton"
                text: "Add engine…"
                enabled: !Engines.adding
                onClicked: fileDialog.open()
            }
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
        }
        RowLayout {
            visible: Engines.finding || Engines.findStatus !== ""
            spacing: Theme.s2
            Layout.fillWidth: true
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
            id: doneButton
            objectName: "enginesDoneButton"
            text: "Done"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }

    ConfirmDialog {
        id: downloadConfirm
        objectName: "downloadConfirm"
        property string downloadId
        property string networksEngine   // the Maia networks for this engine, not downloadId
        onAccepted: {
            dialog._message = ""
            if (networksEngine !== "")
                EngineDownloads.downloadNetworks(networksEngine)
            else
                EngineDownloads.download(downloadId)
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
