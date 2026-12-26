import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import ChessPlusPlus

// Settings: appearance, sound, gameplay, the computer, data, and About (its
// details and the keyboard shortcuts are dialogs, BL-64). Pushed over Home or the game like the Profile page; Back or Esc pops it. Changes apply at once (AppSettings, or
// config.json through ChessConnector for the engine protocol).
Page {
    id: page
    objectName: "settings"

    signal backRequested()
    signal exportRequested(string userId)
    signal importRequested()
    signal restoreRequested()
    signal soundPreviewRequested(string name)  // the volume slider: the window's GameSounds plays it

    // The page's own dialog is open: the window's shortcuts wait (ChessGame._dialogOpen).
    readonly property bool dialogOpen: gamesKeptConfirm.visible || enginesDialog.visible
                                       || aboutDialog.visible || shortcutsDialog.visible

    readonly property bool enginesOpen: enginesDialog.visible

    property string _backupMessage

    readonly property var _backups: UserManager.backups

    // The page's dialogs: its buttons' and the screenshot scenes'.
    function openEngines() { enginesDialog.open() }
    function downloadStockfish() { enginesDialog.openForDownload("stockfish") }
    function openAbout() { aboutDialog.open() }
    function openShortcuts() { shortcutsDialog.open() }

    Component.onCompleted: AppInfo.probeEngine()   // found at start (AppServices); looks again if it wasn't

    background: Rectangle { color: Theme.pageBg }

    header: CommandBar {
        messageArea: barFill   // the window's short messages show over it
        IconButton {
            objectName: "backButton"
            icon.source: Theme.icon("back")
            tip: "Back (Esc)"
            onClicked: page.backRequested()
        }
        Label {
            text: "Settings"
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

            // ── Appearance ──
            SectionCard {
                title: "Appearance"
                Layout.fillWidth: true

                SettingRow {
                    title: "App theme"
                    AppComboBox {
                        model: ["Use system setting", "Light", "Dark"]
                        currentIndex: AppSettings.theme
                        onActivated: index => AppSettings.theme = index
                        Accessible.name: "App theme"
                        Layout.preferredWidth: 200
                    }
                }
                SettingRow {
                    title: "Look"
                    description: "The colours of the app and the board. Automatic is Christmas from 1 December to 14 January, else Classic."
                                 + (Theme.siteLook !== "" ? " Now it follows the website of " + Online.siteThemeServer + "." : "")
                    AppComboBox {
                        objectName: "lookBox"
                        model: Theme.lookChoices
                        textRole: "name"
                        // The first is Automatic, also for a name this version doesn't have
                        currentIndex: Math.max(0, Theme.lookChoices.findIndex(l => l.id === AppSettings.look))
                        onActivated: index => AppSettings.look = Theme.lookChoices[index].id
                        Accessible.name: "Look"
                        Layout.preferredWidth: 200
                    }
                }
                // Not a SettingRow: the tiles need the card's width (BL-43).
                ColumnLayout {
                    id: piecesSetting
                    spacing: Theme.s2
                    Layout.fillWidth: true

                    Label { text: "Pieces"; Layout.fillWidth: true }
                    PieceSetPicker {
                        objectName: "pieceSetPicker"
                        Layout.fillWidth: true
                    }
                }
                SettingRow {
                    title: "Board coordinates"
                    description: "On the squares, the board is bigger."
                    AppComboBox {
                        model: ["Around the board", "On the squares"]
                        currentIndex: AppSettings.coordinatesInside ? 1 : 0
                        onActivated: index => AppSettings.coordinatesInside = index === 1
                        Accessible.name: "Board coordinates"
                        Layout.preferredWidth: 200
                    }
                }
                SettingRow {
                    title: "Reduce animations"
                    description: AppInfo.windowsAnimationsOff
                                 ? "On, because animation effects are off in Windows (Accessibility → Visual effects)."
                                 : "Nothing slides, fades, turns or pulses."
                    Switch {
                        checked: AppSettings.reduceMotion || AppInfo.windowsAnimationsOff
                        enabled: !AppInfo.windowsAnimationsOff
                        onToggled: AppSettings.reduceMotion = checked
                        Accessible.name: "Reduce animations"
                    }
                }
            }

            // ── Sound ──
            SectionCard {
                title: "Sound"
                Layout.fillWidth: true

                SettingRow {
                    title: "Sound effects"
                    description: "Moves, check, the end of a game, low time, challenges and chat."
                    Switch {
                        checked: AppSettings.musicEnabled
                        onToggled: AppSettings.musicEnabled = checked
                        Accessible.name: "Sound effects"
                    }
                }
                SettingRow {
                    title: "Volume"
                    enabled: AppSettings.musicEnabled
                    IconImageLabel { icon: "volume-mute" }
                    Slider {
                        from: 1; to: 5; stepSize: 1
                        snapMode: Slider.SnapAlways
                        value: AppSettings.soundVolume
                        Accessible.name: "Volume"
                        Layout.preferredWidth: 160
                        onMoved: {
                            AppSettings.soundVolume = value
                            page.soundPreviewRequested(value % 2 === 0 ? "moveOpponent" : "move")
                        }
                    }
                    IconImageLabel { icon: "volume" }
                }
            }

            // ── Gameplay ──
            SectionCard {
                title: "Gameplay"
                Layout.fillWidth: true

                SettingRow {
                    title: "Confirm before resigning"
                    Switch {
                        checked: AppSettings.confirmResign
                        onToggled: AppSettings.confirmResign = checked
                        Accessible.name: "Confirm before resigning"
                    }
                }
                SettingRow {
                    title: "Show legal moves"
                    description: "Dots on the squares the selected piece can move to."
                    Switch {
                        checked: AppSettings.showLegalMoves
                        onToggled: AppSettings.showLegalMoves = checked
                        Accessible.name: "Show legal moves"
                    }
                }
                SettingRow {
                    title: "Highlight the last move"
                    Switch {
                        objectName: "highlightLastMoveSwitch"
                        checked: AppSettings.highlightLastMove
                        onToggled: AppSettings.highlightLastMove = checked
                        Accessible.name: "Highlight the last move"
                    }
                }
                SettingRow {
                    title: "Rematch swaps colours"
                    description: "Online rematches always do."
                    Switch {
                        objectName: "rematchSwapsColoursSwitch"
                        checked: AppSettings.rematchSwapsColours
                        onToggled: AppSettings.rematchSwapsColours = checked
                        Accessible.name: "Rematch swaps colours"
                    }
                }
                SettingRow {
                    title: "Nudge before my first move"
                    description: "When you take long, your pieces wiggle, a sound plays and the taskbar button flashes."
                    Switch {
                        objectName: "nudgeFirstMoveSwitch"
                        checked: AppSettings.nudgeFirstMove
                        onToggled: AppSettings.nudgeFirstMove = checked
                        Accessible.name: "Nudge before my first move"
                    }
                }
            }

            // ── Computer ──
            SectionCard {
                title: "Computer"
                Layout.fillWidth: true

                // BL-06: the engine the robot and the analysis use; Manage… opens the list.
                SettingRow {
                    id: engineRow
                    objectName: "engineRow"
                    title: "Chess engines"
                    readonly property bool engineMissing: AppInfo.engineState === "missing"
                    description: EngineDownloads.running && engineMissing ? EngineDownloads.runningName + " · " + EngineDownloads.progressText
                        : Engines.fallbackMessage !== "" ? Engines.fallbackMessage
                        : AppInfo.engineFound ? AppInfo.engineName + " · in use"
                        : AppInfo.engineState === "checking" ? "Looking for the chess engine…"
                        : "No engine found, and the robot needs one. Download Stockfish, or add another with Manage…"
                          + (AppInfo.enginePath !== "" ? " " + AppInfo.enginePath + " didn't answer." : "")
                    Button {   // BL-53
                        objectName: "downloadStockfishButton"
                        visible: engineRow.engineMissing && !EngineDownloads.running
                        text: "Download Stockfish"
                        onClicked: page.downloadStockfish()
                    }
                    Button {
                        objectName: "manageEnginesButton"
                        text: "Manage…"
                        onClicked: page.openEngines()
                    }
                }
                SettingRow {
                    title: "Analysis depth"
                    description: "Deeper finds more, and takes longer."
                    AppComboBox {
                        objectName: "analysisDepthBox"
                        readonly property var depths: [10, 14, 18]
                        readonly property var names: ["Fast", "Normal", "Deep"]
                        model: names
                        currentIndex: Math.max(0, depths.indexOf(AppSettings.analysisDepth))
                        displayText: names[currentIndex] + " (depth " + depths[currentIndex] + ")"
                        onActivated: index => AppSettings.analysisDepth = depths[index]
                        Accessible.name: "Analysis depth"
                        Layout.preferredWidth: 180
                    }
                }
                SettingRow {
                    title: "Robot vs robot games"
                    description: "Home has a card to watch two robots play each other."
                    Switch {
                        objectName: "robotGamesSwitch"
                        checked: AppSettings.robotGames
                        onToggled: AppSettings.robotGames = checked
                        Accessible.name: "Robot vs robot games"
                    }
                }
                SettingRow {
                    title: "Send the game to the engine as"
                    description: "Try the moves only if an engine plays strangely."
                    AppComboBox {
                        model: ["Position (FEN)", "Start position and moves"]
                        currentIndex: ChessConnector.UseFen ? 0 : 1
                        onActivated: index => ChessConnector.UseFen = index === 0
                        Accessible.name: "Send the game to the engine as"
                        Layout.preferredWidth: 200
                    }
                }
            }

            BroadcastCard {   // BL-22
                objectName: "broadcastCard"
                Layout.fillWidth: true
            }

            // ── Data ──
            SectionCard {
                title: "Data"
                subtitle: "Backups of your profiles and statistics are made by themselves, and the last 3 are kept. "
                          + "Your games aren't in them: export a profile to keep those too."
                Layout.fillWidth: true

                SettingRow {
                    title: "Games kept"
                    description: "Beyond this the oldest finished game goes. Unfinished ones stay."
                    AppComboBox {
                        id: gamesKeptBox
                        objectName: "gamesKeptBox"
                        readonly property var counts: [50, 100, 200, 500]
                        model: counts
                        currentIndex: counts.indexOf(AppSettings.gamesKept)
                        displayText: AppSettings.gamesKept + " games"
                        onActivated: index => {
                            page.setGamesKept(counts[index])
                            currentIndex = Qt.binding(() => counts.indexOf(AppSettings.gamesKept)) // a refused change shows the old number again
                        }
                        Accessible.name: "Games kept"
                        Layout.preferredWidth: 140
                    }
                }

                SettingRow {
                    title: "Back up profiles"
                    description: page._backupMessage !== "" ? page._backupMessage
                               : page._backups.length > 0 ? "Latest backup: " + page._backups[0].date
                               : "No backup yet."
                    Button {
                        text: "Back up now"
                        enabled: !UserManager.dataDamaged
                        onClicked: page._backupMessage = UserManager.backupNow()
                            ? "Backed up: " + UserManager.backups[0].date
                            : "Couldn't back up the profiles. See the log for details."
                    }
                }
                SettingRow {
                    title: "Restore from a backup"
                    description: ChessConnector.InGame ? "Leave the game to restore a backup."
                               : "Your profiles now are backed up first."
                    Button {
                        text: "Restore…"
                        enabled: page._backups.length > 0 && !ChessConnector.InGame
                        onClicked: page.restoreRequested()
                    }
                }
                SettingRow {
                    title: "Profiles"
                    description: "One file with statistics and games, without your online sign-ins."
                    Button {
                        text: "Export…"
                        icon.source: Theme.icon("export")
                        enabled: UserManager.isLoggedIn
                        onClicked: page.exportRequested(UserManager.activeUserId)
                    }
                    Button {
                        text: "Import…"
                        icon.source: Theme.icon("import")
                        onClicked: page.importRequested()
                    }
                }
                SettingRow {
                    title: "Data folder"
                    description: "Profiles, settings, games and backups."
                    Button {
                        text: "Open"
                        icon.source: Theme.icon("folder-open")
                        onClicked: Qt.openUrlExternally(AppInfo.dataFolder)
                    }
                }
                SettingRow {
                    title: "Log files"
                    description: "Attach them to a problem report."
                    Button {
                        text: "Open"
                        icon.source: Theme.icon("folder-open")
                        onClicked: Qt.openUrlExternally(AppInfo.logFolder)
                    }
                }
            }

            // ── About ──
            SectionCard {
                title: "About"
                Layout.fillWidth: true

                SettingRow {
                    title: "Chess++ " + AppInfo.version
                    description: "Licences, source code and how to report a problem."
                    Button {
                        objectName: "aboutButton"
                        text: "Details…"
                        onClicked: page.openAbout()
                    }
                }
                SettingRow {
                    title: "Keyboard shortcuts"
                    Button {
                        objectName: "shortcutsButton"
                        text: "Show…"
                        onClicked: page.openShortcuts()
                    }
                }
            }
        }
    }

    // A small icon beside a control (the volume slider's ends).
    component IconImageLabel: IconImage {
        property string icon
        source: Theme.icon(icon)
        sourceSize.width: Theme.iconSizeDense; sourceSize.height: Theme.iconSizeDense
        color: enabled ? Theme.textSecondary : Theme.textDisabled
    }

    // Data → "Games kept" (BL-19): a smaller number deletes the oldest finished games, so it asks first.
    // The setting is every profile's: the count is too. GameLibrary.keepCount follows it (ChessGame.qml).
    function setGamesKept(count) {
        const gone = GameLibrary.finishedBeyond(count)
        if (gone <= 0) {
            AppSettings.gamesKept = count
            return
        }
        gamesKeptConfirm.count = count
        gamesKeptConfirm.gone = gone
        gamesKeptConfirm.open()
    }

    EnginesDialog { id: enginesDialog }   // BL-06: Computer → Manage…
    AboutDialog { id: aboutDialog }
    ShortcutsDialog { id: shortcutsDialog }

    ConfirmDialog {
        id: gamesKeptConfirm
        objectName: "gamesKeptConfirm"
        property int count
        property int gone
        title: "Keep only " + count + " finished games?"
        text: (gone === 1 ? "1 finished game is" : gone + " finished games are")
              + " deleted for good: the oldest beyond " + count + " of each profile on this computer. Unfinished games stay."
        acceptText: gone === 1 ? "Delete 1 game" : "Delete " + gone + " games"
        onAccepted: AppSettings.gamesKept = count
    }
}
