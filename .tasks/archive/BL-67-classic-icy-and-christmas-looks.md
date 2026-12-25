---
id: BL-67
title: "Looks: Classic, Icy and Christmas"
type: task
status: done
priority: high
---

# BL-67 Looks: Classic, Icy and Christmas

A "look" beside light and dark, with the colours the website Viger Chess has. For the joint Christmas release; the season ends
on 14 January. The spec, with every colour and the reasons: [`docs/design/SeasonThemes.md`](../../docs/design/SeasonThemes.md), **T1 and T2**, one PR.

- **Classic is the current scheme, kept as it is** (the owner, 2026-12-25): today's colours, the board and the Windows accent.
- **T1:** `AppSettings.look` (`auto`, `classic`, `icy`, `christmas`; an unknown name counts as `auto`), one table of colours in
  `Theme.qml`, a row "Look" in Settings under "App theme". `auto` shows Classic until BL-68, which also adds "Automatic" to the row.
- **T1, the board:** the best-move arrow changes colour, the arrows get a thin dark outline in the new looks, and the first square
  of the last move takes its factor from a token (section 3).
- **T2:** the Fluent controls' accent follows the look. The direction of today's `Theme.systemAccent` binding in `ChessGame.qml` is
  turned around; the spec names a trap (no `when:` with a restore mode).
- Scenes set the look to `classic`; `Take-Screenshot.ps1 -Look <name>` asks for another. `docs/design/ThemeTokens.md` is updated.

**Done when:** each look can be chosen and survives a restart; Classic is the same as today in every pixel; high contrast wins over
every look; look, light and dark can be changed in any order and Classic comes back to the Windows accent.

**Check:** the spec's section 6. The local baselines are stale: compare Classic with pictures of `develop` taken just before.

Then: BL-68 (Christmas by itself), BL-69 (the ribbon and the snow).

## Resolution

### 2026-12-25 — T1 and T2 (branch: features/looks_251226)

- Done: `AppSettings.look`, `Theme.look` and one table of colours in `Theme.qml`; the row "Look" (Classic, Icy, Christmas) under "App
  theme"; the arrows' outline, the best-move arrow's colour and the first square of the last move as tokens; the Fluent controls'
  accent from `Theme.accent`; `--look` / `Take-Screenshot.ps1 -Look`; `ThemeTokens.md` section 12.
- Found on the way: the spec's binding on `palette.accent` also colours the disabled group, so disabled accent buttons were no longer
  grey. The binding sets the active and the inactive group instead (noted in the spec).
- Checked: every scene in Classic, light and dark, against `develop` taken just before: the same but for rounding (one step of 255 on some
  text pixels, as between two runs of one build), two scenes that vary by themselves (`online-challenge`, `chat-open-ended`) and
  the scenes over Settings, which has the new row. High contrast with Christmas on equals high contrast alone. 14 changes of look, light
  and dark in a real window: the accent right each time, Classic back to Windows'. In both looks, light and dark, by eye: `home`,
  `game`, `check`, `drag`, `select`, `settings`, `online`, `games`, `computer`, `result`; the arrows and the premove too. Every UI test file (Release; the new `tst_looks`).
- Not done: the comparison beside the live website (only with the pictures in the spec). Dialogs keep the Fluent style's neutral
  background in every look: the spec doesn't name them, the owner decides whether they should be tinted.
