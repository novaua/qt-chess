---
id: BL-63
title: "A stream test fails now and then under load"
type: bug
status: done
priority: low
---

# BL-63 A stream test fails now and then under load

Found during CE-02 (2026-12-24). `LichessStreamTest::NotEstablished_LinesThenEnded_NoReconnect` (`ChessQtTests/LichessStreamTest.cpp:72`)
failed once: the event stream was requested twice instead of once ("Expected:<1> Actual:<2>"), the events themselves were right.
It happened while the UI tests were built and run beside it; then it passed in a full run and 12 of 12 times alone.

The cause isn't known. To check: whether `QNetworkAccessManager` sends the request again by itself when the connection closes early
(then the app isn't at fault), or `OnlineStream` reconnects where it shouldn't. To see it: repeat the test with the computer busy.

## Resolution

### 2026-12-25 — the tests' fake server closed too early (branch: bugs/streamTestTwice_251226)

- Cause: `QNetworkAccessManager` sends a GET again, once and by itself, when it sees the connection closed before it has read any
  of the answer (a POST never). `FakeLichess` wrote its answer and closed at once; on a busy computer Qt sometimes saw the close first.
  Seen with the processors kept busy: 94 of 1500 runs asked twice, the events always right. `OnlineStream` isn't at fault.
- Fix: `FakeLichess` closes nothing right after an answer any more. A stream is chunked, as lichess.org's, and `close()` ends it with
  the last chunk; an answer with a length is closed by the client. The same 1500 runs then asked once each. Closing 100 ms later was not
  enough (30 of 750).
- Also `tst_lichess` test 12b: the app's own refresh after `gameFinish` could show the next game before the test's click; the test waits
  for that refresh now.
- Checked: ChessQtTests 563 of 563 (Debug); the UI tests that use the fake (Release: `tst_lichess`, `tst_lichess960`, `tst_chat`,
  `tst_chatWindow`, `tst_rookrelay`, `tst_engineDownload`, `tst_firstRun`, `tst_profiles`).
