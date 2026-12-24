import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// First run (no profiles yet): sign in on an online server, which makes a profile named after the account
// ("Continue with Lichess": a button per server with a browser sign-in), or create a local profile. The servers
// that only take guests ("Play on rookrelay as a guest", its address; LI-18 step 5b) are behind "Other servers…"
// (BL-64). ChessGame.qml owns the dialogs and answers the signals.
Page {
    id: page
    objectName: "welcome"

    signal createProfileRequested()
    signal importRequested()

    readonly property bool _linking: UserManager.linkingServer !== ""
    readonly property var _linkingServer: _linking ? Online.client(UserManager.linkingServer)?.server ?? null : null
    property string _error
    property string _errorServer   // the name of the server that refused

    // The loaded servers a first run can sign in to: in the browser, or (the others) as a guest.
    readonly property var _servers: Online.providers.map(p => Online.client(p.id)?.server).filter(s => s && s.traits.browserSignIn)
    readonly property var _otherServers: Online.providers.map(p => Online.client(p.id)?.server)
        .filter(s => s && !s.traits.browserSignIn && s.traits.guestSignIn)
    property bool otherServersShown: false
    onOtherServersShownChanged: if (otherServersShown) _reveal(otherServers)
    on_LinkingChanged: if (_linking) _reveal(linkingRow)

    // In a small window the page scrolls: what a click has just shown comes into view, once it is laid out.
    function _reveal(item) { revealTimer.item = item; revealTimer.restart() }
    Timer {
        id: revealTimer
        property Item item: null
        interval: 50
        onTriggered: {
            const top = content.y + item.y - Theme.s3
            const bottom = content.y + item.y + item.height + Theme.s3
            flick.contentY = Math.max(0, Math.min(top, Math.max(flick.contentY, bottom - flick.height)))
        }
    }

    Connections {
        target: UserManager
        function onLinkFailed(serverId, error) {
            page._error = error
            page._errorServer = Online.client(serverId)?.server.name ?? ""
            page._reveal(errorLabel)
        }
    }

    // A server's sign-in button, and its address where that is the player's.
    component ServerSignIn: ColumnLayout {
        id: serverSignIn
        required property var modelData
        readonly property bool browser: modelData.traits.browserSignIn
        spacing: Theme.s1
        Layout.fillWidth: true

        Button {
            objectName: "continueWith_" + serverSignIn.modelData.id   // "continueWith_lichess": its id, as its name may have spaces
            text: page._linking && UserManager.linkingServer === serverSignIn.modelData.id
                  ? (serverSignIn.browser ? "Waiting for the browser…" : "Connecting…")
                  : serverSignIn.browser ? "Continue with " + serverSignIn.modelData.name
                                         : "Play on " + serverSignIn.modelData.name + " as a guest"
            icon.source: Theme.icon(serverSignIn.browser ? "globe" : "person")
            highlighted: serverSignIn.browser
            enabled: !page._linking
            Layout.fillWidth: true
            onClicked: {
                page._error = ""
                UserManager.createUserWithAccount(serverSignIn.modelData.id, serverSignIn.browser ? "browser" : "guest",
                                                  serverSignIn.modelData.traits.serverAddress ? addressField.text : "")
            }
        }
        // A server whose address is the player's (rookrelay): where.
        TextField {
            id: addressField
            objectName: "welcomeAddress_" + serverSignIn.modelData.id
            visible: !serverSignIn.browser && serverSignIn.modelData.traits.serverAddress
            enabled: !page._linking
            text: serverSignIn.modelData.apiUrl
            placeholderText: "Server address"
            Layout.fillWidth: true
        }
    }

    // Transparent: the window's photo shows through (ChessGame.qml, BL-11).
    background: Item {}

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: Math.max(height, content.implicitHeight + 2 * Theme.s5)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: content
            width: Math.min(flick.width - 2 * Theme.s6, 420)
            x: (flick.width - width) / 2
            y: Math.max(Theme.s5, (flick.height - implicitHeight) / 2)   // centred while it fits
            spacing: Theme.s3

            Image {
                source: "qrc:/app/pics/app-icon.png"   // 256 px: sharp up to 300 % scaling
                mipmap: true
                Layout.preferredWidth: 72; Layout.preferredHeight: 72
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                text: "Chess++"
                font: Theme.titleLarge
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                text: Online.available ? "Play against the computer, with a friend on this PC, or online" + (page._servers.length > 0 ? " on " + page._servers.map(s => s.name).join(" or ") : "") + "."
                                       : "Play against the computer or with a friend on this PC."
                color: Theme.textSecondary
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.s4
            }

            // LI-18: none without an online server's plugin.
            Repeater {
                model: page._servers
                delegate: ServerSignIn {}
            }
            Button {
                objectName: "createLocalProfile"
                text: "Create local profile"
                icon.source: Theme.icon("person-add")
                highlighted: true
                enabled: !page._linking
                Layout.fillWidth: true
                onClicked: page.createProfileRequested()
            }

            // BL-08: the browser may not have opened, or the user changed their mind.
            RowLayout {
                id: linkingRow
                visible: page._linking
                spacing: Theme.s2
                Layout.fillWidth: true

                BusyIndicator {
                    running: page._linking
                    Layout.preferredWidth: 20; Layout.preferredHeight: 20
                }
                Label {
                    text: page._linkingServer?.traits.browserSignIn ?? true
                          ? "Sign in on " + (page._linkingServer?.webHost ?? "") + " and allow Chess++ to play for you."
                          : "Connecting to " + (page._linkingServer?.name ?? "") + "…"
                    font: Theme.caption
                    color: Theme.textSecondary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Button {
                    text: "Cancel"
                    onClicked: UserManager.cancelLink()
                }
            }

            Label {
                id: errorLabel
                objectName: "welcomeError"
                visible: page._error !== "" && !page._linking
                text: "Couldn't sign in with " + page._errorServer + ": " + page._error
                color: Theme.critical
                font: Theme.caption
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Label {
                visible: Online.available
                text: "Local profiles work offline. You can link an online account later in your profile."
                font: Theme.caption
                color: Theme.textSecondary
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                Layout.topMargin: Theme.s2
            }

            // The servers that only take guests: few come for them on a first run.
            Button {
                objectName: "otherServersButton"
                visible: page._otherServers.length > 0
                text: "Other servers…"
                icon.source: Theme.icon("globe")
                flat: true
                enabled: !page._linking
                Layout.alignment: Qt.AlignHCenter
                onClicked: page.otherServersShown = !page.otherServersShown
            }
            ColumnLayout {
                id: otherServers
                visible: page.otherServersShown
                spacing: Theme.s3
                Layout.fillWidth: true
                Repeater {
                    model: page.otherServersShown ? page._otherServers : []
                    delegate: ServerSignIn {}
                }
            }
            Button {
                text: "Import a profile…"
                icon.source: Theme.icon("import")
                flat: true
                enabled: !page._linking
                Layout.alignment: Qt.AlignHCenter
                onClicked: page.importRequested()
            }
        }
    }
}
