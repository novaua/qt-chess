import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// Settings → Broadcast (BL-22): the game on the board in a browser (Broadcast, the app's small web server).
SectionCard {
    title: "Broadcast"
    subtitle: "Watch the game on the board in a browser. Viewers only see it; an online game shows once it is over."

    SettingRow {
        title: "Show the game in a browser"
        description: Broadcast.error !== "" ? "Not running. " + Broadcast.error
                   : Broadcast.viewers === 1 ? "1 page is open."
                   : Broadcast.viewers > 1 ? Broadcast.viewers + " pages are open." : ""
        Switch {
            objectName: "broadcastSwitch"
            checked: AppSettings.broadcast
            onToggled: AppSettings.broadcast = checked
            Accessible.name: "Show the game in a browser"
        }
    }
    SettingRow {
        objectName: "broadcastAddress"
        visible: Broadcast.url !== ""
        title: "Address"
        description: Broadcast.url
        Button {
            objectName: "broadcastCopyButton"
            text: "Copy"
            onClicked: AppInfo.copyToClipboard(Broadcast.url, "Address copied")
        }
        Button {
            text: "Open"
            onClicked: Qt.openUrlExternally(Broadcast.url)
        }
    }
    SettingRow {
        title: "Who can watch"
        description: AppSettings.broadcastNetwork
                     ? "Anyone on your network who has the address, which is new each time. Windows may ask you to allow it."
                     : "Only a browser on this computer."
        AppComboBox {
            objectName: "broadcastWhoBox"
            model: ["This computer", "Local network"]
            currentIndex: AppSettings.broadcastNetwork ? 1 : 0
            onActivated: index => AppSettings.broadcastNetwork = index === 1
            Accessible.name: "Who can watch"
            Layout.preferredWidth: 180
        }
    }
    SettingRow {
        title: "Port"
        description: "Change it if another program uses it."
        TextField {
            objectName: "broadcastPortField"
            text: AppSettings.broadcastPort
            validator: IntValidator { bottom: 1024; top: 65535 }
            inputMethodHints: Qt.ImhDigitsOnly
            onEditingFinished: AppSettings.broadcastPort = Number(text)
            onActiveFocusChanged: if (!activeFocus && !acceptableInput)   // an unfinished number: the old one again
                text = Qt.binding(() => AppSettings.broadcastPort)
            Accessible.name: "Port"
            Layout.preferredWidth: 100
        }
    }
}
