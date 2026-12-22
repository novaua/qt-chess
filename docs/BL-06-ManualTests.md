# BL-06 Other chess engines (steps 2–4: choose and check, the engine at the setup, find engines) — Manual Tests

| | |
| :---- | :---- |
| **Date** | 2026-12-22 |
| **Build** | `features/bl06ChooseEngine_221226` (Release); scenarios 7–9: `features/bl06EngineAtSetup_221226`; 10–11: `features/bl06FindEngines_221226` |
| **Plan** | [`BL-06-EnginesPlan.md`](BL-06-EnginesPlan.md) |

The automated tests add copies of FakeUci, the tests' stand-in engine, and play it. Only a real engine shows
that its check passes in a sensible time, that the robot plays it at each level and that the analysis works
with it. Write the result in the last line of each scenario: **OK**, or what happened instead (and the time,
so the app log can be found: *Settings → Advanced → Log files*; this step's lines start `Engines:`, `[Robot]`
and `[Analysis]`).

**You need** Lc0 for the CPU (a release zip from GitHub, unpacked to a folder of its own, with its network
file beside `lc0.exe`), a USB stick for scenario 5, and for scenario 11 an official Stockfish download
(`stockfish-windows-x86-64-avx2.exe`, the long name) in a folder on `PATH`.

Already checked by the screenshot scenes, no need to look again: the dialog's layout (`engines`,
`engines-failed`, `engines-find`) and the Settings row (`settings`).

## 1. Add Lc0 by its path

1. *Settings → Computer → Change…*. The list has **Stockfish … (bundled)**, "In use".
2. **Add engine…**, pick `lc0.exe`.
   - **Expected**: "Checking …\lc0.exe…" with a spinner, then "Lc0 v… was added." in green. Its row says
     "Checked", its path, and "strength limit" is **not** among what it can do. The check takes at most
     about 15 s (Lc0 loads its network first).
3. Click Lc0's round button.
   - **Expected**: Lc0 "In use", Stockfish "Checked". Done: the Computer row names Lc0 and its path. *About*
     says "The robot now plays Lc0 … by …, which you added."

Result:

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

Result:

## 3. An analysis by Lc0 at Fast

1. *Settings → Computer → Analysis depth*: **Fast**. Open a finished game, **Analyse**.
   - **Expected**: done in about 1 s a position; the accuracy and the marks look sensible. The log's
     `[Analysis]` line names Lc0.

Result: OK (2026-12-23): with Lc0 as the default, the analysis worked and looked right (the depth wasn't noted).

## 4. The engine's folder renamed while the app is closed

1. Close the app. Rename Lc0's folder (`lc0` → `lc0-old`). Start the app.
   - **Expected**: soon after the window opens, a caution message: "Lc0 … wasn't found at …; the robot plays
     Stockfish …". A robot game plays Stockfish (rated again).
   - *Change…*: Lc0 "Missing" in red, its round button still set (the choice stays), Stockfish "In use".
2. Close the app, rename the folder back, start it again.
   - **Expected**: no message; the robot plays Lc0 again.

Result:

## 5. A USB stick unplugged

1. Copy Lc0's folder to a USB stick, add that `lc0.exe` (*Add engine…*) and choose it.
2. Close the app, unplug the stick, start the app.
   - **Expected**: as scenario 4: the message, Stockfish plays, Lc0 "Missing".
3. *Change…* → Lc0's **Remove**. **Expected**: gone from the list, Stockfish chosen; the files on the stick
   untouched.

Result:

## 6. A changed file

1. With Lc0 chosen, close the app and replace `lc0.exe` by another build (or any other `.exe`). Start the app.
   - **Expected**: the chosen engine is checked again at start ("Checking…" in *Change…*). Another Lc0 passes
     and is used; a program that isn't an engine fails ("…didn't pass its check (…); the robot plays
     Stockfish …").

Result:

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

Result:

## 8. Play from here keeps the game's engine (step 3)

1. Open a finished game against Lc0 (*Games* → Open), step back a few moves, **Play from here → vs computer…**.
   - **Expected**: the box shows Lc0. Start: the robot is Lc0.

Result:

## 9. Continue without the game's engine (step 3)

1. Start a game against Lc0, play a few moves, go Home (the game is kept unfinished). Close the app, rename Lc0's
   folder, start the app.
2. *Continue* that game.
   - **Expected**: "Continue the game?": "Lc0 … isn't there any more. Continue the game against Stockfish …?".
     *Cancel*: nothing happens. *Continue*: the game goes on, the robot's card says "Lc0 …, then Stockfish …".
3. Leave; its card in *Games* names both engines; *Export PGN*: the robot's tag names both, without an Elo.
4. Rename the folder back: a new Continue of another Lc0 game asks nothing.

Result:

## 10. Look in a folder (step 4)

1. Remove Lc0 from the list if it is there (*Change…* → **Remove**). Put Lc0's folder inside another one, e.g.
   `D:\Tools\lc0-v0.32.1-windows-cpu-dnnl\lc0.exe`.
2. *Change…* → **Look in a folder…**, pick `D:\Tools`.
   - **Expected**: a ring and "Checking lc0.exe…" for a moment, then under **Found**: "Lc0 v0.32.1", its path,
     what it can do; the line beside the buttons: "Found 1 engine." Nothing was added to the list yet.
3. Its **Add**. **Expected**: "Checking …" while the full check runs (a few seconds), then "Lc0 v0.32.1 was added.";
   it is in the list (Checked), gone from Found; Stockfish is still the default.
4. **Look in a folder…** of `D:\Tools` again. **Expected**: nothing under Found; "No new engine was found in
   D:\Tools; 1 is in the list already."

Result:

## 11. Find engines on PATH (step 4)

1. With the Stockfish download's folder on `PATH` (start the app after setting it), *Change…* → **Find engines**.
   - **Expected**: under Found, "Stockfish …" at the long-named file's path (today's start lookup misses that
     name). The bundled one (`engines\stockfish.exe`) isn't offered again. *Add* adds it as in scenario 10.
2. Without any known engine on `PATH` or in the engines folders: "No new engine was found in the engines folders
   or on PATH. Look in a folder, or add an engine by its file."

Result:
