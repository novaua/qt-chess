import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import ChessPlusPlus

// LI-18 step 4: one online server's account in the profile (ProfilePage's "Online accounts"): linked (who,
// the ratings, its public page, Disconnect…), its sign-in expired (Reconnect), or not linked: the ways its
// traits offer (step 5b): Link in the browser, a pasted token (behind Advanced where the browser is offered),
// Play as a guest; the server's address where the player gives it (rookrelay's). The server's own words come
// from its OnlineServer.
ColumnLayout {
    id: row

    required property var server            // an OnlineServer: id, name, webHost, apiUrl, profileUrl(), tokenHint, traits
    property var ratingPools: []             // [{ key, name }]: the ratings shown, in this order
    property bool foldable: false            // one line with "Connect…" until it is clicked, while not linked (BL-64)
    signal disconnectRequested(string serverId, string serverName, string username)

    // The profile's account on this server, every field there when it has none.
    readonly property var account: {
        const accounts = UserManager.accounts
        for (let i = 0; i < accounts.length; ++i)
            if (accounts[i].server === server.id)
                return accounts[i]
        return { server: server.id, linked: false, connected: false, needsReconnect: false, username: "", ratings: {}, kid: false }
    }
    readonly property bool _linking: UserManager.linkingServer === server.id
    // A guest has no page (LI-32).
    readonly property string _profileUrl: account.username !== "" && account.kind !== "guest" ? server.profileUrl(account.username) : ""
    property string _linkError
    property bool   _showToken: false
    property bool   _opened: false
    readonly property bool _shown: !foldable || account.linked || _opened || _linking || _linkError !== ""   // all of it
    readonly property var  _traits: server.traits
    // Where it signs in: the address typed, for a server whose address is the player's; else its own.
    readonly property string _address: _traits.serverAddress ? addressField.text.trim() : ""
    readonly property bool _plainHttp: _traits.serverAddress && (_address === "" ? server.apiUrl : _address).startsWith("http:")

    spacing: Theme.s2

    Connections {
        target: UserManager
        function onLinkFailed(serverId, error) { if (serverId === row.server.id) row._linkError = error }
        function onAccountsChanged() { if (row.account.connected) { row._linkError = ""; row._opened = false } }
    }

    // The server, and who is linked there.
    RowLayout {
        spacing: Theme.s2
        Layout.fillWidth: true
        IconImage {
            source: Theme.icon("globe")
            sourceSize.width: Theme.iconSize; sourceSize.height: Theme.iconSize
            color: Theme.accent
        }
        Label {
            text: row.server.name
            font: Theme.bodyStrong
        }
        Label {
            visible: row.account.username !== ""
            text: row.account.username
            color: Theme.textSecondary
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
        Label {
            // A server at the player's address: which one (LI-18 step 5b)
            visible: row._traits.serverAddress && row.account.linked
            text: row.server.webHost
            font: Theme.caption
            color: Theme.textSecondary
        }
        Item { visible: row.account.username === ""; Layout.fillWidth: true }
        Label {
            visible: row.account.connected
            text: "Connected"
            color: Theme.success
            font: Theme.caption
        }
        Button {
            objectName: "connect-" + row.server.id
            visible: !row._shown
            text: "Connect…"
            Accessible.name: "Connect to " + row.server.name
            onClicked: row._opened = true
        }
    }
    Label {
        visible: row._shown && !row.account.linked
        text: "Link your " + row.server.name + " account to play online" + (row._traits.guestSignIn ? ", or play as a guest" : "")
              + ". The app can then create challenges and play your moves."
        font: Theme.caption
        color: Theme.textSecondary
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }

    // Expired or imported: the account is known, but this PC has no working sign-in.
    InfoBar {
        visible: row.account.needsReconnect && !row._linking
        closable: false
        severity: "caution"
        text: row.server.name + " sign-in expired for " + row.account.username + "."
              + (row._traits.browserSignIn ? "" : " Link it again below.")
        Layout.fillWidth: true
        Button {
            visible: row._traits.browserSignIn
            text: "Reconnect"
            highlighted: true
            onClicked: { row._linkError = ""; UserManager.linkAccount(row.server.id, "browser") }
        }
    }

    Flow {
        visible: row.account.linked
        spacing: Theme.s2
        Layout.fillWidth: true

        Repeater {
            model: row.ratingPools.filter(p => row.account.ratings[p.key] !== undefined)
            delegate: Rectangle {
                required property var modelData
                readonly property var perf: row.account.ratings[modelData.key]
                width: 112; height: 56
                radius: Theme.radiusCard
                color: Theme.layerBg
                border.color: Theme.cardStroke
                Accessible.name: modelData.name + " rating " + perf.rating
                Column {
                    anchors.centerIn: parent
                    Label {
                        text: perf.rating + (perf.prov ? "?" : "")
                        font: Theme.subtitle
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                    Label {
                        text: modelData.name
                        font: Theme.caption
                        color: Theme.textSecondary
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }
            }
        }
    }
    Label {
        visible: row.account.connected && Object.keys(row.account.ratings).length === 0
        text: "No rated games yet."
        font: Theme.caption
        color: Theme.textSecondary
    }
    Label {   // LI-29: why there is no chat in its games
        objectName: "kidMode-" + row.server.id
        visible: row.account.connected && row.account.kid
        text: "Kid mode is on: no chat."
        font: Theme.caption
        color: Theme.textSecondary
    }
    RowLayout {
        visible: row.account.linked
        spacing: Theme.s2
        Button {
            objectName: "openProfile-" + row.server.id
            visible: row._profileUrl !== ""
            text: "Open profile on " + row.server.webHost
            icon.source: Theme.icon("link")
            flat: true
            onClicked: Qt.openUrlExternally(row._profileUrl)
        }
        Button {
            objectName: "disconnect-" + row.server.id
            text: "Disconnect…"
            icon.source: Theme.icon("sign-out")
            flat: true
            enabled: !row._linking
            onClicked: row.disconnectRequested(row.server.id, row.server.name, row.account.username)
        }
    }

    // Not linked: the server's address first, where it is the player's (LI-18 step 5b).
    ColumnLayout {
        visible: row._shown && row._traits.serverAddress && !row.account.connected && !row._linking
        spacing: Theme.s1
        Layout.fillWidth: true
        Label {
            text: "Server address"
            font: Theme.caption
        }
        TextField {
            id: addressField
            objectName: "address-" + row.server.id
            text: row.account.linked && row.account.address !== "" ? row.account.address : row.server.apiUrl
            placeholderText: "http://192.168.1.20:3000"
            Layout.fillWidth: true
        }
        Label {
            visible: row._plainHttp
            text: "Plain HTTP: the sign-in travels unencrypted. Use it only on a network you trust."
            font: Theme.caption
            color: Theme.caution
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }

    // Then in the browser, as a guest, or with a personal API token (behind Advanced where the browser is offered).
    Button {
        objectName: "link-" + row.server.id
        visible: row._shown && !row.account.linked && row._traits.browserSignIn
        text: row._linking ? "Waiting for the browser…" : "Link " + row.server.name + " account"
        icon.source: Theme.icon("globe")
        highlighted: true
        enabled: !row._linking
        onClicked: { row._linkError = ""; UserManager.linkAccount(row.server.id, "browser") }
    }

    Button {
        objectName: "guest-" + row.server.id
        visible: row._shown && row._traits.guestSignIn && !row.account.connected && !row._linking
        text: "Play as a guest"
        icon.source: Theme.icon("person")
        highlighted: !row._traits.browserSignIn
        onClicked: { row._linkError = ""; UserManager.linkAccount(row.server.id, "guest", "", row._address) }
    }

    // Waiting for the browser (or the server), with Cancel (BL-08).
    RowLayout {
        visible: row._linking
        spacing: Theme.s2
        Layout.fillWidth: true
        BusyIndicator {
            running: row._linking
            Layout.preferredWidth: 20; Layout.preferredHeight: 20
        }
        Label {
            text: row._traits.browserSignIn
                  ? "Sign in on " + row.server.webHost + " and allow Chess++ to play for you. Didn't see a browser tab? Cancel and try again."
                  : "Connecting to " + row.server.name + "…"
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
        objectName: "linkError-" + row.server.id
        visible: row._linkError !== "" && !row._linking
        text: "Couldn't link the account: " + row._linkError
        color: Theme.critical
        font: Theme.caption
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }

    ColumnLayout {
        visible: row._shown && row._traits.tokenSignIn && !row.account.connected && !row._linking
        spacing: Theme.s2
        Layout.fillWidth: true

        Button {
            visible: row._traits.browserSignIn   // else the token is a main way: shown at once
            text: "Advanced: use an API token"
            icon.source: Theme.icon(row._showToken ? "prev" : "next")
            flat: true
            onClicked: row._showToken = !row._showToken
        }
        RowLayout {
            visible: row._showToken || !row._traits.browserSignIn
            spacing: Theme.s2
            Layout.fillWidth: true
            TextField {
                id: tokenField
                objectName: "token-" + row.server.id
                placeholderText: row.server.tokenHint
                echoMode: TextInput.Password
                Layout.fillWidth: true
            }
            Button {
                text: "Link"
                enabled: tokenField.text.trim() !== ""
                onClicked: {
                    row._linkError = ""
                    UserManager.linkAccount(row.server.id, "token", tokenField.text, row._address)
                    tokenField.text = ""
                }
            }
        }
    }
}
