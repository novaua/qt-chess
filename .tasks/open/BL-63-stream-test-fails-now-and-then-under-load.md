---
id: BL-63
title: "A stream test fails now and then under load"
type: bug
status: open
priority: low
---

# BL-63 A stream test fails now and then under load

Found during CE-02 (2026-12-24). `LichessStreamTest::NotEstablished_LinesThenEnded_NoReconnect` (`ChessQtTests/LichessStreamTest.cpp:72`)
failed once: the event stream was requested twice instead of once ("Expected:<1> Actual:<2>"), the events themselves were right.
It happened while the UI tests were built and run beside it; then it passed in a full run and 12 of 12 times alone.

The cause isn't known. To check: whether `QNetworkAccessManager` sends the request again by itself when the connection closes early
(then the app isn't at fault), or `OnlineStream` reconnects where it shouldn't. To see it: repeat the test with the computer busy.
