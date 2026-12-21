---
id: BL-50
title: "LichessChatTest's SendChat_PostsTheRoomAndTheText expects the answers in the order sent"
type: bug
status: open
priority: low
---

# BL-50 LichessChatTest's SendChat_PostsTheRoomAndTheText expects the answers in the order sent

Found on the way in LI-19 (2026-12-21, `vstest.console.exe x64\Debug\ChessQtTests.dll`, the owner's PC): 423 of
424 passed; `LichessChatTests::SendChat_PostsTheRoomAndTheText` failed; run alone three times it failed once more,
then passed twice.
LI-19 changed nothing the chat uses.

**What failed:** line 102 (`areEqual(…, watch.sent)`): expected `g1 Good luck + have fun! || g1 aaaa…`, got
`g1 aaaa… || g1 Good luck + have fun!`. The two POSTs reached `FakeLichess` in the order sent (the `chatPosts`
asserts on lines 100–101 passed), but the client's `chatSent` signals came in the order the answers came back:
`QNetworkAccessManager` sends the two requests on two connections at once, so either answer can come first.

**The fix (test only):** compare `watch.sent` without its order (both lines there, two of them), or send the second
line once the first one's `chatSent` came. The app doesn't depend on the order: `ChatModel` matches each answer to
its own line (`notePending`, `addMine`).

**To see it:** run the test alone a few times (`/Tests:SendChat_PostsTheRoomAndTheText`); 2 of 4 runs failed here.
