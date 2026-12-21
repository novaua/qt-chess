# LI-30 — Chat on Viger Chess: hand tests

The plan: [LI-30-VigerChatPlan.md](LI-30-VigerChatPlan.md); the server's side: the update doc's section 7
([rookrelay/chesspp-update-211226.md](rookrelay/chesspp-update-211226.md)). On the owner's server, with chat switched
on in its admin console (`<address>/admin`; else every line is refused "Chat is off.").

Who plays: **Chess++** signed in to Viger Chess at the server's address (the Profile page), and the **website** in
a browser, a private window for a second guest. **Never paste or commit a token.**

Run on 2026-12-21 by Claude with the owner's test accounts (Chess++ offscreen as one side, a script on the
server's API as the other): 1-7 passed. Left for eyes: the website's view, sound and colours, 8 live.

| # | Set-up | Do | Expected | Result |
|---|---|---|---|---|
| 1 | Chess++ as a guest; a guest on the website | Challenge each other; each sends a phrase | Chess++: the chat button; its input off, "With a guest, only these phrases can be sent"; nine phrases, all still there after one is sent. The website's line (also "Player") is the opponent's: unread badge, sound, the window's message |  OK (live, 2026-12-21; the other side by the API): input off, nine phrases kept, the other Player's line the opponent's, unread, told |
| 2 | as 1 | Send "Hello", then "Good luck" | both go; the website shows them |  OK (live): both sent, each once; the other guest's typed line refused by the server. The website's view not seen |
| 3 | Chess++ with an account (a token from `<address>/me`); an account on the website | Type "hi there", and "good␣␣game" (two spaces) | each shows **once** on both sides, the second as "good game"; lichess.org's phrase groups (four before the end) |  OK (live) |
| 4 | as 3 | Send an emoji line from the website | it shows in Chess++ |  OK (live): sent by the API, not from the website |
| 5 | as 3 | Leave the running game (Home), Continue it | the lines are there, each on its side (ours in the accent colour) |  OK (live): the lines back on their sides; the colour not seen (offscreen) |
| 6 | as 3 | Finish the game; type a line on the website | it arrives within 5 s (20 s after a quiet while) |  OK (live): in 5.0 s |
| 7 | as 3 | Send the same line twice | "Chat failed: You have just sent that." under the input; no second row |  OK (live): that message, no second row |
| 8 | lichess.org | A game with chat, as LI-08's checks | as before; a double space goes as one |  not run live; `tst_chat` (FakeLichess) passes |
