---
id: BL-55
title: "UCI options per engine"
type: task
status: open
priority: low
---

# BL-55 UCI options per engine

Let the user set an engine's own UCI options in the Engines dialog (BL-06): `Threads`, `Hash`, `SyzygyPath`, and
Lc0's `WeightsFile` and `Backend`. They are kept per engine in `engines.json` and sent after `uci` each time the
engine starts. BL-06 runs every engine with its defaults (decided, Q6).

Needed for BL-54's characters that use an engine's own options (a Maia network for Lc0, `Contempt`).

Needs BL-06 step 2. Context: `docs/BL-06-EnginesPlan.md` (point 9).
