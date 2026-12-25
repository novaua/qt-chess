---
id: BL-53
title: "Download engines"
type: task
status: open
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

Plan: `docs/BL-53-DownloadEnginesPlan.md` (2026-12-25; waits for the owner's answers to Q1-Q6). Found there: Stockfish 19 is one
build for every CPU, and Lc0's zip holds a network, so the first and third points above are gone.
