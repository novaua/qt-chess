# BL-53 Download engines: hand tests

For the owner, a Release build, with the real GitHub. The automatic tests play every step against a server of their own
with a stand-in engine; only the real thing shows the real sizes, speeds and what an antivirus says. Everything is under
**Settings → Computer → Manage…**; the files go to `<data>\engines\` (*Settings → Data* opens the data folder). Write **OK** or
what happened instead, with the time (the log's lines start `Engines:`).

| # | Do | Look for | Result |
|---|---|---|---|
| 1 | No Stockfish: rename `engines\stockfish.exe` beside the app (and take any other off `PATH`), start the app, Settings | "No engine found…" with **Download Stockfish** | |
| 2 | Download Stockfish → Download | The question names the version, the size, GitHub and the licence, its links open; the bar moves; "Unpacking…", "Checking…"; Settings says "Stockfish … · in use" | |
| 3 | A game against the computer, level 3 | It is rated | |
| 4 | An older Stockfish: put 17.1 back as `engines\stockfish.exe`, take the app's download away (`<data>\engines\stockfish-…`), start, Manage… | **Update**; after it the new version is in use, also after a restart | |
| 5 | Update again as in 4, close the dialog while it runs | It goes on; a message says when it is here | |
| 6 | Lc0 → Download | In the list, "Checked", not in use; its row under the list is gone | |
| 7 | Get the Maia networks → Download | Three rows, all "Checked"; the button is gone | |
| 8 | Play vs computer → Characters, one game against each Maia | They are there without anything else to do, and play | |
| 9 | Choose Lc0, restart the app | Still chosen; the networks still "Checked" | |
| 10 | Remove one Maia network, then Lc0 | The tooltip says "Deletes the download (… MB)"; the files are gone from `<data>\engines\` (after a game with it in this run: at the next start); Lc0 is offered again | |
| 11 | Remove Lc0 during a game against it | The game goes on; its folder is gone after the next start | |
| 12 | An Lc0 of your own, added by its file, then Remove | "From the list only": the file is still there | |
| 13 | A slow connection (a phone's), Cancel half-way, then again | Cancel works at once; the second try begins anew | |
| 14 | No network, open Manage… | "Couldn't reach…" with Try again; the rest of the dialog works | |
| 15 | A PC with another antivirus than Defender, or without the VC++ runtime | What it says about the new exe; the app's message is understandable | |
