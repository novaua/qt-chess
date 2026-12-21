import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// First run (no profiles yet): sign in on an online server, which makes a profile named after the account
// (one button per server that has a browser sign-in or guests, LI-18 step 5b: "Continue with Lichess", "Play on
// rookrelay as a guest"), or create a local profile. ChessGame.qml owns the dialogs and answers the signals.
Page {
    id: page
    objectName: "welcome"

    signal createProfileRequested()
    signal importRequested()

    readonly property bool _linking: UserManager.linkingServer !== ""
    readonly property var _linkingServer: _linking ? Online.client(UserManager.linkingServer)?.server ?? null : null
    property string _error
    property string _errorServer   // the name of the server that refused

    // The loaded servers a first run can sign in to: in the browser, or as a guest.
    readonly property var _servers: Online.providers.map(p => Online.client(p.id)?.server)
        .filter(s => s && (s.traits.browserSignIn || s.traits.guestSignIn))
    readonly property string _serverNames: Online.providers.map(p => p.name).join(" or ")

    Connections {
        target: UserManager
        function onLinkFailed(serverId, error) {
            page._error = error
            page._errorServer = Online.client(serverId)?.server.name ?? ""
        }
    }

    // Transparent: the window's photo shows through (ChessGame.qml, BL-11).
    background: Item {}

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Theme.s6, 420)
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
            text: Online.available ? "Play against the computer, with a friend on this PC, or online on " + page._serverNames + "."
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
            delegate: ColumnLayout {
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
                    highlighted: true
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
        }

        // BL-08: the browser may not have opened, or the user changed their mind.
        RowLayout {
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
            visible: page._error !== "" && !page._linking
            text: "Couldn't sign in with " + page._errorServer + ": " + page._error
            color: Theme.critical
            font: Theme.caption
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        Button {
            objectName: "createLocalProfile"
            text: "Create local profile"
            icon.source: Theme.icon("person-add")
            enabled: !page._linking
            Layout.fillWidth: true
            onClicked: page.createProfileRequested()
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
