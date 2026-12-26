# ChessQtTests/

The tests of the Qt parts: a DLL for the Microsoft CppUnitTest runner (Test Explorer, or
`vstest.console.exe x64\Debug\ChessQtTests.dll`). It links ChessCore, UciConnector and OnlineCore, compiles the plugins' classes it tests
(`LichessServer`, `LichessAuth`, `LichessClient`; `RookrelayServer`, `RookrelayAuth`: the plugins' DLLs are in
`online\`, LI-18), and
**compiles the ChessGui sources it tests** (`AppConfig`, `UserManager`, `gamelibrary`, `gameanalyzer`,
`movegate`, …): a test of another ChessGui file adds that `.cpp` to `ChessQtTests.vcxproj`.

- **Running:** Qt's `bin` on `PATH`. `UciConnectorTest.cpp` and `ChessEnginePlayerTest.cpp` need Stockfish (one
  test of `GameAnalysisTest.cpp` and of `EngineCheckTest.cpp` too; the rest of it runs FakeUci, built with the tests). `LichessNetworkTests`
  (in `LichessClientTest.cpp`) calls the real lichess.org with a fake token. GitHub doesn't run this DLL
  (`tests.yml` runs ChessTests and the UI tests only): run it locally before a PR that touches what it tests.
- **One `QCoreApplication`** for the whole DLL, made by `TEST_MODULE_INITIALIZE` in `UciConnectorTest.cpp`; a
  test spins its own `QEventLoop` to wait for signals.
- `TestSupport.h`: `ToString(QString)` for CppUnitTest's messages; include it, don't define another.
- `FakeUciSupport.h` (BL-06): `FakeUciRun`, FakeUci copied into a folder of its own (an engine added by its path; always
  `FakeUci.exe`, and beside the test DLL, `DirTemplate()`: Windows Defender takes a renamed copy or one in `%TEMP%` for a trojan),
  its `FAKEUCI_*` modes set in the environment (taken away again) or for that copy alone (`SetForThisCopy`: its
  `fakeuci.env`), its log read back (`Received(line)`), `WriteNetwork` (BL-54: a network file for it).
- One test file per class under test (`<Class>Test.cpp`): `AppLogTest.cpp`, `GuiWatchdogTest.cpp`, `BoardPiecesTest.cpp`,
  `MoveListModelTest.cpp`, `ChatModelTest.cpp` (LI-08), `MoveGateTest.cpp`, `GameClockTest.cpp`, `ClaimWinTest.cpp`, `FirstMoveTimerTest.cpp` (LI-26), `UserManagerTest.cpp`,
  `GameLibraryTest.cpp` (the games library, BL-19; its signed files, BL-20), `GameSignatureTest.cpp` (BL-20: the
  signature, key 1 pinned, a game file read back), `GamePgnTest.cpp` (a kept game's PGN), `RecentGamesTest.cpp` (LI-15: an exported game's card and record), `BroadcastServerTest.cpp` (BL-22; the network's rules only with `setLoopbackOnly`: listening outside brings up Windows' firewall), `GameAnalysisTest.cpp`
  (the engine's analysis of a kept game), `EngineCheckTest.cpp` and `EngineListTest.cpp` (BL-06: an engine's check
  and quick look, `RealEnginesPass` with the engines in `CHESS_TEST_ENGINES`, exe paths separated by `;`, set
  only in the command that runs it, else skipped; the engines' list, `engines.json`, the start's fallback), `CharacterListTest.cpp` (BL-54: characters.json whole, offered only with their engine; one test plays them on Stockfish; `Maia_RealLc0` plays the Maia ones with the real Lc0, `CHESS_TEST_LC0`, and the networks in the folder `CHESS_TEST_NETWORKS`, set only in the command that runs it), `EngineSearchTest.cpp` (step 4: the
  known names, a folder two levels down, PATH, found engines looked at and added; FakeUci copies laid out with
  `FakeUciRun::Source()`), `EngineDownloadTest.cpp` (BL-53: the catalog, a file's download, the installer, the app's own Stockfish and its update, a downloaded Lc0 and its networks, from `FakeLichess` as the web server, a zip of FakeUci; `RealDownloads` takes the real ones from GitHub, 107 MB, with `CHESS_TEST_DOWNLOADS=1`, set only in the command that runs it), `UciConnectorTest.cpp` (the UCI protocol; `UciInfoLineTest`: info lines in Stockfish's and Lc0's order), `ChessEnginePlayerTest.cpp`
  (also `EngineWorker`; its seat: `RobotSeatTest.cpp`, BL-52; the levels' numbers; `PlayStyleTests`: BL-54's openings and taste), `OnlineHubTest.cpp` (LI-18: the plugins taken or skipped, their order, the current one, an
  address; LI-21: every server's challenges and games), `RookrelayTest.cpp` (LI-18 step 5b: rookrelay's server, its sign-in against `FakeLichess`, a guest's
  account; LI-38: a move while it restarts; LI-40: quick pairing's wishes, who else is waiting), and the Lichess ones below.
- **Lichess without Lichess:** `LichessClientTest.cpp`'s `LichessReconnectTests`, `LichessStreamTest.cpp`,
  `LichessChallengeTest.cpp`, `LichessSeekTest.cpp` (LI-09's quick pairing seek, `FakeSeekLichess`) and `LichessChatTest.cpp` (LI-08; `FakeLichess` answers the chat paths itself: `chatHistory`, `chatPostStatus`, `chatPosts`) play
  against `FakeLichess` (`FakeLichess.h`), a `QTcpServer` on 127.0.0.1 that answers each request with
  `onRequest(socket, method, path)` and keeps a stream open until the handler closes it. The client is pointed at
  it with `LichessClient::setBaseUrl` and made quick with `setStreamTiming` (and `setRequestTimeout`: LI-12's
  `LichessTimeoutTests`, a route that never answers). A new Lichess behaviour gets its
  fake answer here, never a call to lichess.org.
