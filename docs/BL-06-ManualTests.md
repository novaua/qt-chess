# BL-06 Other chess engines (steps 2–4: choose and check, the engine at the setup, find engines) — Manual Tests

| | |
| :---- | :---- |
| **Date** | 2026-12-22 |
| **Build** | `features/bl06ChooseEngine_221226` (Release); scenarios 7–9: `features/bl06EngineAtSetup_221226`; 10–11: `features/bl06FindEngines_221226` |
| **Plan** | [`BL-06-EnginesPlan.md`](BL-06-EnginesPlan.md) |

The automated tests add copies of FakeUci, the tests' stand-in engine, and play it. Only a real engine shows
that its check passes in a sensible time, that the robot plays it at each level and that the analysis works
with it. Write the result in the last line of each scenario: **OK**, or what happened instead (and the time,
so the app log can be found: *Settings → Data → Log files*; this step's lines start `Engines:`, `[Robot]`
and `[Analysis]`).

**You need** Lc0 for the CPU (a release zip from GitHub, unpacked to a folder of its own, with its network
file beside `lc0.exe`), a USB stick for scenario 5, and for scenario 11 an official Stockfish download
(`stockfish-windows-x86-64-avx2.exe`, the long name) in a folder on `PATH`.

Already checked by the screenshot scenes, no need to look again: the dialog's layout (`engines`,
`engines-failed`, `engines-find`) and the Settings row (`settings`).

**Live run, 2026-12-23** (Claude, at the owner's request): scenarios 1, 2 and 4–11 were run with the real Lc0
v0.32.1 (its CPU build) in the UI tests' window (offscreen, Debug build of
`develop` at #316), six app starts on one data folder. Lc0 was added as an engine; the bundled engine there is
FakeUci (the tests' stand-in), so the messages say "FakeUci" where the app says "Stockfish". Lc0's folder was
copied into the run's data folder, and those copies were renamed, "unplugged" (moved away) and replaced between
the starts; the owner's own folders were only read. Not as by hand: the moves went through the board's drop
call, not mouse drags; the native file and folder dialogs weren't driven (their paths went to `Engines.add` /
`Engines.find`, as in the UI tests); the levels' strength was judged by the analysis, not by feel. The run's
test file and script are in the live harness (outside the repo), not committed.

## 1. Add Lc0 by its path

1. *Settings → Computer → Manage…*. The list has **Stockfish … (bundled)**, "In use".
2. **Add engine…**, pick `lc0.exe`.
   - **Expected**: "Checking …\lc0.exe…" with a spinner, then "Lc0 v… was added." in green. Its row says
     "Checked" (its path on hover over the name), and "strength limit" is **not** among what it can do. The check takes at most
     about 15 s (Lc0 loads its network first).
3. Click Lc0's round button.
   - **Expected**: Lc0 "In use", Stockfish "Checked". Done: the Computer row says "Lc0 v0.32.1 · in use". *About*
     says "The robot now plays Lc0 … by …, which you added."

Result: OK (live run, 2026-12-23): "Checking …\lc0.exe…", then "Lc0 v0.32.1 was added." after 0.8–0.9 s; its
row "Checked", Chess960, no strength limit. Chosen: Lc0 "In use", the bundled one "Checked"; the Computer row
"Lc0 v0.32.1" and its path; About "The robot now plays Lc0 v0.32.1 by The LCZero Authors., which you added." (the
author's own full stop before the comma: BL-57).

## 2. Lc0 at levels 1, 3 and 5

1. Home → *vs Computer*. **Expected**: "The robot plays Lc0 …. Games against it aren't rated." The Variant row
   is there only if this Lc0 has `UCI_Chess960` (recent ones do).
2. Play a few moves at **level 1**, then **3**, then **5** (a new game each, Ctrl+N).
   - **Expected**: the robot answers within about 2 s at 1–4 and about 3 s at 5; level 1 makes clear mistakes,
     level 5 doesn't. The robot's card says "Lc0 … · level N"; the levels help (F1) says this engine has no
     strength limit.
3. Leave a game, open *Games*: its card is titled with Lc0's name; *Export PGN*: the robot's tag is Lc0's name,
   without an Elo.
4. The log: a `[Robot]` line at each game's start (the engine, its path, the level, "picker" or "full strength").

Result: OK (live run, 2026-12-23): the note "The robot plays Lc0 v0.32.1. Games against it aren't rated.", the
Variant row shown (this Lc0 has `UCI_Chess960`). Five answers a level: level 1 0.7–1.3 s, level 3 0.9–1.6 s, level 5
1.5–2.2 s. The card "Lc0 v0.32.1 · level N"; the levels help gets the picker's hints (no strength limit). By the
analysis at Fast, Lc0 at level 1 played at 11 % accuracy with 3 blunders and 2 inaccuracies, at level 5 at 98 %
with none. Kept: engine Lc0, not rated; PGN `[Black "Lc0 v0.32.1"]`, no `BlackElo`; a `[Robot]` line at each start.

## 3. An analysis by Lc0 at Fast

1. *Settings → Computer → Analysis depth*: **Fast**. Open a finished game, **Analyse**.
   - **Expected**: done in about 1 s a position; the accuracy and the marks look sensible. The log's
     `[Analysis]` line names Lc0.

Result: OK (2026-12-23): with Lc0 as the default, the analysis worked and looked right (the depth wasn't noted).

## 4. The engine's folder renamed while the app is closed

1. Close the app. Rename Lc0's folder (`lc0` → `lc0-old`). Start the app.
   - **Expected**: soon after the window opens, a caution message: "Lc0 … wasn't found at …; the robot plays
     Stockfish …". A robot game plays Stockfish (rated again).
   - *Manage…*: Lc0 "Missing" in red, its round button still set (the choice stays), Stockfish "In use".
2. Close the app, rename the folder back, start it again.
   - **Expected**: no message; the robot plays Lc0 again.

Result: OK (live run, 2026-12-23): the message "Lc0 v0.32.1 wasn't found at …\lc0.exe; the robot plays …" at
start; *Manage…*: Lc0 "Missing", its round button still set, the bundled one "In use"; the setup has no Engine box;
a robot game plays the bundled engine and is rated. Renamed back: no message, Lc0 in use and playing again
(answer 1.2 s).

## 5. A USB stick unplugged

1. Copy Lc0's folder to a USB stick, add that `lc0.exe` (*Add engine…*) and choose it.
2. Close the app, unplug the stick, start the app.
   - **Expected**: as scenario 4: the message, Stockfish plays, Lc0 "Missing".
3. *Manage…* → Lc0's **Remove**. **Expected**: gone from the list, Stockfish chosen; the files on the stick
   untouched.

Result: OK (live run, 2026-12-23; the stick: a second copy of the folder, moved away while the app was closed):
the message, the bundled engine plays, Lc0 "Missing"; Remove: gone from the list, the bundled one the default;
the moved folder's files the same (names, sizes, times).

## 6. A changed file

1. With Lc0 chosen, close the app and replace `lc0.exe` by another build (or any other `.exe`). Start the app.
   - **Expected**: the chosen engine is checked again at start ("Checking…" in *Manage…*). Another Lc0 passes
     and is used; a program that isn't an engine fails ("…didn't pass its check (…); the robot plays
     Stockfish …").

Result: OK (live run, 2026-12-23): `lc0.exe` replaced by a Stockfish 19 build: checked again at start, passed and
used ("Stockfish 19" in use). Then replaced by `whoami.exe`: "Stockfish 19 didn't pass its check (It stopped while
it started: it may not be a UCI chess engine, or it needs files that aren't beside it.); the robot plays …", also
as the window's message (the name is the one of its last passed check).

## 7. The engine chosen at the setup (step 3)

1. With Lc0 added and the default (scenario 1), Home → *vs Computer*.
   - **Expected**: an **Engine** box under "You play", showing "Lc0 … (default)"; its list has Lc0 and
     Stockfish. With Stockfish alone (no engine added) there is no box.
2. Pick **Stockfish** in the box. **Expected**: the note "…aren't rated" goes, the Variant row comes back, the
   level's hint is Stockfish's. Start the game.
   - **Expected**: the robot's card says Stockfish; *Settings → Computer* still names Lc0 (the default didn't
     change). The log's `[Robot]` line names Stockfish.
3. Finish the game (resign), **Rematch**. **Expected**: Stockfish again.
4. Leave, *vs Computer* again. **Expected**: the box shows Stockfish (the last one picked).

Result: OK (live run, 2026-12-23): the Engine box, 2 engines, "Lc0 v0.32.1 (default)"; the bundled one picked: no
"aren't rated" note, the Variant row; it plays, the default stays Lc0; Rematch keeps it; the next setup shows it
(the last picked).

## 8. Play from here keeps the game's engine (step 3)

1. Open a finished game against Lc0 (*Games* → Open), step back a few moves, **Play from here → vs computer…**.
   - **Expected**: the box shows Lc0. Start: the robot is Lc0.

Result: OK (live run, 2026-12-23): after the bundled one was picked last, a finished Lc0 game replayed and stepped
back: Play from here's box shows "Lc0 v0.32.1 (default)", and Lc0 plays (answer 1.4 s).

## 9. Continue without the game's engine (step 3)

1. Start a game against Lc0, play a few moves, go Home (the game is kept unfinished). Close the app, rename Lc0's
   folder, start the app.
2. *Continue* that game.
   - **Expected**: "Continue the game?": "Lc0 … isn't there any more. Continue the game against Stockfish …?".
     *Cancel*: nothing happens. *Continue*: the game goes on, the robot's card says "Lc0 …, then Stockfish …".
3. Leave; its card in *Games* names both engines; *Export PGN*: the robot's tag names both, without an Elo.
4. Rename the folder back: a new Continue of another Lc0 game asks nothing.

Result: OK (live run, 2026-12-23): Lc0's folder renamed: "Lc0 v0.32.1 isn't there any more. Continue the game against
…?"; Continue: "Lc0 v0.32.1, then …" on the card, in the kept game and in the PGN's robot tag, no Elo. Folder back:
another Lc0 game continued without a question.

## 10. Look in a folder (step 4)

1. Remove Lc0 from the list if it is there (*Manage…* → **Remove**). Put Lc0's folder inside another one, e.g.
   `D:\Tools\lc0-v0.32.1-windows-cpu-dnnl\lc0.exe`.
2. *Manage…* → **Look in a folder…**, pick `D:\Tools`.
   - **Expected**: a ring and "Checking lc0.exe…" for a moment, then under **Found**: "Lc0 v0.32.1" (its path on
     hover), what it can do; the line below the buttons: "Found 1 engine." Nothing was added to the list yet.
3. Its **Add**. **Expected**: "Checking …" while the full check runs (a few seconds), then "Lc0 v0.32.1 was added.";
   it is in the list (Checked), gone from Found; Stockfish is still the default.
4. **Look in a folder…** of `D:\Tools` again. **Expected**: nothing under Found; "No new engine was found in
   D:\Tools; 1 is in the list already."

Result: OK (live run, 2026-12-23; with Lc0's copy already listed, `D:\Tools` looked in): "Found 3 engines." —
Stockfish 19 (`bin\stockfish.exe`), Stockfish 17.1 (`bin\stockfish_17.exe`) and Lc0 v0.32.1 at
`D:\Tools\lc0-…\lc0.exe`, "Chess960 · no strength limit". Its Add: "Lc0 v0.32.1 was added.", off Found, the default
unchanged. Again: "Found 2 engines; 1 is in the list already." With two engines listed and three found, the Lc0
row was below the dialog's list (470 px of 420 shown): it had to be scrolled to (BL-56).

## 11. Find engines on PATH (step 4)

1. With the Stockfish download's folder on `PATH` (start the app after setting it), *Manage…* → **Find engines**.
   - **Expected**: under Found, "Stockfish …" at the long-named file's path (today's start lookup misses that
     name). The bundled one (`engines\stockfish.exe`) isn't offered again. *Add* adds it as in scenario 10.
2. Without any known engine on `PATH` or in the engines folders: "No new engine was found in the engines folders
   or on PATH. Look in a folder, or add an engine by its file."

Result: OK (live run, 2026-12-23): with a folder holding `stockfish-windows-x86-64-avx2.exe` first on `PATH`:
"Found 3 engines." — Stockfish 19 at that long name, and the two in `D:\Tools\bin` (on the owner's `PATH`); the
bundled engine not offered.
