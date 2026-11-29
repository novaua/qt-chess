# The first public release (MVP): plan

The owner's MVP spec and 12-month roadmap (2026-11-29: "a lightweight, zero-latency live gameplay loop: OAuth
login, a high-FPS QML board with premoves, rapid/blitz matchmaking"), checked against `develop` at `32ccd86`.
Ticket: [BL-41](../.tasks/open/BL-41-first-public-release-mvp.md).

**In short:** the app already has almost all of the MVP. The release waits for two things: **hand tests** on
features that are coded but not yet checked by hand (BL-42), and one small missing feature, **the rating change
on a Lichess game's result card** (LI-20). Then the README, signing and the installer (BL-41).

## 1. The MVP spec against the app

| MVP item | Today | Ticket |
|---|---|---|
| OAuth2 PKCE in the system browser, local callback | done | `LichessAuth` (BL-08) |
| Secure token storage (spec: Windows Credential Manager) | done another way: encrypted for the Windows user (DPAPI), bound to its server's address, never in QML or an export | TSK-12, LI-18 step 4 |
| NDJSON streaming of the Board API | done, with reconnect after 20 s of silence | `OnlineStream`; LI-06 (hand check left) |
| Scene-graph board, drag and drop, click to move | done; touch not checked | BL-04 (only E.14 touch left) |
| Legal moves checked in C++ | done | `ChessCore` |
| Sounds: move, capture, check, game end | done, after the board settles | `GameSounds`, BL-34, BL-40 |
| One premove | coded, vs the robot and on Lichess | LI-05 (hand check left) |
| Right-click arrows and circles | **not there**; right click cancels a premove | taken out (§2) |
| Quick pairing: Bullet, Blitz, Rapid, Classical | coded; Bullet and Blitz greyed (the Board API refuses them) | LI-09 (hand tests 1, 3–9 left) |
| Game view: move list, captured pieces, clocks | done | LI-02 (hand tests left), BL-13 |
| Resign, draw offer, takeback, abort | done, with failures told | LI-03, LI-13 |
| Result card: winner, Rematch, New opponent | coded | LI-16 (hand tests left), TSK-04 |
| Result card: **rating change** | **not there** for Lichess games (only the local robot rating) | **LI-20** |

Beyond the MVP, also done: Stockfish robot with levels, games library, local profiles, Lichess challenges
(to a friend, incoming as notifications), rejoining unfinished games, game analysis with an eval bar and the
judged moves' arrows, Chess960 locally and on Lichess, taskbar flash on a challenge, installer with Stockfish
download, signed CI builds, Fluent UI with System/Light/Dark.

## 2. Taken out of the MVP

| Item | Why |
|---|---|
| Windows Credential Manager | The token is already encrypted for the Windows user (DPAPI) and bound to its server's address. Credential Manager adds nothing for a single-user desktop app. |
| "Low-latency audio buffers" | Sounds play when the board settles, on purpose (≥ 1 s after a page opens), so buffer latency isn't the limit. |
| Bullet and Blitz quick pairing on Lichess | The Board API refuses them for normal accounts (Blitz only in a direct challenge, which the app allows). Bullet and Blitz come with rookrelay (LI-18 step 5), not Lichess. |
| Right-click arrows and circles | Not needed to play a game. Right click already cancels a premove. Lichess does both (right click cancels, right drag draws), so it can come later without a conflict. No ticket yet. |
| "120 Hz+" as a goal | That's a quality, not a feature. It is covered by BL-11, BL-14 and LI-06; their hand checks are in BL-42. |

## 3. What blocks the release

1. **LI-20:** the rating change on a rated Lichess game's result card (small, C++ and QML).
2. **BL-42:** one pass of the open hand tests (§4), sorted into sessions by what they need: the app alone, one
   Lichess account, two Lichess accounts, a clean PC. A failed test becomes a bug ticket, which then blocks
   the release too.
3. **BL-41's own list:** the version (v0.2.0), release notes, the README (signing scope still names
   `LiChessConnector.dll`, now `OnlineCore.dll` + `online\LichessOnline.dll`; Privacy and the feature list),
   the SignPath certificate active (or the self-signed note kept), TSK-02 (VC++ runtime on a clean PC), the
   installer's smoke test on the release build.

## 4. Our open tickets: in or after the release

**Coded, closed by BL-42's hand tests:** LI-05, LI-06, LI-09, LI-16, LI-02, LI-01A (Lichess part), BL-10,
BL-13, BL-14 (rows 8–9 and steps 3–5), BL-16, BL-17, BL-18, BL-02 (manual checks), TSK-04, TSK-02, and LI-18
steps 2–4 on Lichess (one account per server on the Profile page).

**After the release (none of them blocks it):**

| Ticket | Note |
|---|---|
| LI-18 steps 5–6 (rookrelay) | Only helps public users once a rookrelay server is hosted publicly. Before that, it adds a server switch nobody can use. See §6. |
| LI-08 chat | The roadmap's "Social" step. |
| LI-15 recent Lichess games | The roadmap's "Profile & History" step. |
| LI-01B Crazyhouse, CE-01 rules | The roadmap's "Variants" step. |
| BL-06 engine selection, BL-22 broadcast, TSK-13 | Not in the roadmap. |
| BL-12 smaller deployment | Frozen by the owner. |
| LI-19, BL-30, BL-28 | Low; any time. |

## 5. The 12-month roadmap against the app

| Roadmap step | Already there | Left / ticket |
|---|---|---|
| v0.2 Polish: premoves, themes, sound packs, taskbar flash | one premove; app themes; taskbar flash on a challenge | several premoves, board and piece sets, sound packs: no tickets |
| v0.3 Stockfish analysis | **mostly done**: Stockfish via the installer, eval bar, best-move arrows, ?!/?/?? marks, Lichess games analysed (LI-14) | — |
| v0.4 Puzzles | — | no tickets |
| v0.5 Profile & history | profiles, games library, PGN; local robot rating | LI-15; rating charts: no ticket |
| v0.6 Social & challenges | challenges with a custom clock, rated/casual, incoming as notifications (BL-10) | chat LI-08; friends list: no ticket |
| v0.7 TV & spectating | — | no tickets (BL-22 is our own broadcast, not Lichess TV) |
| v0.8 Opening explorer | — | no tickets |
| v0.9 Arena | — | no tickets |
| v1.0 Windows integration | taskbar flash | tray, toasts, hotkeys: no tickets |
| v1.1 Studies | — | no tickets |
| v1.2 Variants | **Chess960 done** | Crazyhouse LI-01B (CE-01 first); King of the Hill: no ticket |
| v1.3 Accessibility & bots | Reduce animations; the local robot; a Lichess bot can be challenged by name | blindfold, voice: no tickets |

The roadmap's order doesn't fit the app anymore: analysis and Chess960 are already done, and the release comes
before most of the rest. After the release, the next steps would be: chat (LI-08) and recent games (LI-15),
then rookrelay for Bullet and Blitz. Puzzles, TV, the explorer, Arena and Studies get tickets only when the
owner picks them.

Closed on 2026-11-29 by the owner: BL-07 (an umbrella with nothing of its own left) and BL-04 without E.14
(touch, for the Android port).

## 6. To decide (the owner)

Decisions 1 and 2 wait until the owner says it is time to prepare the release; until then the work goes on as
before (LI-20, LI-18 step 5).

1. **Release before LI-18 step 5** (*recommended*): v0.2.0 on Lichess only, then rookrelay. Or finish step 5
   first, if a public rookrelay server will be up at the release.
2. **The version**: v0.2.0 (*recommended*), or v1.0.0 for the first public one.
3. **Right-click arrows and circles** after the release (*recommended*). The owner (2026-11-29): likely yes,
   after looking at how lichess.org's work.
4. ~~Close BL-07, and BL-04 without E.14~~: done (§4).
