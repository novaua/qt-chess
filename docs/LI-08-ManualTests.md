# LI-08 — Chat in online games: hand tests

The plan: [LI-08-ChatPlan.md](LI-08-ChatPlan.md). Two accounts on lichess.org are needed (call them **A**, the one
signed in to Chess++, and **B**, played on lichess.org's website in a browser).

## Part 1 — record one real game (before step 1 is merged)

Step 1's code expects Lichess to answer in a certain way (the plan's table "The Board API"). One recorded game
settles it. **Never paste or commit a token**: replace it with `<token>` in anything you keep.

1. B challenges A (or the other way round) to a **Rapid or Classical** game, casual, on lichess.org. Play it from
   A's side through a personal API token with the `board:play` scope (Chess++ can be closed).
2. Start this in a terminal, with A's token, as soon as the game has an id `<id>`:
   `curl -N -H "Authorization: Bearer <token>" https://lichess.org/api/board/game/stream/<id>`
   Keep it running for the whole game and save its output (`> game-stream.txt`).
3. During the game, on lichess.org, type a few lines **as B**, and as A on the website too: *Hello*, *Good luck*, a
   line of 140 characters, a line with `+`, `&` and an emoji. Offer a draw, decline it, ask for a takeback.
4. In a second terminal, as A: `curl -s -H "Authorization: Bearer <token>" https://lichess.org/api/board/game/<id>/chat`
   (the chat so far), and send one line:
   `curl -s -X POST -H "Authorization: Bearer <token>" -d "room=player" --data-urlencode "text=Hi from the API" https://lichess.org/api/board/game/<id>/chat`
   Look at the stream in the first terminal: **does our own line come back as a `chatLine`?**
5. Resign (or finish) the game. **After it has ended**, repeat the `GET` and the `POST` of step 4, and type a line
   as B on the website: **does the POST work? does the GET show B's line?** (This decides whether the chat stays
   usable after the end, as the plan's D says.)
6. Drop the stream (Ctrl+C) in a rejoined game and start it again: **does the new `gameFull` replay the chat?**
7. Give me: the `chatLine` lines, the `GET` answers, the `POST` answers (status and body), what B's website showed
   for the draw offer and the takeback (is it a `lichess` line in the chat?), and anything surprising. They go into
   `docs/lichess/` as the fake server's real lines.

## Part 2 — the window (after step 2)

Chess++ signed in as A, B on the website; a Rapid game between them.

1. The chat button is in the bottom right of the game page, not over a square, a clock or a button; no button in a
   game against the computer, against Lichess's AI, a two-player game, a replay, or on rookrelay.
2. B types *Hello*: the button's badge says 1, it pulses, a soft sound plays, and "B: Hello" is in Recent messages
   (Ctrl+M). Open the chat: the badge goes; the header says "Chat room", the input "Please be nice in the chat!",
   the line is "B: Hello".
3. A line typed in the window and sent with Enter shows once on lichess.org and once in the window (not doubled);
   the same from lichess.org's side.
4. The four start phrases (Hello, Good luck, Have fun!, You too!) are there; one clicked is sent and the four go.
   A line of 141 characters can't be typed past 140.
5. A draw offer or takeback: lichess.org's own line shows in grey italics (if Lichess sends it in the chat).
6. **Chat off** hides the lines and stops sound, badge and sending; on again, what B said meanwhile is there.
7. Esc closes the chat, not the game; `C` opens it with the focus in the input; a click on the board with the chat
   open moves the piece (or only closes the chat: write down which).
8. Narrow window (640×560): the button above the moves sheet's handle, the chat fits the window.
9. Rejoin the game from Home's Continue: the chat so far is there.
10. The game ends: the chat stays; the end phrases (Good game, Well played, Thank you, I've got to go, Bye!) show;
    one sent goes; B's reply on the website arrives within a few seconds, with the sound and the badge.
11. Leave the game: the chat is gone; nothing more is asked of lichess.org (watch `GET …/chat` stop in the log).
12. (Not needed: LI-29 found that Lichess answers ok then, never an error.) Account B has chat disabled or is in a closed chat (if you can): the send shows "Chat failed: …" under the
    input, not a window message.

## Result so far

- 2026-12-21, first look by the owner on lichess.org: everything worked as expected; the chat works after the game's end.
- 2026-12-21, part 1 done by a script with two test accounts: [LI-08-Recorded.md](LI-08-Recorded.md). It also covered, at
  the API, part 2's 3 (the echo), 5 (draw and takeback lines come in the chat), 9 (a rejoin must `GET`) and 10 (the chat
  after the end). Still to see in the window: 2, 6, 7, 8, 11, 12 (and the look of 5).

- 2026-12-21, **the window itself against the real lichess.org**: account A in Chess++ (a one-off, uncommitted harness:
  the app's UI-test window linked with a test token, account B played by a script on cues), a casual Rapid game.
  Passed: 1 (the button covers no square, 1400x900), 2 (B's "Hello": badge 1, the `chat` sound, "...: Hello" first in
  Recent messages, nothing over the board), 3 (a phrase and a typed line each once in the window and once on
  lichess.org, no doubled echo, B's reply with the chat open: no sound, no badge), 4 (the four start phrases, "Good luck"
  sent and the group gone; the field's limit 140), 5 (B's draw offer is a grey `server` line "Black offers draw"), 6 (Chat
  off: nothing shown, counted or heard; on again, what B said meanwhile is there), 7 (Esc closes the chat and the game
  stays, `C` opens it with the cursor in the input; a move played with the chat open), 8 (640x560: the button above the
  handle, the panel inside the window), 10 (B resigned: the chat stays open, the end phrases show, our "Good game" and B's
  "Thanks!" reached both sides, B's later line gave the badge and the sound within 5 s; B reading the chat afterwards
  saw our three lines once each).
  Found: with the chat open in the narrow window the panel covers part of the board and takes the clicks there:
  [BL-46](../.tasks/open/BL-46-open-chat-covers-board-squares-in-narrow-window.md).
  Not done: 9 (Continue from Home: the app can't leave a game without resigning; the rejoin's `GET` was seen in the
  recording), 11 (that the polling stops: seen only with the fake server, `tst_chat`), 12 (a closed chat can't be made).
