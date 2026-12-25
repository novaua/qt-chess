---
id: BL-53
title: "Download engines"
type: task
status: in_progress
priority: low
---

# BL-53 Download engines

Download known open-source engines from inside the app into `<data>\engines\<name>\`: Stockfish's update first,
then Lc0 with a network. A downloaded engine joins BL-06's list and gets its check.

Not small:
- the build has to suit the CPU: Stockfish's `avx2`, `bmi2`, `avx512`, `vnni`; Lc0's CPU, CUDA or DirectML. The
  installer's `Resolve-Stockfish.ps1` / `Prepare-Stockfish.ps1` do part of this, in PowerShell;
- unzipping: Qt has no public zip API (Windows 10+ has `tar.exe`); a SHA-256 check per download, as the installer
  does;
- Lc0's network is a separate download of 40–100+ MB, and which one to pick is a choice;
- each engine's licence (GPL) is shown before the download.

Needs BL-06. Context: `docs/BL-06-EnginesPlan.md` (point 8).

Plan: `docs/BL-53-DownloadEnginesPlan.md` (approved 2026-12-25, Q1-Q6 as proposed). Found there: Stockfish 19 is one
build for every CPU, and Lc0's zip holds a network, so the first and third points above are gone.

## Resolution

### 2026-12-25 — step 1: the machinery, no UI (branch: features/engineDownloads_251226)

- Done: `EngineCatalog` (`downloads.json`; GitHub's newest release), `FileDownload` (HTTPS only, size and SHA-256),
  `EngineInstaller` (download, unpack, check, move into `<data>\engines\`). Nothing in the app uses them yet.
- Fixed on the way: Lc0 found neither its own network nor an added one when its folder has letters outside the system's
  code page (on a drive without short names for the added one): `UciConnector::NameOwnNetwork`, `PathForEngine`.
- Checked: ChessQtTests 559 of 559 (Debug); `RealDownloads` with the real Stockfish 19, Lc0 0.32.1 and the three Maia
  networks from GitHub, into a folder named with Cyrillic and French letters; the engines' UI tests (Release).
- Code review (medium, with BL-64 PR 7), three findings, fixed: a network downloaded again replaces the old file in one step;
  an Lc0 that hangs at its start is told as before; the last move of a long game stays in sight when the result's card
  comes above the list (BL-64 PR 7; `tst_twoPlayers` test 9).
- Left: step 2 (Stockfish: the app's own engine from `<data>`, Download and Update, `cleanUp()` at the start, old
  versions deleted), step 3 (Lc0 and Maia in the list, Remove, the hand tests).

### 2026-12-25 — step 2: Stockfish (branch: features/engineDownloadsStockfish_251226)

- Done: `EngineDownloads` and the Engines dialog's Download / Update row (question, progress, Cancel, Try again), Settings'
  Download Stockfish without an engine. The downloaded one is the app's own, rated engine (`engines.json`'s `own`); the version it
  replaces is deleted, at the next start when it still runs. A download that ends with the dialog closed is told in the window.
- Decided on the way: a Stockfish whose version can't be read (a dev build) gets no Update; when the installer brings a newer
  Stockfish than the downloaded one, the downloaded one still plays and Update is offered.
- Checked: ChessQtTests 563 of 563 and ChessTests 180 of 180 (Debug), every UI test file (Release; the new
  `tst_engineDownload`, two runs), the scenes `engines-download`, `-ask`, `engines-downloading`. Not with the real GitHub in the app.
- Left: step 3 (Lc0 and Maia in the list, Remove, the hand tests).

### 2026-12-25 — step 3: Lc0 and the Maia networks (branch: features/engineDownloadsLc0Maia_251226)

- Done: Lc0's Download and Update in the Engines dialog; it joins the list (origin `downloaded`), not made the default. "Get the
  Maia networks" under any engine that takes networks and lacks one of the three. Remove deletes what the app downloaded, engine
  or network, and only that. The hand tests: `docs/BL-53-ManualTests.md`.
- Decided on the way: an Lc0 added by hand gets no Update (its file is the player's); a failed or cancelled job keeps the networks
  that came; a download that a game or an analysis of this run was given is deleted at the next start; a kept game goes on with the
  app's Lc0 after its update, though the version in its name differs.
- Checked: ChessQtTests 566 of 566 and ChessTests 180 of 180 (Debug), every UI test file (Release; the new `tst_lc0Download`, two
  runs), the scenes `engines-networks` and `engines-download` (also 640x560); `RealDownloads` with the real Lc0 0.32.1 and networks.
- Code review (medium, steps 2 and 3): eight findings, fixed: the kept game after an update, an old folder or a network deleted
  under a game that hadn't started its engine, Remove's tooltip on one's own Lc0, a removed engine that its update brought back,
  the question that changed while open, an old failure that stayed, an older check over a new network.
- Left: the owner's hand tests, then it is closed.
