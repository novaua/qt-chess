# BL-06 Other chess engines (step 2: choose and check) — Manual Tests

| | |
| :---- | :---- |
| **Date** | 2026-12-22 |
| **Build** | `features/bl06ChooseEngine_221226` (Release) |
| **Plan** | [`BL-06-EnginesPlan.md`](BL-06-EnginesPlan.md) |

The automated tests add copies of FakeUci, the tests' stand-in engine, and play it. Only a real engine shows
that its check passes in a sensible time, that the robot plays it at each level and that the analysis works
with it. Write the result in the last line of each scenario: **OK**, or what happened instead (and the time,
so the app log can be found: *Settings → Advanced → Log files*; this step's lines start `Engines:`, `[Robot]`
and `[Analysis]`).

**You need** Lc0 for the CPU (a release zip from GitHub, unpacked to a folder of its own, with its network
file beside `lc0.exe`), and a USB stick for scenario 5. Step 4 adds *Look in a folder*; it isn't here yet.

Already checked by the screenshot scenes, no need to look again: the dialog's layout (`engines`,
`engines-failed`) and the Settings row (`settings`).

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

Result:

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
