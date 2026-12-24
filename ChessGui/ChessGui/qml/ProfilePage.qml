import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import ChessPlusPlus
import "games.js" as Games

// The active profile: name and avatar (applied right away), the linked online accounts (one per server), the
// statistics per opponent, and export / delete. Pushed over Home or the game; Back pops it.
Page {
    id: page
    objectName: "profile"

    signal backRequested()
    signal exportRequested(string userId)
    signal deleteRequested(string userId)
    signal disconnectAccountRequested(string serverId, string serverName, string username)

    function _levelName(level) {
        var levels = ChessConnector.Levels
        return level >= 1 && level <= levels.length ? "Level " + level + " · " + levels[level - 1].name
                                                    : "Level not recorded"
    }
    function _opponentText(row) {
        switch (row.kind) {
        case "computer": return "Robot · " + _levelName(row.level)
        case "character": return row.name + " · Character"   // BL-54
        case "guest":    return "Guest"
        case "online":   return row.name + " games"   // a server's: "Lichess games"
        case "earlier":  return "Two players, before results were kept"
        default:         return row.name
        }
    }
    readonly property var _ratingPools: [
        { key: "bullet", name: "Bullet" }, { key: "blitz", name: "Blitz" }, { key: "rapid", name: "Rapid" },
        { key: "classical", name: "Classical" }, { key: "correspondence", name: "Correspondence" },
        { key: "chess960", name: "Chess960" }   // LI-01A stage 2: one pool for every speed
    ]

    background: Rectangle { color: Theme.windowBg }

    header: CommandBar {
        messageArea: barFill   // the window's short messages show over it
        IconButton {
            objectName: "profileBackButton"
            icon.source: Theme.icon("back")
            tip: "Back (Esc)"
            onClicked: page.backRequested()
        }
        Label {
            text: "Profile"
            font: Theme.bodyStrong
            id: barFill
            Layout.fillWidth: true
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: content.implicitHeight + 2 * Theme.s5
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: content
            width: Math.min(flick.width - 2 * Theme.s5, 640)
            x: (flick.width - width) / 2
            y: Theme.s5
            spacing: Theme.s3

            // ── Identity ──
            SectionCard {
                title: "Name and avatar"
                Layout.fillWidth: true

                RowLayout {
                    spacing: Theme.s3
                    Layout.fillWidth: true

                    // The avatar opens the choice of them, and closes it (BL-64).
                    AbstractButton {
                        id: avatarButton
                        objectName: "avatarButton"
                        implicitWidth: 64; implicitHeight: 64
                        checkable: true
                        hoverEnabled: true
                        Accessible.name: "Change avatar"
                        ToolTip.visible: hovered
                        ToolTip.text: "Change avatar"
                        ToolTip.delay: 400
                        background: Rectangle {
                            radius: Theme.radiusCard
                            color: avatarButton.hovered || avatarButton.checked ? Theme.cardBgHover : "transparent"
                            border.color: Theme.cardStroke
                            FocusRing { visible: avatarButton.visualFocus }
                        }
                        contentItem: Item {
                            Image {
                                anchors.centerIn: parent
                                width: 52; height: 52
                                source: "qrc:/app/pics/avatars/" + UserManager.activeUserAvatar + ".png"
                                sourceSize: Qt.size(104, 104)
                            }
                            Rectangle {   // the pencil: it can be changed
                                anchors { right: parent.right; bottom: parent.bottom }
                                width: 22; height: 22; radius: 11
                                color: Theme.cardBg
                                border.color: Theme.cardStroke
                                IconImage {
                                    anchors.centerIn: parent
                                    source: Theme.icon("edit")
                                    sourceSize: Qt.size(14, 14)
                                    color: Theme.textSecondary
                                }
                            }
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                    }
                    TextField {
                        id: nameField
                        text: UserManager.activeUserName
                        placeholderText: "Your name"
                        maximumLength: 40
                        Layout.fillWidth: true
                        Accessible.name: "Name"
                        onEditingFinished: {
                            if (text.trim() === "") text = UserManager.activeUserName
                            else if (text.trim() !== UserManager.activeUserName)
                                UserManager.updateProfile(text.trim(), UserManager.activeUserAvatar)
                        }
                    }
                }
                AvatarPicker {
                    objectName: "avatarPicker"
                    visible: avatarButton.checked
                    columns: Math.max(5, Math.min(10, Math.floor((content.width - 2 * Theme.s4 + spacing) / (cellSize + spacing))))
                    cellSize: 48
                    selected: UserManager.activeUserAvatar
                    onPicked: name => UserManager.updateProfile(UserManager.activeUserName, name)
                }
            }

            // ── Online accounts ── (LI-18: one row per server whose plugin is there; an account of a server
            // without its plugin stays in the profile, unshown)
            SectionCard {
                objectName: "onlineAccounts"
                visible: Online.available
                title: "Online accounts"
                Layout.fillWidth: true

                Repeater {
                    model: Online.providers
                    delegate: OnlineAccount {
                        required property var modelData
                        objectName: "account-" + modelData.id
                        server: Online.client(modelData.id).server
                        ratingPools: page._ratingPools
                        foldable: true
                        Layout.fillWidth: true
                        onDisconnectRequested: (serverId, serverName, username) =>
                            page.disconnectAccountRequested(serverId, serverName, username)
                    }
                }
            }

            // ── Statistics ──
            SectionCard {
                title: "Statistics"
                subtitle: UserManager.gamesPlayed === 0 ? "No finished games yet."
                    : UserManager.totals.games + " games · " + UserManager.totals.wins + " won · "
                      + UserManager.totals.draws + " drawn · " + UserManager.totals.losses + " lost · since "
                      + UserManager.statsCreatedDate
                Layout.fillWidth: true

                // The rating vs the robot (BL-19 step 5): stored as it goes, kept in the profile's games.
                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: Theme.s2
                    spacing: Theme.s3
                    Label {
                        objectName: "profileRating"
                        visible: GameLibrary.ratedGames > 0
                        text: Games.ratingText(GameLibrary.rating, GameLibrary.ratingProvisional)
                        font: Theme.subtitle
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label {
                            text: "Rating vs the robot"
                            font: Theme.bodyStrong
                        }
                        Label {
                            text: GameLibrary.ratedGames === 0
                                  ? "No rating yet. Finish a game against the robot without a takeback to get one."
                                  : GameLibrary.ratingProvisional
                                  ? "Provisional: " + GameLibrary.ratedGames + " of " + GameLibrary.provisionalGames + " rated games so far."
                                  : GameLibrary.ratedGames + " rated games. Games against the robot without a takeback count."
                            font: Theme.caption
                            color: Theme.textSecondary
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }

                GridLayout {
                    visible: UserManager.gamesPlayed > 0
                    columns: 5
                    columnSpacing: Theme.s4
                    rowSpacing: Theme.s1
                    Layout.fillWidth: true

                    Repeater {
                        model: ["Opponent", "Games", "Won", "Drawn", "Lost"]
                        Label {
                            required property string modelData
                            required property int index
                            text: modelData
                            font: Theme.caption
                            color: Theme.textSecondary
                            horizontalAlignment: index === 0 ? Text.AlignLeft : Text.AlignRight
                            Layout.fillWidth: index === 0
                        }
                    }
                    Repeater {
                        model: UserManager.statistics
                        delegate: Repeater {
                            required property var modelData
                            readonly property var row: modelData
                            model: [page._opponentText(row), row.games, row.wins, row.draws, row.losses]
                            Label {
                                required property var modelData
                                required property int index
                                text: modelData
                                elide: Text.ElideRight
                                font.features: { "tnum": 1 }
                                horizontalAlignment: index === 0 ? Text.AlignLeft : Text.AlignRight
                                Layout.fillWidth: index === 0
                            }
                        }
                    }
                }
            }

            // ── Data ──
            SectionCard {
                title: "Profile data"
                subtitle: "An export is one file with this profile, its statistics and games, for another PC or "
                          + "as a backup. It never contains your online sign-ins."
                Layout.fillWidth: true

                RowLayout {
                    spacing: Theme.s2
                    Button {
                        text: "Export profile…"
                        icon.source: Theme.icon("export")
                        onClicked: page.exportRequested(UserManager.activeUserId)
                    }
                    Button {
                        objectName: "deleteProfileButton"
                        text: "Delete profile…"
                        icon.source: Theme.icon("delete")
                        enabled: !ChessConnector.InGame
                        onClicked: page.deleteRequested(UserManager.activeUserId)
                    }
                }
                Label {
                    visible: ChessConnector.InGame
                    text: "Leave the game to delete this profile."
                    font: Theme.caption
                    color: Theme.textSecondary
                }
            }
        }
    }
}
