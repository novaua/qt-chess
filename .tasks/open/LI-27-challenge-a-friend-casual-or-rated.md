---
id: LI-27
title: "Challenge a friend: choose Casual or Rated"
type: task
status: open
priority: low
---

# LI-27 Challenge a friend: choose Casual or Rated

Found 2026-12-01, in the rookrelay acceptance test (ChessPpServer M2-06, scenario 6), Release build at `ae37e92`.

**What happens:** *Challenge a friend* has no Casual or Rated choice. Its links are always casual (the web site's
accept card said "3+2 Blitz • Casual" for link `VfSYQJNm`). The owner looked for the choice.

**Wanted:** a Casual / Rated choice when the account is signed in and the time control has a clock, sent as
`rated=true` on `POST /api/challenge/open`. Lichess takes `rated` there too; rookrelay takes it for an account
with a clock and refuses it for a guest ("Sign in to play rated.", 403). A guest, and Unlimited, show Casual only.
