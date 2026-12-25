# BL-53 Download engines: the plan

Status: **approved by the owner** (2026-12-25), Q1-Q6 as proposed. Ticket: `.tasks/open/BL-53-download-engines.md`. Comes
from `docs/BL-06-EnginesPlan.md` (point 8). Checked against `develop` at `6d4309b` and the real files on 2026-12-25.

## Goal

Settings → Computer → Manage… can fetch, with one click each: **Stockfish** (when there is none, or a newer one is
out), **Lc0**, and the three **Maia networks** of the characters. Today a player who skipped Stockfish in the
installer is told to reinstall, and one who wants Maia has to find four files on GitHub.

**Not in this plan:** other engines, stronger Lc0 networks, dev builds, the engines' options (BL-55), Android.

## What has changed since the ticket was written

The ticket calls this "not small" for four reasons. Two are gone (downloaded, unzipped and run on this PC):

| The ticket's worry | Now |
|---|---|
| The build has to suit the CPU | Stockfish 19 (2026-09-05) has **one** Windows x64 build, "universal", which finds the CPU's features itself. The installer takes it already |
| Lc0's network is a separate 40-100+ MB | The Lc0 zips for the CPU and for DirectML **hold a network** (`791556.pb.gz`, 18 MB); it plays as unpacked |
| Unzipping without a Qt API | Windows' own `System32\tar.exe` (bsdtar) unpacks all three zips, into a folder with Cyrillic letters too. A cut or a broken file gives exit code 1. The first `tar` on `PATH` may be another one (Git's GNU tar can't read zip): it is called by its full path |
| The licences | Stockfish, Lc0 and the Maia repository: GPL-3.0. The zips hold the licence text |

| Download | Size | SHA-256 from |
|---|---|---|
| Stockfish 19, `stockfish-windows-x86-64-universal.zip` | 81 MB (105 unpacked) | GitHub's API (`digest`) |
| Lc0 0.32.1, `…-windows-cpu-dnnl.zip` | 24 MB (41 unpacked) | GitHub's API |
| Maia 1100, 1500, 1900 (`CSSLab/maia-chess`, release v1.0) | 1.3 MB each | ours: GitHub has none for files this old |

**Lc0, CPU or graphics card.** One second from the start position here: 93 nodes with the CPU build, 2767 with the
DirectML one. But the DirectML zip comes without `DirectML.dll`: its `install.cmd` fetches a newer one than Windows' from
NuGet, a second source under Microsoft's licence. The CUDA builds are 250-580 MB and for NVIDIA only. Maia plays
with one node a move, so the CPU build is all the characters need.

**The CPU build needs `VCOMP140.DLL`** (and the C++ runtime). They are in the VC++ runtime that our installer
installs; TSK-02's open check, a PC without it, covers Lc0 too. Without it the engine's check fails and says so.

**Lc0 can't read a folder's name outside the system's code page** (found in step 1): it then misses the network beside it
("requires a network file"). `UciConnector` names it the file; before, an Lc0 added by hand from such a folder failed too.

## The player's view

The Engines dialog gets a **Download** part under the list. A row is there only while it has something to offer:

- **Stockfish** · "Version 19 · 81 MB" · **Download**, or **Update** when the one in use is older.
- **Lc0** · "A neural-network engine; the Maia characters need it · 24 MB" · **Download**
- Under an Lc0 in the list, in place of today's hint naming the files: **Get the Maia networks** (4 MB, all three).

A click asks once: what, from where (`github.com/official-stockfish/Stockfish`), how big, "Free software under the GNU
GPL 3" with a link to its text and source; **Download** | **Cancel**. Then the row shows a progress bar with "34 of
81 MB" and Cancel, "Unpacking…", "Checking…" and at last the engine in the list. A failure says what failed and
offers Try again. Closing the dialog doesn't stop a download; quitting the app does.

"No engine found" in Settings gets a **Download Stockfish** button in place of the advice to reinstall.

**Nothing goes to GitHub by itself:** the newest version is asked for when the dialog is opened, never at the app's
start. Offline, the rows say "Couldn't reach GitHub" with Try again; the rest of the dialog works as before.

## Design

### Where the files go

`<data>\engines\<name>-<version>\` (`stockfish-19`, `lc0-0.32.1`), the networks in `<data>\engines\networks\`. Not beside
the app: that is Program Files, which the app may not write to. The version is in the folder's name because a running
exe can't be replaced: an update is unpacked beside the old one, and the old folder goes once nothing uses it (at
the next start at the latest).

Download, unpacking and the check happen in `<data>\engines\.partial\`; the folder is moved to its place only after all
three passed, so half an engine is never found by Find engines. What a crash left there is deleted at the next start.

### Which engine it becomes

- **Stockfish becomes the app's own one** (row 0, "bundled"), before `engines\stockfish.exe` and `PATH`. So the levels,
  the five characters and the **rating** use it, as they do the installer's, which is the same file from the same place.
  It is not a second Stockfish in the list, whose games would be unrated. If it fails to answer, the next candidate
  plays, as today. `CHESS_ENGINE_PATH` still wins over all.
- **Lc0 joins the list** like an engine added by hand, origin `downloaded`, after the full check. It isn't made the
  default.
- **The Maia networks** are added to that Lc0 with `addNetwork`, each played a move with.

### Remove

Today's invariant: the app never deletes an engine's file. It gets one exception: **a folder that the app itself
downloaded** (origin `downloaded` and inside `<data>\engines\`) is deleted by Remove, whose tooltip then says "Deletes the
download (41 MB)". Files the player added stay untouched, as before.

### Classes (ChessGui, C++: network, files and processes; the rows are QML)

- `EngineCatalog`: what can be downloaded. A resource, `downloads.json`: id, GitHub repository, the tag's and the
  asset's pattern, licence, texts; for Maia the fixed URLs with our SHA-256. It asks GitHub's `releases/latest`,
  and an answer without a matching asset or digest is "no download found", with a link to the engine's own page
  (Stockfish renamed its files in 19, so this will happen again).
- `FileDownload`: one file by `QNetworkAccessManager` to disk, never whole in memory: HTTPS only, redirects included;
  progress, cancel, no answer for 30 s is a failure; SHA-256 while it arrives; free space checked first.
- `EngineInstaller`: the steps download → SHA-256 → unpack (`tar.exe`, a `QProcess`) → `EngineCheck` → move into place, one
  job at a time, all async; tells `EngineList`.
- `EngineList`: the origin `downloaded`, the app's own Stockfish from `<data>`, Remove.
- `UciConnector::EngineCandidates()` is Qt Core only and doesn't know `<data>`: it gets `SetOwnEngine(path)`, set by
  `EngineList`, as a first candidate. The robot and the analysis both go through it already.

### New invariants

- No file is unpacked or run before its SHA-256 matched.
- A download starts only on the player's click.
- The app deletes only folders that it downloaded.

What the SHA-256 is worth: it comes from GitHub, like the file, so it catches a broken or swapped transfer, not a
break-in at the engine's own repository. The installer has the same limit, except that its values are fixed when the
release is built.

## Steps (one PR each)

1. **The machinery, no UI:** `EngineCatalog`, `FileDownload`, `EngineInstaller`, with their tests.
2. **Stockfish:** the app's own engine from `<data>`, Download and Update, the button in Settings.
3. **Lc0 and Maia:** the list's `downloaded` origin, Remove, the networks. Then the hand tests.

## Tests

- **No test asks GitHub.** `ChessQtTests` runs a small local HTTP server with a zip made from FakeUci (HTTP to 127.0.0.1
  is allowed only through a test hook): a good download; a wrong SHA-256, a cut file, a 404, a rate limit (403), a
  redirect to HTTP, no answer, cancel at each step: nothing is left behind and nothing ran; a folder with non-ASCII
  letters; no asset that matches; an update while the old engine runs; Remove never touching an added engine's file.
- **UI tests:** Download → confirm → progress → in the list; cancel; failed and Try again; offline; no engine → Download
  Stockfish → a game starts, rated.
- **Screenshots:** the dialog with the Download rows, one in progress, the question.
- **Hand tests** (`docs/BL-53-ManualTests.md`): the real three from GitHub; an update from an older Stockfish; a slow
  connection; an antivirus's reaction; a Maia game from nothing but clicks.

## Decided (the owner, 2026-12-25): Q1-Q6 as proposed

- **Q1 Is the downloaded Stockfish the app's own, rated one?** *Proposed: yes. A newer version plays the levels a little
  differently, but the installer changes versions in the same way.*
- **Q2 Newest version, or one fixed in the app?** Newest: updates come without a new Chess++, but a version nobody
  tried with it can arrive. *Proposed: newest stable; the engine's check runs before it is used, and the old one stays
  until it passed.*
- **Q3 Lc0 for the CPU only?** *Proposed: yes; the graphics card builds as a ticket of their own, if ever. Whoever wants
  one can add it by hand, as today.*
- **Q4 May opening the Engines dialog ask GitHub for the newest version,** or only a "Check for updates" button?
  *Proposed: opening the dialog; it sends nothing about the player beyond what any request does.*
- **Q5 Does Remove delete what the app downloaded?** *Proposed: yes, only that.*
- **Q6 Before or after the first release (BL-41)?** The ticket's priority is low. *Proposed: steps 1 and 2 before it, as
  they mend "no engine found"; step 3 whenever there is time.*
