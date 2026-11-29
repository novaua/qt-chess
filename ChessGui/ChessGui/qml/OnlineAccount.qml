import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import ChessPlusPlus

// LI-18 step 4: one online server's account in the profile (ProfilePage's "Online accounts"): linked (who,
// the ratings, its public page, Disconnect…), its sign-in expired (Reconnect), or not linked (Link in the
// browser, or a pasted token behind Advanced). The server's own words come from its OnlineServer.
ColumnLayout {
    id: row

    required property var server            // an OnlineServer: id, name, webHost, profileUrl(), tokenHint
    property var ratingPools: []             // [{ key, name }]: the ratings shown, in this order
    signal disconnectRequested(string serverId, string serverName, string username)

    // The profile's account on this server, every field there when it has none.
    readonly property var account: {
        const accounts = UserManager.accounts
        for (let i = 0; i < accounts.length; ++i)
            if (accounts[i].server === server.id)
                return accounts[i]
        return { server: server.id, linked: false, connected: false, needsReconnect: false, username: "", ratings: {} }
    }
    readonly property bool _linking: UserManager.linkingServer === server.id
    readonly property string _profileUrl: account.username !== "" ? server.profileUrl(account.username) : ""
    property string _linkError
    property bool   _showToken: false

    spacing: Theme.s2

    Connections {
        target: UserManager
        function onLinkFailed(serverId, error) { if (serverId === row.server.id) row._linkError = error }
        function onAccountsChanged() { if (row.account.connected) row._linkError = "" }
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
        Item { visible: row.account.username === ""; Layout.fillWidth: true }
        Label {
            visible: row.account.connected
            text: "Connected"
            color: Theme.success
            font: Theme.caption
        }
    }
    Label {
        visible: !row.account.linked
        text: "Link your " + row.server.name + " account to play online. The app can then create challenges and play your moves."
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
        Layout.fillWidth: true
        Button {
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
    RowLayout {
        visible: row.account.linked
        spacing: Theme.s2
        Button {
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

    // Not linked: in the browser, or a personal API token behind Advanced.
    Button {
        objectName: "link-" + row.server.id
        visible: !row.account.linked
        text: row._linking ? "Waiting for the browser…" : "Link " + row.server.name + " account"
        icon.source: Theme.icon("globe")
        highlighted: true
        enabled: !row._linking
        onClicked: { row._linkError = ""; UserManager.linkAccount(row.server.id, "browser") }
    }

    // Waiting for the browser, with Cancel (BL-08).
    RowLayout {
        visible: row._linking
        spacing: Theme.s2
        Layout.fillWidth: true
        BusyIndicator {
            running: row._linking
            Layout.preferredWidth: 20; Layout.preferredHeight: 20
        }
        Label {
            text: "Sign in on " + row.server.webHost + " and allow Chess++ to play for you. Didn't see a browser tab? Cancel and try again."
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
        visible: row._linkError !== "" && !row._linking
        text: "Couldn't link the account: " + row._linkError
        color: Theme.critical
        font: Theme.caption
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }

    ColumnLayout {
        visible: !row.account.connected && !row._linking
        spacing: Theme.s2
        Layout.fillWidth: true

        Button {
            text: "Advanced: use an API token"
            icon.source: Theme.icon(row._showToken ? "prev" : "next")
            flat: true
            onClicked: row._showToken = !row._showToken
        }
        RowLayout {
            visible: row._showToken
            spacing: Theme.s2
            Layout.fillWidth: true
            TextField {
                id: tokenField
                placeholderText: row.server.tokenHint
                echoMode: TextInput.Password
                Layout.fillWidth: true
            }
            Button {
                text: "Link"
                enabled: tokenField.text.trim() !== ""
                onClicked: {
                    row._linkError = ""
                    UserManager.linkAccount(row.server.id, "token", tokenField.text)
                    tokenField.text = ""
                }
            }
        }
    }
}
