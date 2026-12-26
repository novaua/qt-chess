pragma Singleton
import QtQuick
import ChessPlusPlus

// Colours, type, spacing and motion that the FluentWinUI3 style doesn't cover.
// Spec: docs/design/ThemeTokens.md. No other QML file hard-codes a colour.
QtObject {
    // 0 System, 1 Light, 2 Dark (AppSettings.theme). Forcing a scheme also restyles the Fluent controls.
    readonly property int scheme: AppSettings.theme
    onSchemeChanged: _applyScheme()
    Component.onCompleted: _applyScheme()   // the saved scheme: no change signal for a first value
    function _applyScheme() {
        Application.styleHints.colorScheme =
            [Qt.ColorScheme.Unknown, Qt.ColorScheme.Light, Qt.ColorScheme.Dark][scheme] ?? Qt.ColorScheme.Unknown
    }
    // -platform offscreen can't set the colour scheme and Fluent then draws its dark palette:
    // match it (screenshots on a locked screen, see the run-chess-app skill).
    readonly property bool _offscreen: Qt.platform.pluginName === "offscreen"
    readonly property bool dark: _offscreen || Application.styleHints.colorScheme === Qt.ColorScheme.Dark

    // Windows high contrast (Settings → Accessibility → Contrast themes): the theme's system colours,
    // solid fills and borders, as the Fluent controls do. Screenshots can force it (--high-contrast).
    property bool forceHighContrast: false
    readonly property bool highContrast: forceHighContrast
        || Application.styleHints.accessibility.contrastPreference === Qt.HighContrast
    readonly property SystemPalette _sys:      SystemPalette { colorGroup: SystemPalette.Active }
    readonly property SystemPalette _sysGrey:  SystemPalette { colorGroup: SystemPalette.Disabled }

    // ── The look (Settings → Look, AppSettings.look; BL-67) ──
    // Beside light and dark. Classic has no table: the roles below then are the app's own colours. The others' are
    // Viger Chess's (docs/design/SeasonThemes.md says why each is as it is). High contrast wins over every look.
    readonly property var looks: [
        { id: "classic",   name: "Classic" },
        { id: "icy",       name: "Icy" },
        { id: "christmas", name: "Christmas" }
    ]
    // What Settings offers: also "auto", the default (BL-68).
    readonly property var lookChoices: [{ id: "auto", name: "Automatic" }].concat(looks)
    readonly property bool _lookChosen: looks.some(l => l.id === AppSettings.look)
    // The look that shows, never "auto": that one, and a name this version doesn't have, is the look of the online
    // server's site once it has said one (LI-41), else Christmas in its season, else Classic.
    readonly property string look: highContrast ? "classic" : _lookChosen ? AppSettings.look
                                 : siteLook !== "" ? siteLook : christmasSeason ? "christmas" : "classic"
    readonly property string siteLook: looks.some(l => l.id === Online.siteTheme) ? Online.siteTheme : ""   // an unknown name: none
    // 1 December to 14 January, both days included, by the computer's own date (the website's days too).
    readonly property bool christmasSeason: _monthDay >= 1201 || _monthDay <= 114
    readonly property int _monthDay: Math.floor(_dayHour / 100)   // 1224: 24 December
    property int _dayHour: _readDayHour()     // 122418: from 18:00 that day
    // Where the date comes from: the UI tests set a day of their own, so they don't change with the calendar.
    property var clock: () => new Date()
    onClockChanged: readDay()
    // Each hour: the site's look changes by the day too, but by its own clock, and an answer may not have come.
    on_DayHourChanged: Online.refreshSiteTheme()
    function _readDayHour() {
        const now = clock()
        return ((now.getMonth() + 1) * 100 + now.getDate()) * 100 + now.getHours()
    }
    function readDay() { _dayHour = _readDayHour() }
    // The day changes while the app runs, or the computer slept through midnight: a look at the date each minute.
    readonly property Timer _dayTimer: Timer {
        interval: 60000; repeat: true
        running: !_lookChosen
        triggeredOnStart: true
        onTriggered: readDay()
    }
    readonly property var _lookColors: ({
        icy: {
            light: { windowBg: "#EAF4FA", layerBg: "#DBEBF5", cardBg: "#FAFDFF", cardBgHover: "#EEF6FA",
                     cardStroke: "#C5DBE7", divider: "#C5DBE7", accent: "#0B6799",
                     textPrimary: "#0F2433", textSecondary: "#3F5A6B", textDisabled: "#6D8696" },
            dark:  { windowBg: "#0B1721", layerBg: "#0F1E2A", cardBg: "#13232F", cardBgHover: "#172B39",
                     cardStroke: "#223A4B", divider: "#223A4B", accent: "#6CC3EE",
                     textPrimary: "#E3F0F7", textSecondary: "#9FB7C5", textDisabled: "#678092" },
            board: { squareLight: "#E6F1F7", squareDark: "#7EA8C3", lastMove: Qt.alpha("#F5CD50", 0.55),
                     selected: Qt.alpha("#0F4682", 0.45), dropSquare: "#0F4682", legalMoveDot: Qt.alpha("#0F4682", 0.45),
                     premove: Qt.alpha("#5A3296", 0.4), premoveDot: Qt.alpha("#5A3296", 0.4), bestMoveArrow: "#1E3A8A" }
        },
        christmas: {   // the accent green or gold, never red: red is "resign" and "delete"
            light: { windowBg: "#F3F7F1", layerBg: "#E1EDE0", cardBg: "#FFFFFF", cardBgHover: "#F4F7F5",
                     cardStroke: "#D0DECE", divider: "#D0DECE", accent: "#1B6440",
                     textPrimary: "#18241B", textSecondary: "#48584B", textDisabled: "#75867A" },
            dark:  { windowBg: "#0C1B13", layerBg: "#102317", cardBg: "#14281D", cardBgHover: "#1F2F1F",
                     cardStroke: "#264232", divider: "#264232", accent: "#EFBB4C",
                     textPrimary: "#F2EEE1", textSecondary: "#B0C0B1", textDisabled: "#728775" },
            board: { squareLight: "#F4ECD8", squareDark: "#5C9270", lastMove: Qt.alpha("#ECB832", 0.55),
                     selected: Qt.alpha("#B2222D", 0.5), dropSquare: "#B2222D", legalMoveDot: Qt.alpha("#B2222D", 0.5),
                     premove: Qt.alpha("#141E55", 0.45), premoveDot: Qt.alpha("#141E55", 0.45), bestMoveArrow: "#1E3A8A" }
        }
    })
    readonly property var _ui:    _lookColors[look]?.[dark ? "dark" : "light"] ?? null
    readonly property var _board: _lookColors[look]?.board ?? null

    // Windows' accent colour; ChessGame.qml gives the Fluent controls (the window's palette) `accent`.
    readonly property color systemAccent: _sys.accent
    readonly property color accent: _ui?.accent ?? (highContrast ? _sys.highlight : systemAccent)

    // ── Colour roles ──
    readonly property color windowBg:      _ui?.windowBg ?? (highContrast ? _sys.window : dark ? "#202020" : "#F3F3F3")
    // The pages' own background: see-through while it snows behind them (the window under them is windowBg).
    readonly property color pageBg:        snowing ? "transparent" : windowBg
    readonly property color layerBg:       _ui?.layerBg ?? (highContrast ? _sys.window : dark ? "#272727" : "#F9F9F9")
    readonly property color cardBg:        _ui?.cardBg ?? (highContrast ? _sys.window : dark ? "#2B2B2B" : "#FFFFFF")
    readonly property color cardBgHover:   _ui?.cardBgHover ?? (highContrast ? _sys.window : dark ? "#323232" : "#F6F6F6")
    readonly property color cardStroke:    _ui?.cardStroke ?? (highContrast ? _sys.windowText : dark ? "#1D1D1D" : "#E5E5E5")
    readonly property color divider:       _ui?.divider ?? (highContrast ? _sys.windowText : dark ? "#3A3A3A" : "#EAEAEA")
    readonly property color textPrimary:   _ui?.textPrimary ?? (highContrast ? _sys.windowText : dark ? "#FFFFFF" : "#1B1B1B")
    readonly property color textSecondary: _ui?.textSecondary ?? (highContrast ? _sys.windowText : dark ? "#CFCFCF" : "#5F5F5F")
    readonly property color textDisabled:  _ui?.textDisabled ?? (highContrast ? _sysGrey.windowText : dark ? "#787878" : "#A0A0A0")
    readonly property color focusStroke:   textPrimary   // the keyboard focus outline (FocusRing)
    readonly property color scrim:         highContrast ? "transparent" : dark ? "#66000000" : "#4D000000"
    // Status colours: text and icons; in high contrast the text colour (the InfoBar keeps its border).
    readonly property color success:       highContrast ? _sys.windowText : dark ? "#6CCB5F" : "#0F7B0F"
    readonly property color caution:       highContrast ? _sys.windowText : dark ? "#FCE100" : "#9D5D00"
    readonly property color critical:      highContrast ? _sys.windowText : dark ? "#FF99A4" : "#C42B1C"
    readonly property color criticalBg:    highContrast ? _sys.window : dark ? "#442726" : "#FDE7E9"
    // The analysis's judgements of a move (BL-19 step 7), lichess.org's blue, orange and red.
    readonly property color inaccuracy:    highContrast ? _sys.windowText : dark ? "#7CC4F0" : "#1F6FB2"
    readonly property color mistake:       highContrast ? _sys.windowText : dark ? "#F0B23E" : "#A85F00"
    readonly property color blunder:       critical
    readonly property color successBg:     highContrast ? _sys.window : dark ? "#393D1B" : "#DFF6DD"   // InfoBar backgrounds (WinUI)
    readonly property color cautionBg:     highContrast ? _sys.window : dark ? "#433519" : "#FFF4CE"
    // LI-07: a Lichess title before a player's name, as lichess.org colours it (BOT apart)
    readonly property color playerTitle:   highContrast ? _sys.windowText : dark ? "#E0A43A" : "#9A5F07"
    readonly property color botTitle:      highContrast ? _sys.windowText : dark ? "#D58BF2" : "#8A3BB0"
    readonly property color textOnColor:   "#FFFFFF"   // on a saturated fill, e.g. the level badges
    readonly property real  homeBackdropOpacity: highContrast ? 0 : dark ? 0.10 : 0.18
    // Selected card / list row (avatar pickers, current level); high contrast: the accent border only.
    readonly property color selectedBg: highContrast ? _sys.window : Qt.alpha(accent, dark ? 0.25 : 0.15)

    // The Christmas look's ribbon (Ribbon.qml), beside the accent; red only as an ornament, never on a control.
    readonly property color ribbonRed:  dark ? "#C5323C" : "#B2222D"
    readonly property color ribbonGold: "#E3B341"

    // ── Board (each look its own, the same in light and dark) ──
    readonly property color squareLight:  _board?.squareLight ?? "#ECF0F1"
    readonly property color squareDark:   _board?.squareDark ?? "#2F4F4F"
    readonly property color lastMove:     _board?.lastMove ?? Qt.alpha("#A8D8EA", 0.7)
    readonly property real  lastMoveFromOpacity: _board ? 1 : 0.7   // the first square of the last move, a further factor
    readonly property color selected:     _board?.selected ?? Qt.alpha(accent, 0.45)
    readonly property color dropSquare:   _board?.dropSquare ?? accent   // outline of the square under a dragged piece
    readonly property color legalMoveDot: _board?.legalMoveDot ?? Qt.alpha("#000000", 0.22)
    readonly property color premove:      _board?.premove ?? Qt.alpha("#C42B1C", 0.5)    // a premove's two squares (red, as on Lichess)
    readonly property color premoveDot:   _board?.premoveDot ?? Qt.alpha("#8B1A10", 0.4)    // where a premove may go
    // The analysis's arrows (MoveArrows): the engine's best move green (dark blue on the looks' lighter dark
    // squares, with an outline), the move played in its judgement's colour (lichess.org's).
    readonly property color bestMoveArrow: _board?.bestMoveArrow ?? "#2E9E41"
    readonly property color arrowOutline: _board ? Qt.alpha("#000000", 0.7) : "transparent"
    function markArrowColor(mark) {
        return mark === "??" ? "#DF5353" : mark === "?" ? "#E69F00" : "#56B4E9"
    }
    // The computer's levels: green (the weakest) to red (the strongest), spread over `count` levels
    // (ChessConnector.Levels.length).
    function levelColor(level, count) {
        const t = count > 1 ? (Math.max(1, Math.min(count, level)) - 1) / (count - 1) : 0
        return Qt.hsla((1 - t) * 0.36, 0.65, 0.45, 1)
    }
    readonly property color checkGlowCenter: "#FFD54A"   // the king in check: yellow in the middle …
    readonly property color checkGlowEdge:   "#E5341F"   // … red towards the edges
    // Pieces off the board (move list, captured strip): a glow of the other colour, so both show on any panel.
    readonly property color pieceGlowOnBlack: Qt.alpha("#FFFFFF", 0.45)
    readonly property color pieceGlowOnWhite: Qt.alpha("#000000", 0.35)
    readonly property color flaggedKing:  "#C42B1C"   // light-mode critical; dark's pink fades on the board

    // ── Type ramp (family: the app font, Segoe UI) ──
    readonly property font caption:    Qt.font({ pixelSize: 12 })
    readonly property font body:       Qt.font({ pixelSize: 14 })
    readonly property font bodyStrong: Qt.font({ pixelSize: 14, weight: Font.DemiBold })
    readonly property font subtitle:   Qt.font({ pixelSize: 20, weight: Font.DemiBold })
    readonly property font title:      Qt.font({ pixelSize: 28, weight: Font.DemiBold })
    readonly property font titleLarge: Qt.font({ pixelSize: 40, weight: Font.DemiBold })

    // ── Spacing (4 px grid), radius, sizes ──
    readonly property int s1: 4
    readonly property int s2: 8
    readonly property int s3: 12
    readonly property int s4: 16
    readonly property int s5: 24
    readonly property int s6: 32
    readonly property int s7: 48
    readonly property int radiusCard:   8
    readonly property int radiusAvatar: 6
    readonly property int iconSize:      20
    readonly property int iconSizeDense: 16
    readonly property int iconSizeCard:  24   // Home cards
    readonly property int commandBarHeight: 48
    // Game page
    readonly property int playerCardHeight: 60
    readonly property int sidePanelWidth:   280   // move list beside the board (wide windows)
    readonly property int playerColumnWidth: 260  // the player cards left of the board (BL-13)
    readonly property int sheetHandleHeight: 44   // the collapsed move sheet (narrow windows)

    // The squares' share of the board item; the rest is the edge for the coordinates outside.
    readonly property real boardSquares: AppSettings.coordinatesInside ? 1.0 : 0.95

    // ── Motion ──
    // Settings → Reduce animations, or Windows' animation effects are off: the board turns at once,
    // pages and pieces don't slide or fade in, nothing pulses.
    // Screenshots force it (not saved), so the same scene gives the same picture (no pulse caught half-way).
    property bool forceReduceMotion: false
    property bool windowsAnimationsOff: AppInfo.windowsAnimationsOff   // a UI test sets its own: they are off on GitHub's runner
    readonly property bool reduceMotion: AppSettings.reduceMotion || windowsAnimationsOff || forceReduceMotion
    // Snow.qml, only in the Christmas look (so never in high contrast); in a screenshot scene never, even one with motion.
    readonly property bool snowing: look === "christmas" && !reduceMotion && !ChessConnector.ScreenshotScene.scene
    readonly property color snow: dark ? "#DFE9E4" : "#A9C4B8"
    readonly property int fast:   83
    readonly property int normal: 167
    readonly property int slow:   250

    function icon(name) { return "qrc:/icons/" + name + ".svg" }
    // An analysis mark's colour: "?!" an inaccuracy, "?" a mistake, "??" a blunder.
    function markColor(mark) {
        return mark === "??" ? blunder : mark === "?" ? mistake : mark === "?!" ? inaccuracy : textPrimary
    }
    // The piece sets (Settings → Pieces, AppSettings.pieceSet; BL-43). Classic: the PNGs in pics/white/ and
    // pics/black/; the others: SVGs in pics/pieces/<id>/ (Chessnut: Alexis Luengas, Apache 2.0).
    readonly property var pieceSets: [
        { id: "classic",  name: "Classic" },
        { id: "chessnut", name: "Chessnut" },
        { id: "obsidian", name: "Obsidian" }
    ]
    // Piece image by key: "N" white knight, "n" black knight, in `set` (the chosen one when left out). Every
    // binding that calls it follows a change of the setting: the board, previews, the captured strip, …
    function piece(key, set) {
        var id = set || AppSettings.pieceSet
        var black = key === key.toLowerCase()
        if (id === "classic" || !pieceSets.some(s => s.id === id))   // or a set this version doesn't have
            return black ? "qrc:/piece/pics/black/" + key.toUpperCase() + ".png"
                         : "qrc:/piece/pics/white/" + key.toLowerCase() + ".png"
        return "qrc:/piece/pics/pieces/" + id + "/" + (black ? "b" : "w") + key.toUpperCase() + ".svg"
    }
}
