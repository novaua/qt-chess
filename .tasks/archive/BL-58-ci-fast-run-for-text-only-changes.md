---
id: BL-58
title: "CI: a fast run for text-only changes"
type: task
status: done
priority: medium
---

# BL-58 CI: a fast run for text-only changes

The owner (2026-12-23): detect docs-only changes and make their CI run fast. Every push and PR built the whole
solution and ran ChessTests and the UI tests (`tests.yml`), and every PR into `develop` / `main` also built and signed
the installer (`release.yml`), whatever changed: a ticket or a plan waited for a Windows build.

## Resolution

### 2026-12-23 — done (branch: features/ciFastTextOnly_231226)

- `tests.yml`: a first job `changes` (Ubuntu, seconds) lists the changed files (a PR: base...head; a push: before..after,
  a new or force-pushed branch: what it adds to `origin/develop`). Text only (Markdown anywhere, `docs/`, `.tasks/`,
  `.claude/`): `code=false`, and the build-and-test job is skipped, so the run passes in seconds. Anything else, a tag,
  another event or a diff that can't be worked out: the full run. Its output `code` goes to callers
  (`workflow_call`): `release.yml` builds no installer for a text-only PR; a tag always builds one.
- Checked: the job's script run locally (`bash -eo pipefail`, as GitHub runs it) on real ranges: #318 (docs only) and
  #317's merge into `develop` → text only; #316 (code) → full; a new branch, a force-push, a tag, another event, an
  empty diff → as above. On GitHub: this PR's own run (a workflow change: full), then the next text-only PR.
- Not changed: a PR still starts three runs (`tests.yml` for the push and for the PR, `release.yml`'s call); a text-only
  PR's three are now seconds each.
