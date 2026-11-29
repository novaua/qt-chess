---
id: BL-41
title: "The first public release (MVP)"
type: task
status: open
priority: high
---

# BL-41 The first public release (MVP)

The owner (2026-11-29): an MVP spec, "log in, and play a rated game of chess smoothly without needing a
browser". Checked against the app in [`docs/MVP-ReleasePlan.md`](../../docs/MVP-ReleasePlan.md): almost all of
it is there. This ticket is the release itself and lists what blocks it.

**Blocks the release:**

- [ ] LI-20: the rating change on a rated Lichess game's result card.
- [ ] BL-42: the hand-test pass. Every failure gets its own bug ticket, listed here.
- [ ] TSK-02: the VC++ runtime installed on a PC without it (part of BL-42's clean-PC session).
- [ ] README: the signing scope's binaries (`ChessGui.exe`, `OnlineCore.dll`, `online\LichessOnline.dll`, not
      `LiChessConnector.dll`); the feature list (quick pairing, analysis, Chess960, challenges); Privacy still true.
- [ ] Signing: the SignPath Foundation certificate active for `v*` tags, or the self-signed note kept.
- [ ] The version: v0.2.0 (the plan's §6), in the app, the installer and `docs/release-notes/v0.2.0.md`.
- [ ] The release build's installer: `installer\Test-Installer.ps1` passes, then the tag.

**The owner's decisions** (the plan's §6): release before LI-18 step 5, and the version, wait until the owner
says it is time to prepare the release (2026-11-29); don't ask before. Right-click arrows: likely after the
release, once the owner has looked at lichess.org's. BL-07 and BL-04 (without touch): closed 2026-11-29.
