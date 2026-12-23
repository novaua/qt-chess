---
id: BL-59
title: "A crash when the app closes while an engine handshake runs"
type: bug
status: done
priority: medium
---

# BL-59 A crash when the app closes while an engine handshake runs

Found while working on BL-56/BL-57 (2026-12-23): a UI test run whose window failed to load (a broken QML file)
crashed on the way out, an access violation:

```
EngineList::rowChanged ← EngineList::setState ← EngineList::probeBundledNext's lambda
  ← EngineCheck::handshake's lambdas ← QProcess::readyReadStandardOutput
  ← QWindowsPipeReader::consumePendingAndEmit ← QProcess::~QProcess
  ← QObjectPrivate::deleteChildren ← ~QObject ← EngineList's deleting destructor ← main
```

- Cause: `EngineCheck::handshake(context, …)` (`ChessGui/ChessGui/enginecheck.cpp`) makes its `QProcess` a child
  of `context` (the `EngineList`), and its connections use the process as their context. When the `EngineList` is
  deleted while a handshake runs, `~QObject` deletes the process; `~QProcess` reads the pipe's pending output and
  emits `readyReadStandardOutput`, so the handshake's `done` callback runs `EngineList::setState` on a list
  that is already half destroyed (`EngineList` has no destructor of its own).
- When: the app is closed during the bundled engine's probe at start (its first second or so), or during a
  Find engines (each found file gets a handshake). The full check of Add / Check again may need a look too
  (`EngineCheck::run` on a worker).
- How to see it: quit the app (or end a UI test file) right after the start, while the bundled probe runs; or
  close the window while the Engines dialog says "Checking <file>…" during a find.
- Fix idea: `~EngineList` that bumps the requests and disconnects or kills its probes first; or the handshake
  checks a `QPointer` to the context before calling `done`.

## Resolution

### 2026-12-23 — fixed (branch: bugs/engineHandshakeCrash_231226)

- Cause: as above. `~QObject` deletes the context's children after its own members are gone; `~QProcess`
  reads the pipe's pending output and emits `readyReadStandardOutput`, so the handshake's `done` ran on the
  half-destroyed `EngineList`.
- Fix: `EngineCheck::handshake` keeps a `QPointer` to its context (null from the start of `~QObject`); its
  output slot and `finish` do nothing once it is null, so `done` is never called from inside the context's
  destructor. The full check (`EngineCheck::start`) and `EngineSearch` were looked at: their lambdas have
  their own object as context and their destructors wait for the thread, so they had no such path.
- Tests: `EngineCheckTest::TheHandshakeIsSilentOnceItsContextGoes` (the context deleted while `uciok` waits
  unread in the pipe; it failed before the fix: `done` was called), `EngineListTest::DeletedDuringTheStartProbe`
  (the list deleted during its start probe). EngineCheck, EngineList and EngineSearch tests: 29 of 29 passed.
- CI: `tst_engines` test 2c (BL-56) failed now and then on GitHub: it read the list's height once, before the
  found rows were laid out, and its open dialog then failed tests 3 and 3b. It waits for the overflow now.
