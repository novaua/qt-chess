import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// Refresh for the unfinished online games, with a ring while they load: on the Online page (its server's,
// Online.current.ongoingGames) and in the Continue list (`allServers`: every server's, Online.ongoingGames;
// LI-21). `showError`: the last refresh's error beside it (where nothing else says it).
RowLayout {
    property bool showError: false
    property bool allServers: false
    property bool button: true   // false: the page has its own, which calls refresh()

    readonly property bool loading: allServers ? Online.ongoingGamesLoading : (Online.current?.ongoingGamesLoading ?? false)
    readonly property string error: allServers
        ? Online.ongoingGamesErrors.map(e => "Couldn't load your " + e.serverName + " games: " + e.error).join(" · ")
        : (Online.current?.ongoingGamesError ?? "") !== ""
          ? "Couldn't load your " + Online.current.server.name + " games: " + Online.current.ongoingGamesError : ""

    spacing: Theme.s2

    function refresh() {
        if (allServers)
            Online.refreshOngoingGames()
        else if (UserManager.currentAccount.connected && Online.current && !Online.current.ongoingGamesLoading)
            Online.current.refreshOngoingGames()
    }

    Button {
        objectName: "refreshGamesButton"
        visible: parent.button
        text: "Refresh"
        flat: true
        enabled: Online.available && !parent.loading
        onClicked: parent.refresh()
    }
    BusyIndicator {
        visible: parent.loading
        running: visible
        Layout.preferredWidth: 20; Layout.preferredHeight: 20
    }
    Label {
        visible: parent.showError && parent.error !== ""
        text: parent.error
        color: Theme.critical
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }
}
