import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus
import "lichess.js" as Lichess
import "timecontrols.js" as TimeControls

// The ways to play on the current online server, Online.current (LI-04, docs/LI-04-RejoinPlan.md; its name,
// links and what it allows from its server and traits, LI-18 step 5): the challenges to the player
// (BL-10), the player's unfinished games (Continue rejoins one; BL-17: also in Home's Continue list), quick
// pairing, joining by link, and last a new challenge, folded (BL-64). Pushed over Home by "Play online"; Back
// pops it. A game that starts replaces it by the game page (ChessGame.qml route()); the challenge
// waiting for the friend is ChessGame.qml's ChallengeDialog, over this page.
Page {
    id: page
    objectName: "online"

    signal backRequested()
    signal disconnectAccountRequested(string serverId, string serverName, string username)
    // LI-09 D2: the Custom tile: ChessGame's SeekDialog, with the card's rated and variant.
    signal customSeekRequested(bool rated, bool chess960, bool allowBots)
    property real customSeekSince: 0   // ChessGame: the dialog's last real-time seek, waiting on Custom

    // What is under way (BL-16: its button says so): "challenge" or "join"; "" when nothing is. An
    // Accept: ChessConnector.AcceptingChallengeId (shared with the challenge bar).
    property string _busyAction: ""
    readonly property bool _busy: _busyAction !== ""
    // That, or a rejoin (ChessConnector.continueOnlineGame): no second start meanwhile.
    readonly property bool _starting: _busy || ChessConnector.StartingOnlineGame || ChessConnector.AcceptingChallengeId !== ""

    readonly property string _opponent: opponentField.text.trim()   // empty: a challenge with a link
    readonly property bool _opponentValid: _opponent === "" || Online.current.isUsername(_opponent)
    readonly property bool _named: _opponent !== "" && _opponentValid
    // LI-39: the named opponent is one of the server's bots, clicked or typed: they play only with a clock.
    readonly property var _bot: Online.current.bots.find(b => b.name.toLowerCase() === _opponent.toLowerCase()) ?? null
    readonly property string _botName: _bot?.name ?? ""
    // Asked again with each list and when an account takes the guest's place: the answer may be another now.
    function _askBotRated() {
        if (_botName !== "" && _ratedAllowed)
            Online.current.askBotRated(_botName)
    }
    readonly property bool _botsLoading: Online.current.botsLoading
    on_BotNameChanged: _askBotRated()
    on_BotsLoadingChanged: if (!_botsLoading) _askBotRated()
    on_RatedAllowedChanged: _askBotRated()
    readonly property bool _botNeedsClock: _botName !== "" && !_realTime
    readonly property bool _realTime: tcType.checkedIndex === 1
    // What the chosen time control is on Lichess, and the player's rating there. Chess960 has one
    // pool for every speed (LI-01A stage 2).
    readonly property string _mode: variant.chess960 ? "Chess960"
                                  : _realTime ? tcClock.speed : tcType.checkedIndex === 2 ? "Correspondence" : ""
    readonly property var _perf: UserManager.currentAccount.ratings[_mode.toLowerCase()]

    readonly property var _games: Online.current.ongoingGames
    readonly property var _server: Online.current.server   // "Lichess", lichess.org
    readonly property var _traits: _server.traits
    readonly property int _myTurnCount: _games.filter(g => g.isMyTurn).length
    // A guest plays casual only where the server says so (rookrelay, LI-18 step 5b): no Rated choice then.
    readonly property bool _ratedAllowed: UserManager.currentAccount.kind !== "guest" || _traits.guestsRated
    readonly property bool _quickRated: AppSettings.quickRated && _ratedAllowed
    readonly property bool _quickBots: _traits.seekWishes && !_quickRated && AppSettings.quickBots   // LI-40
    // LI-27: the challenge card's Rated choice, with a clock or days only: a game without a clock is casual.
    // A bot: only while the server says it takes rated games (LI-39).
    readonly property bool _challengeRatedShown: _ratedAllowed && tcType.checkedIndex !== 0 && (!_bot || _bot.rated)
    readonly property bool _challengeRated: _challengeRatedShown && AppSettings.challengeRated
    readonly property var _challenges: Online.current.incomingChallenges
    // The last load of the games failed; still true while they load again, so Refresh doesn't take its card away.
    property bool _gamesFailed: false
    function _noteGames() {
        if (!Online.current.ongoingGamesLoading)
            _gamesFailed = Online.current.ongoingGamesError !== ""
    }
    Component.onCompleted: _noteGames()
    Connections {
        target: Online.current
        function onOngoingGamesChanged() { page._noteGames() }
        function onServerChanged() { page._loadPublic() }   // an account linked at another address
    }

    // What the server tells anyone, where it has it: its bots (LI-39), who is online (LI-41).
    function _loadPublic() {
        Online.current.loadBots()
        Online.current.loadOnlineNow()
    }
    // LI-41: "12 people and 7 bots online · 3 games"; "" until the server has said so.
    readonly property string _onlineText: {
        const now = Online.current.onlineNow
        if (now.people === undefined)
            return ""
        const count = (n, one, many) => n + " " + (n === 1 ? one : many)
        return count(now.people, "person", "people") + (now.bots > 0 ? " and " + count(now.bots, "bot", "bots") : "") + " online"
               + (now.games > 0 ? " · " + count(now.games, "game", "games") : "")
    }
    property var openLink: url => Qt.openUrlExternally(url)   // the UI tests open no browser

    // BL-10: one line under the challenger's name.
    function _challengeDetails(c) {
        const parts = [c.timeControlText, Lichess.speedName(c.speed), c.rated ? "Rated" : "Casual", c.sideText]
        if (c.variant !== "standard")
            parts.push(c.variantName)   // Lichess's name: "Chess960"
        if (c.rematchOf !== "")
            parts.push("Rematch")
        return parts.filter(p => p !== "").join(" · ")
    }
    // The reasons Lichess shows the challenger (Online.current::declineChallenge).
    readonly property var _declineReasons: [
        { text: "Decline",                     reason: "generic" },
        { text: "Not now",                     reason: "later" },
        { text: "Too fast for me",             reason: "tooFast" },
        { text: "Too slow for me",             reason: "tooSlow" },
        { text: "Not this time control",       reason: "timeControl" },
        { text: "Casual games only",           reason: "casual" },
        { text: "Rated games only",            reason: "rated" },
        { text: "Standard chess only",         reason: "standard" }
    ]

    // A join or challenge that is starting is dropped, so no game starts unexpectedly. Not when a
    // game did start: route() replaces this page by the game page then. A rejoin: ChessConnector.
    function _dropStarting() {
        if (_busy && !ChessConnector.InGame)
            Online.current.stopStream()
        _busyAction = ""
        ChessConnector.cancelOnlineStart()
    }
    // Pushed, or shown again (back from the Profile page). Nothing started from here is under way
    // any more: a game replaces the page, a failure says so (networkError).
    StackView.onActivated: {
        _busyAction = ""
        gamesRefresh.refresh()   // not while one is running: a new token (main.cpp) has started one already
        _loadPublic()
    }
    // Linked, reconnected or signed out (expired) while the page is open, e.g. the browser sign-in
    // ended after Back from the Profile page: what was starting belonged to the other account. The
    // list is refreshed by AppServices, which sees the new token. (UserManager.accountsChanged also
    // fires for a ratings update: not that.)
    readonly property bool _connected: UserManager.currentAccount.connected
    on_ConnectedChanged: _dropStarting()
    // Back while something is starting: drop it. Not a quick pairing seek: it goes on, shown in every
    // page's command bar (LI-09 D5: SeekIndicator; ChessGame says so on Back).
    StackView.onRemoved: _dropStarting()
    // LI-18 step 5b: another server chosen: what was starting was the other one's. Its seek ends (OnlineHub: one
    // at a time), and the next start of the app opens this one (AppSettings.onlineServer).
    function _chooseServer(serverId) {
        if (serverId === _server.id)
            return
        _dropStarting()
        errorBar.visible = false
        seekSentBar.visible = false
        gamesCard.showAll = false
        AppSettings.onlineServer = serverId
        Online.setCurrent(serverId)
        _noteGames()
        gamesRefresh.refresh()
        _loadPublic()
    }

    // LI-09: a quick pairing tile: a seek with that clock, rated or casual, Standard or Chess960.
    function _seek(limitSec, incSec) {
        errorBar.visible = false
        seekSentBar.visible = false
        quickVariant.remember()
        Online.current.startSeek(limitSec, incSec, 0, _quickRated, quickVariant.chess960 ? "chess960" : "standard", _quickBots)
    }
    // LI-40: any clock of a speed ("any": any at all).
    function _speedSeek(speed) {
        errorBar.visible = false
        seekSentBar.visible = false
        Online.current.startSpeedSeek(speed, _quickRated, _quickBots)
    }
    // The bars stay until a seek is sent (onSeekChanged, onSeekSent): Cancel in the dialog sends none.
    function _customSeek() {
        quickVariant.remember()
        customSeekRequested(_quickRated, quickVariant.chess960, _quickBots)
    }

    // LI-39: a bot's tile: the challenge card with its name, 5+3 unless the player has picked a clock, scrolled so that its
    // button is in view: the second click starts the game.
    function _chooseBot(name) {
        opponentField.text = name
        tcType.checkedIndex = 1
        if (!tcClock.chosen) {
            tcClock.limitSec = 300
            tcClock.incSec = 3
        }
        challengeCard.expanded = true
        revealTimer.revealEnd()
    }

    function _start(action) {
        errorBar.visible = false
        page._busyAction = "challenge"
        action()
    }
    function _challenge() {
        const limitSec = _realTime ? tcClock.limitSec : 0
        const incSec = _realTime ? tcClock.incSec : 0
        const days = tcType.checkedIndex === 2 ? tcDays.options[tcDays.checkedIndex].days : 0
        const color = side.options[side.checkedIndex].value
        // Standard or Chess960 (LI-01A stage 2): Lichess picks the 960 position.
        const v = variant.chess960 ? "chess960" : "standard"
        variant.remember()
        const rated = _challengeRated
        if (_opponent !== "")
            _start(() => Online.current.challengePlayer(_opponent, limitSec, incSec, days, color, v, rated))
        else
            _start(() => Online.current.createOpenChallenge(limitSec / 60, incSec, color, v, days, rated))
    }

    Connections {
        target: Online.current
        function onChallengeCreated(gameId, joinUrl) { page._busyAction = "" }
        function onDirectChallengeSent(challengeId, opponentName) { page._busyAction = "" }
        function onDirectChallengeLeft(opponentName) { page._busyAction = "" }
        function onChallengeDeclined(opponentName) { page._busyAction = "" }
        function onChallengeCanceled() { page._busyAction = "" }
        function onGameStarted(gameId, playingAsWhite, opponentName, opponentAvatarUrl) { page._busyAction = "" }
        // A failure because the sign-in was just lost isn't said here as well: the account card says it, and the
        // window's message (LI-24 review).
        function onNetworkError(message) {
            page._busyAction = ""
            if (UserManager.currentAccount.connected)
                errorBar.show(message, "critical")
        }
        function onChallengeAcceptFailed(challengeId, message) {
            page._busyAction = ""
            if (UserManager.currentAccount.connected)
                errorBar.show("Couldn't accept the challenge: " + message, "critical")
        }
        function onSeekFailed(message) {
            if (UserManager.currentAccount.connected)
                errorBar.show("Quick pairing: " + message, "critical")
        }
        function onTvGameFound(url) { page.openLink(url) }   // LI-41
        function onTvFailed(message) { errorBar.show("Couldn't open a game to watch: " + message, "caution") }
        function onSeekNearFailed(message) { errorBar.show(message, "caution") }   // LI-40: the seek waits on
        function onSeekSent(message) {   // D6: correspondence
            errorBar.visible = false
            seekSentBar.show(message, "success")
        }
        function onSeekChanged() {
            if (Online.current.seeking) {
                errorBar.visible = false
                seekSentBar.visible = false
            }
        }
    }

    background: Rectangle { color: Theme.pageBg }

    header: CommandBar {
        messageArea: barFill   // the window's short messages show over it
        IconButton {
            objectName: "onlineBackButton"
            icon.source: Theme.icon("back")
            tip: "Back (Esc)"
            onClicked: page.backRequested()
        }
        Label {
            text: "Play online"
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

        // A card at the end unfolded: scrolled to its title while the layouts settle, in the next frames.
        Timer {
            id: revealTimer
            property Item card: challengeCard
            property bool toEnd: false   // the page's end instead: the last card's button
            interval: 200
            function reveal(item) { card = item; toEnd = false; restart() }
            function revealEnd() { toEnd = true; restart(); show() }   // at once too: the card may be unfolded already
            function show() {
                const end = flick.contentHeight - flick.height
                flick.contentY = Math.max(0, toEnd ? end : Math.min(end, content.y + card.y - Theme.s3))
            }
        }
        onContentHeightChanged: if (revealTimer.running) revealTimer.show()

        ColumnLayout {
            id: content
            width: Math.min(flick.width - 2 * Theme.s5, 640)
            x: (flick.width - width) / 2
            y: Theme.s5
            spacing: Theme.s3

            // ── LI-18 step 5b: the server, when there are two or more ──
            RowLayout {
                visible: Online.providers.length > 1
                spacing: Theme.s2
                Layout.fillWidth: true
                Label {
                    text: "Play on"
                    color: Theme.textSecondary
                }
                ChoiceRow {
                    id: serverSwitch
                    objectName: "serverSwitch"
                    enabled: !page._starting
                    options: Online.providers.map(p => ({ label: p.name, id: p.id }))
                    checkedIndex: Math.max(0, Online.providers.findIndex(p => p.id === page._server.id))
                    onCheckedIndexChanged: page._chooseServer(options[checkedIndex].id)
                }
            }

            // ── LI-41: who is online there, and a game to watch on its site ──
            RowLayout {
                objectName: "onlineNowRow"
                visible: page._onlineText !== ""
                spacing: Theme.s2
                Layout.fillWidth: true
                Label {
                    objectName: "onlineNow"
                    text: page._onlineText
                    color: Theme.textSecondary
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Button {
                    objectName: "watchTvButton"
                    visible: Online.current.onlineNow.games > 0
                    enabled: !Online.current.tvLoading
                    flat: true
                    text: "Watch on " + page._server.name
                    icon.source: Theme.icon("link")
                    onClicked: Online.current.askTvGame()
                }
            }

            // ── Not connected: link the account first ──
            SectionCard {
                objectName: "accountCard"
                visible: !UserManager.currentAccount.connected
                title: UserManager.currentAccount.needsReconnect ? "Your " + page._server.name + " sign-in expired"
                                                                 : "Link an account to play online"
                Layout.fillWidth: true

                // Made anew for another server: nothing typed for one stays for the other. By `_connected`, not
                // currentAccount: that changes with any account's news too, and would drop what is typed.
                Repeater {
                    model: page._connected ? [] : [page._server]
                    delegate: OnlineAccount {
                        required property var modelData
                        server: modelData
                        Layout.fillWidth: true
                        onDisconnectRequested: (serverId, serverName, username) => page.disconnectAccountRequested(serverId, serverName, username)
                    }
                }
            }

            // ── BL-10: the challenges to the player, oldest first (the window's bar shows only one,
            // and not over this page) ──
            SectionCard {
                id: challengesCard
                objectName: "challengesCard"
                visible: UserManager.currentAccount.connected && page._challenges.length > 0
                title: "Challenges to you"
                subtitle: page._challenges.length === 1 ? "1 player is waiting for your answer."
                                                        : page._challenges.length + " players are waiting for your answer."
                Layout.fillWidth: true

                ColumnLayout {
                    spacing: Theme.s2
                    Layout.fillWidth: true

                    Repeater {
                        model: page._challenges
                        delegate: Rectangle {
                            id: challengeRow
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: challengeColumn.implicitHeight + 2 * Theme.s3
                            radius: Theme.radiusCard
                            color: Theme.layerBg
                            border.color: Theme.cardStroke
                            Accessible.role: Accessible.ListItem
                            Accessible.name: modelData.challengerName + ", " + page._challengeDetails(modelData)

                            ColumnLayout {
                                id: challengeColumn
                                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.s3 }
                                spacing: Theme.s1

                                Label {
                                    text: challengeRow.modelData.challengerText
                                    font: Theme.bodyStrong
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: page._challengeDetails(challengeRow.modelData)
                                          + (challengeRow.modelData.canPlayHere ? "" : " · Can't be played in Chess++ yet")
                                    font: Theme.caption
                                    color: Theme.textSecondary
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                RowLayout {
                                    spacing: Theme.s2
                                    Layout.topMargin: Theme.s1
                                    BusyButton {
                                        idleText: challengeRow.modelData.canPlayHere ? "Accept" : "Open on " + page._server.webHost
                                        idleIcon: Theme.icon(challengeRow.modelData.canPlayHere ? "play" : "link")
                                        busy: ChessConnector.AcceptingChallengeId === challengeRow.modelData.id
                                        busyText: "Accepting…"
                                        highlighted: challengeRow.modelData.canPlayHere
                                        enabled: !page._starting
                                        onClicked: {
                                            if (!challengeRow.modelData.canPlayHere) {
                                                Qt.openUrlExternally(challengeRow.modelData.url)
                                                return
                                            }
                                            errorBar.visible = false
                                            ChessConnector.acceptChallenge(challengeRow.modelData.id)
                                        }
                                    }
                                    Button {
                                        id: declineButton
                                        objectName: "declineButton"   // the online-challenges-decline scene
                                        text: "Decline…"
                                        enabled: !page._starting
                                        onClicked: declineMenu.open()
                                        AppMenu {
                                            id: declineMenu
                                            y: declineButton.height
                                            Repeater {
                                                model: page._declineReasons
                                                delegate: MenuItem {
                                                    required property var modelData
                                                    text: modelData.text
                                                    onTriggered: Online.current.declineChallenge(challengeRow.modelData.id, modelData.reason)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ── Your games: the unfinished ones, only when there are any (or they couldn't be loaded): one row,
            // the most urgent first, then "Show all" (BL-64) ──
            SectionCard {
                id: gamesCard
                objectName: "yourGamesCard"   // Home has a "gamesCard"
                property bool showAll: false
                readonly property bool needed: page._games.length > 0 || page._gamesFailed
                visible: UserManager.currentAccount.connected && needed
                title: "Your games"
                subtitle: Online.current.ongoingGamesError !== "" ? "Couldn't load your games: " + Online.current.ongoingGamesError
                        : page._games.length === 0 ? "Loading your games…"
                        : page._games.length + (page._games.length === 1 ? " game" : " games")
                          + (page._myTurnCount > 0 ? " · your turn in " + page._myTurnCount : "")
                Layout.fillWidth: true

                GridLayout {
                    id: gamesGrid
                    // From the card's inside, not from the layout's own width, which isn't known yet
                    // when the cards ask.
                    readonly property real innerWidth: gamesCard.contentWidth
                    readonly property real cardWidth: (innerWidth - (columns - 1) * columnSpacing) / columns
                    visible: page._games.length > 0
                    columns: innerWidth >= 440 ? 2 : 1
                    columnSpacing: Theme.s3
                    rowSpacing: Theme.s3
                    Layout.fillWidth: true

                    Repeater {
                        model: gamesCard.showAll ? page._games : page._games.slice(0, gamesGrid.columns)
                        delegate: OngoingGameCard {
                            required property var modelData
                            game: modelData
                            busy: page._starting
                            Layout.preferredWidth: gamesGrid.cardWidth
                        }
                    }
                }

                RowLayout {
                    spacing: Theme.s2
                    Button {
                        objectName: "showAllGamesButton"
                        visible: page._games.length > gamesGrid.columns
                        text: gamesCard.showAll ? "Show fewer" : "Show all " + page._games.length
                        onClicked: gamesCard.showAll = !gamesCard.showAll
                    }
                    OngoingGamesRefresh { id: gamesRefresh }   // the error is in the subtitle
                }
            }

            // No games: one line, so that a game started elsewhere can still be fetched.
            RowLayout {
                objectName: "noGamesRow"
                visible: UserManager.currentAccount.connected && !gamesCard.needed
                spacing: Theme.s2
                Layout.fillWidth: true
                Label {
                    text: Online.current.ongoingGamesLoading ? "Loading your games…" : "No unfinished games."
                    color: Theme.textSecondary
                }
                OngoingGamesRefresh {}
                Item { Layout.fillWidth: true }
            }

            // ── LI-09: quick pairing, as lichess.org's tiles: a random opponent of about the player's
            // rating. Rated by default (D3); its own Variant row (AppSettings.quickChess960). ──
            SectionCard {
                id: quickCard
                objectName: "quickPairingCard"
                visible: UserManager.currentAccount.connected
                title: "Quick pairing"
                subtitle: "Play someone of about your rating: " + page._server.name + " pairs you as soon as someone takes your seek."
                Layout.fillWidth: true

                VariantPicker {
                    id: quickVariant
                    quick: true
                    serverName: page._server.name
                    allowed: page._traits.chess960
                    enabled: !quickGrid.seeking
                    Layout.fillWidth: true
                    Component.onCompleted: choose(AppSettings.quickChess960)
                }
                Label { visible: page._ratedAllowed; text: "Rating"; color: Theme.textSecondary; font: Theme.caption }
                ChoiceRow {
                    id: quickRated
                    objectName: "quickRated"
                    visible: page._ratedAllowed
                    enabled: !quickGrid.seeking
                    checkedIndex: AppSettings.quickRated ? 0 : 1
                    options: [{ label: "Rated" }, { label: "Casual" }]
                    onCheckedIndexChanged: AppSettings.quickRated = checkedIndex === 0
                }
                Label {
                    objectName: "guestCasual"
                    visible: !page._ratedAllowed
                    text: "As a guest you play casual games. Link an account in your profile to play rated."
                    font: Theme.caption
                    color: Theme.textSecondary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                // LI-40: a bot when nobody comes, casual games only (the server's rule): off while Rated is chosen.
                CheckBox {
                    objectName: "quickAllowBots"
                    visible: page._traits.seekWishes
                    enabled: !quickGrid.seeking && !page._quickRated
                    text: "Allow bots"
                    checked: page._quickBots
                    onToggled: AppSettings.quickBots = checked
                }
                Label {
                    objectName: "quickBotsNote"
                    visible: page._traits.seekWishes
                    text: page._quickRated ? "Bots join casual games only."
                                           : "If nobody comes, a free bot plays you after about 15 seconds."
                    font: Theme.caption
                    color: Theme.textSecondary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                QuickPairingGrid {
                    id: quickGrid
                    objectName: "quickPairingGrid"
                    available: !page._starting && ChessConnector.CanAcceptChallenge
                    Layout.fillWidth: true
                    onSeekRequested: (limitSec, incSec) => page._seek(limitSec, incSec)
                    onSpeedSeekRequested: speed => page._speedSeek(speed)
                    onCustomRequested: page._customSeek()
                    customSince: page.customSeekSince
                }
                // Speeds the server lets no app seek (its traits): on its site only.
                Button {
                    objectName: "fastOnWebButton"
                    visible: !page._traits.fastSpeeds
                    flat: true
                    text: "Bullet and Blitz on " + page._server.webHost
                    icon.source: Theme.icon("link")
                    onClicked: Qt.openUrlExternally(page._server.webUrl + "/")
                }
                // While it waits: what, and Cancel (the tile's click cancels too).
                RowLayout {
                    objectName: "quickWaiting"
                    visible: quickGrid.seeking
                    spacing: Theme.s2
                    Layout.fillWidth: true
                    BusyRing {}
                    Label {
                        text: "Looking for an opponent… " + TimeControls.elapsed(quickGrid.elapsedSec)
                        font: Theme.bodyStrong
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Button {
                        objectName: "quickCancelButton"
                        text: "Cancel"
                        onClicked: Online.current.cancelSeek()
                    }
                }
                NearSeeks { Layout.fillWidth: true }   // LI-40
                Label {
                    visible: !quickGrid.seeking && !ChessConnector.CanAcceptChallenge
                    text: "Finish your game first: one real-time game at a time."
                    color: Theme.textSecondary
                    font: Theme.caption
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }

            // ── LI-39: the server's bots ──
            BotsCard {
                visible: UserManager.currentAccount.connected && available
                enabled: !page._starting
                selected: page._botName
                Layout.fillWidth: true
                onBotChosen: (name) => page._chooseBot(name)
            }

            // ── Join by link or id: the fallback ──
            SectionCard {
                visible: UserManager.currentAccount.connected
                title: "Join a game"
                subtitle: "Paste the link a friend sent you, or a game's id."
                Layout.fillWidth: true

                RowLayout {
                    spacing: Theme.s2
                    Layout.fillWidth: true

                    TextField {
                        id: joinUrlField
                        placeholderText: page._server.name + " link or game ID"
                        Layout.fillWidth: true
                        onAccepted: joinButton.clicked()
                    }
                    BusyButton {
                        id: joinButton
                        idleText: "Join"
                        busy: page._busyAction === "join"
                        busyText: "Joining…"
                        enabled: joinUrlField.text.trim() !== "" && !page._starting
                        onClicked: {
                            if (!enabled)
                                return
                            errorBar.visible = false
                            if (Online.current.joinFromUrl(joinUrlField.text.trim()))
                                page._busyAction = "join"
                            else
                                errorBar.show("That isn't a " + page._server.name + " link or game ID", "critical")
                        }
                    }
                }
            }

            // ── LI-15: the finished games on the server, folded: asked for only once it is unfolded (the server
            // limits the export), then kept until a game ends there or Refresh ──
            SectionCard {
                id: recentCard
                objectName: "recentGamesCard"
                readonly property var games: RecentGames.games
                readonly property bool loading: Online.current.recentGamesLoading
                readonly property bool stale: !Online.current.recentGamesLoaded
                // Whose list has to be asked for now ("": none): the card was unfolded, a game ended, an account
                // was linked or another server chosen.
                readonly property string wanted: visible && expanded && stale && !loading && Online.current.recentGamesError === ""
                                                 ? page._server.id + "/" + UserManager.currentAccount.username : ""
                onWantedChanged: Qt.callLater(load)   // once all of it has changed
                function load() {
                    if (wanted !== "")
                        Online.current.loadRecentGames()
                }
                foldable: true
                onExpandedChanged: if (expanded) revealTimer.reveal(recentCard)
                visible: UserManager.currentAccount.connected && page._traits.recentGames
                title: "Recent games"
                subtitle: !expanded ? "Your finished games on " + page._server.name + ", also those played elsewhere."
                        : Online.current.recentGamesError !== "" ? "Couldn't load your games: " + Online.current.recentGamesError
                        : games.length > 0 ? "Open replays a game here. Analyse there keeps it in Games."
                        : loading || stale ? "Loading your games…" : "No finished games on " + page._server.name + " yet."
                Layout.fillWidth: true

                GridLayout {
                    id: recentGrid
                    readonly property real innerWidth: recentCard.contentWidth
                    readonly property real cardWidth: (innerWidth - (columns - 1) * columnSpacing) / columns
                    visible: recentCard.expanded && recentCard.games.length > 0
                    columns: innerWidth >= 440 ? 2 : 1
                    columnSpacing: Theme.s3
                    rowSpacing: Theme.s3
                    Layout.fillWidth: true

                    Repeater {
                        model: recentCard.expanded ? recentCard.games : []
                        delegate: RecentGameCard {
                            required property var modelData
                            game: modelData
                            busy: page._starting
                            Layout.preferredWidth: recentGrid.cardWidth
                        }
                    }
                }

                RowLayout {
                    visible: recentCard.expanded
                    spacing: Theme.s2
                    Button {
                        objectName: "moreRecentGamesButton"
                        visible: Online.current.moreRecentGames
                        enabled: !recentCard.loading
                        text: "More"
                        onClicked: Online.current.loadMoreRecentGames()
                    }
                    Button {
                        objectName: "refreshRecentGamesButton"
                        text: "Refresh"
                        flat: true
                        enabled: !recentCard.loading
                        onClicked: Online.current.loadRecentGames()
                    }
                    BusyIndicator {
                        visible: recentCard.loading
                        running: visible
                        Layout.preferredWidth: 20; Layout.preferredHeight: 20
                    }
                }
            }

            // ── New game: a challenge with a link for the friend, or to a named player: made now and
            // then, so folded to its title (BL-64). The username first: Blitz depends on it ──
            SectionCard {
                id: challengeCard
                objectName: "challengeCard"
                foldable: true
                onExpandedChanged: if (expanded) revealTimer.reveal(challengeCard)
                visible: UserManager.currentAccount.connected
                title: "Challenge a friend"
                subtitle: "You get a link to send, or name a " + page._server.name + " player to challenge them directly."
                Layout.fillWidth: true

                ColumnLayout {
                    visible: challengeCard.expanded
                    spacing: Theme.s3
                    Layout.fillWidth: true

                    Label { text: page._server.name + " username (optional)"; color: Theme.textSecondary; font: Theme.caption }
                    TextField {
                        id: opponentField
                        objectName: "challengeOpponent"
                        placeholderText: "Leave empty to get a link"
                        maximumLength: 30
                        Layout.fillWidth: true
                        onAccepted: if (challengeButton.enabled) challengeButton.clicked()
                    }
                    Label {
                        visible: !page._opponentValid
                        text: "That isn't a " + page._server.name + " username: 2 to 30 letters, digits, - or _."
                        color: Theme.critical
                        font: Theme.caption
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    Label { text: "Time control"; color: Theme.textSecondary; font: Theme.caption }
                    ChoiceRow {
                        id: tcType
                        objectName: "challengeTimeType"
                        checkedIndex: 1
                        // Correspondence only where the server has it (its traits): the last, so the
                        // others keep their index.
                        options: [{ label: "No clock" }, { label: "Real time" }]
                                 .concat(page._traits.correspondence ? [{ label: "Correspondence" }] : [])
                    }
                    Label {
                        objectName: "botNeedsClock"
                        visible: page._botNeedsClock
                        text: "A bot plays only with a clock: choose Real time."
                        color: Theme.critical
                        font: Theme.caption
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    // Real time: on Lichess an open challenge (a link) can't be Blitz for a Board API player such
                    // as this app, a challenge to a named player can, Bullet never (LI-02). A server with
                    // fastSpeeds (its traits) takes any.
                    TimeControlPicker {
                        id: tcClock
                        objectName: "challengeClock"
                        visible: page._realTime
                        online: true
                        fastSpeeds: page._traits.fastSpeeds
                        blitzAllowed: fastSpeeds || page._opponent !== ""
                        limitSec: 900
                        incSec: 10
                        Layout.fillWidth: true
                    }
                    Label {
                        visible: page._realTime && !tcClock.blitzAllowed
                        text: "Blitz needs a " + page._server.name + " username: " + page._server.name + " allows it only in a direct challenge."
                        color: Theme.textSecondary
                        font: Theme.caption
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    // Correspondence: the days each player has for a move (Lichess's choices). Narrow buttons,
                    // so the seven fit the card in the narrowest window; the label wraps under them when
                    // even that is too wide. A row in a layout keeps its whole width and pushed the card's
                    // column, and the username field with it, out of the card (BL-23).
                    Flow {
                        visible: tcType.checkedIndex === 2
                        spacing: Theme.s2
                        Layout.fillWidth: true
                        ChoiceRow {
                            id: tcDays
                            objectName: "challengeDays"
                            checkedIndex: 2
                            buttonWidth: 48
                            options: [1, 2, 3, 5, 7, 10, 14].map(d => ({ label: String(d), days: d }))
                        }
                        Label {
                            objectName: "challengeDaysLabel"
                            height: tcDays.height
                            verticalAlignment: Text.AlignVCenter
                            text: tcDays.checkedIndex === 0 ? "day per move" : "days per move"
                            color: Theme.textSecondary
                        }
                    }
                    VariantPicker {
                        id: variant
                        online: true
                        serverName: page._server.name
                        allowed: page._traits.chess960
                        Layout.fillWidth: true
                        Component.onCompleted: choose(AppSettings.onlineChess960)
                    }
                    // LI-27: Rated or Casual (Quick pairing's order), casual by default as lichess.org's form; none
                    // for a guest who plays casual only (the note is Quick pairing's, above) nor without a clock.
                    Label { visible: page._challengeRatedShown; text: "Rating"; color: Theme.textSecondary; font: Theme.caption }
                    ChoiceRow {
                        id: challengeRated
                        objectName: "challengeRated"
                        visible: page._challengeRatedShown
                        checkedIndex: AppSettings.challengeRated ? 0 : 1
                        options: [{ label: "Rated" }, { label: "Casual" }]
                        onCheckedIndexChanged: AppSettings.challengeRated = checkedIndex === 0
                    }
                    Label {
                        objectName: "challengeRating"
                        visible: page._perf !== undefined
                        text: page._perf ? "Your " + page._mode + " rating: " + page._perf.rating + (page._perf.prov ? "?" : "") : ""
                        font: Theme.bodyStrong
                    }

                    Label { text: "Side"; color: Theme.textSecondary; font: Theme.caption }
                    ChoiceRow {
                        id: side
                        checkedIndex: 2
                        options: [{ label: "White",  value: "white"  },
                                  { label: "Black",  value: "black"  },
                                  { label: "Random", value: "random" }]
                    }

                    BusyButton {
                        id: challengeButton
                        objectName: "challengeButton"
                        idleText: page._named ? "Challenge " + page._opponent : "Create challenge"
                        idleIcon: page._named ? "" : Theme.icon("link")
                        busy: page._busyAction === "challenge"
                        busyText: page._named ? "Sending…" : "Creating…"
                        highlighted: true
                        enabled: !page._starting && page._opponentValid && !page._botNeedsClock && (!page._realTime || tcClock.ready)
                        Layout.topMargin: Theme.s1
                        onClicked: page._challenge()
                    }
                }
            }
        }
    }

    // Over the content, under the header: seen wherever the page is scrolled to.
    InfoBar {
        id: errorBar
        objectName: "onlineErrorBar"
        anchors { top: parent.top; topMargin: Theme.s2; horizontalCenter: parent.horizontalCenter }
        width: content.width
        z: 1
    }
    // LI-09 D6: a correspondence seek is on the server, which alone can cancel it.
    InfoBar {
        id: seekSentBar
        objectName: "seekSentBar"
        anchors { top: errorBar.visible ? errorBar.bottom : parent.top; topMargin: Theme.s2; horizontalCenter: parent.horizontalCenter }
        width: content.width
        z: 1
        Button {
            text: "Open on " + page._server.webHost
            icon.source: Theme.icon("link")
            onClicked: Qt.openUrlExternally(page._server.webUrl + "/")
        }
    }
}
