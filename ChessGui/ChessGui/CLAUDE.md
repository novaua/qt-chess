# ChessGui/ChessGui/

The app: Qt Quick. The QML is in `qml/` (its own `CLAUDE.md`); the C++ beside it. **The C++ catalogue,
class by class, is `.claude/rules/chessgui-cpp.md`**: it loads with any `.h` / `.cpp` here. For a QML task
that needs `ChessConnector`'s API, Read it or `chessconnector.h`.

- **Start:** `main.cpp` → `AppServices` (makes the services, wires them, registers the QML singletons in
  module `ChessPlusPlus`); the UI tests' `TestSetup` uses `AppServices` too.
- **The C++ by area:**
  - the game: `chessconnector`, `boardpieces`, `movelistmodel`, `movegate`, `gameclock`, `claimwin`, `firstmovetimer`;
  - the robot: `ChessEnginePlayer`, `EngineLevel.h`, `PlayStyle.h`, `MoveTaste.h`, `engineworker`, `robotseat`; the engines (BL-06): `enginecheck`,
    `enginelist`, `enginesearch` (its names: `known-engines.txt` in `engines.qrc`); their downloads (BL-53): `enginecatalog` (`downloads.json` in `engines.qrc`), `filedownload`, `engineinstaller`, `enginedownloads`; the characters (BL-54):
    `robotcharacter`, `characterlist` (`characters.json` in `engines.qrc`);
  - kept games: `recentgames` (LI-15: the online server's finished ones, not kept), `gamelibrary`, `gamesignature`, `gamepgn`, `gameanalysis`, `gameanalyzer`;
  - profiles and app services: `UserManager`, `AvatarProvider`, `AppInfo`, `AppConfig`, `appservices`;
  - the broadcast (BL-22): `broadcastserver`, its page in `broadcast/` (`broadcast.qrc`);
  - infrastructure: `applog`, `guiwatchdog`, `frametrace`, `layoutgate`, `sceneinput`.
- **Assets:** `pics/` (the Classic pieces in `white/` and `black/`, PNGs whose letter case is FEN's reversed:
  `black/N.png` the black knight; the other piece sets' SVGs in `pieces/<set>/`, FEN-named `wN.svg` / `bN.svg`:
  `chessnut/` is Alexis Luengas's set (Apache 2.0, its `LICENSE.txt` beside it, installed in `licenses\`, credited
  in About), `obsidian/` a placeholder drawn for BL-43; an SVG needs
  `width`/`height` (else Qt decodes it at its viewBox's size); `avatars/`, `icons/`, the window's photo,
  the app icon), `sounds/*.wav`; all bundled through `qml.qrc`. Pieces are reached only through `Theme.piece()`,
  but for the broadcast's page: always `chessnut/` (`BroadcastServer`, BL-73).
- **A new file goes into every list that builds it:**
  - a `.cpp`: `ChessGui.vcxproj`, `ChessGui.pro`, `ChessGuiTests.vcxproj` (the link fails without it), and
    `ChessQtTests.vcxproj` when a Qt test covers it;
  - a QML file or asset: `qml.qrc`, `ChessGui.vcxproj`'s `<None>` list and `ChessGui.pro`'s `DISTFILES`.
