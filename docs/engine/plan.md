# Engine rewrite plan

> **History (#54):** AutoHotkey was removed on 2026-12-01. The native engine is the only engine. This file describes the AHK engine or the port from it, and is kept as the record of why native behaves as it does. `engine/` no longer exists.

This is the working plan for the native engine. GitHub issues #37-#54 and #70 are the task list. This file is the corrected order and the behaviour rules. When an issue body disagrees with this file, follow this file and update the issue to match.

`engine-native/` is the empty C17 program from #41. It prints `macroui-engine 0` and exits. It is not the resident engine. Phase 0 started at #38.

## Already closed

These are done on `main`. Do not reopen them, and do not port the old behaviour.

| Issue | What it was | Where the fix lives |
|---|---|---|
| #13 | Board lock could stall the UI, and a missed key-down was dropped | Shell board path. Keep "a down may queue, an up waits on the lock". |
| #14 | Hook watchdog only re-raised the keyboard hook | Engine. Keep the mouse re-raise. |
| #17 | A key-up after `hid-busy` could be lost | Firmware retry. Keep it. |
| #26 | Fixed / no-delay recording skipped Random Wait | Editor, `ui/src/recording.ts`. The engine only sees the steps the editor emits. |
| #27 | Scroll direction flipped at 0 notches | Editor. The engine receives `dy`. |
| #34 | Deleted macros left stale Run targets | Editor save checks. The engine no-ops a missing target. |
| #35 | An empty Repeat crashed the editor | Editor. The engine treats a missing `steps` array as empty. |

No open issue in this rewrite is a leftover bug from that list. Block ideas (#15, #18, #22, #28, #29-#33, #36) stay out of scope. The step format must not block them.

## Order

| Phase | Issues | Done when |
|---|---|---|
| 0 Analysis and decisions | #38, #39, #40, #41 | Analysis doc exists, AHK numbers are in from the Windows PC, language is chosen from those numbers, architecture doc and an empty native project build in CI. |
| 1 Spec | #42 | Byte layout, hello handshake, and hex test vectors. No shell code. |
| 2 Core engine | #43-#48, and the harness slice of #49 | Fake-clock harness is in CI before the first block port. Clock, hooks, output, compiler, profile load, and process lifecycle match AHK. |
| 3 Integration | #49 trace corpus, then #50, #70, then #51-#53 | Trace diffs are empty or listed. Shell can switch engines. Native applies start, stop, reload, profile, and output. Performance report is in. |
| 4 Cutover | #54 | Native is the default, then AHK is removed after a tagged release that still has it. |

Phase 0 owns #41 (architecture and an empty project). Phase 1 is #42: `docs/engine/ipc-protocol.md` and `docs/engine/ipc-vectors.txt`. The shell code for that spec is #50. #70 is the native engine applying that spec: `start` arms, `stop` disarms and calls `StopAll`, and triggers start the runner. #70 does not start a macro by id.

The #49 fake-clock harness lands before the first block port in #46. The trace corpus is in. The 244 AHK checks stay on `--self-test`. Neither issue waits for the other to be fully closed.

## Behaviour the port must match

- Play modes: `once`, `repeat` (uses `repeatCount`), `whileHeld`, `toggle`, `onRelease`.
- `advanced` compiles `blocks`. Otherwise the runner uses `steps`. A `tapHold` or `tapSpam` block forces the trigger mode to `whileHeld`.
- `busy` ignores a second press. `enabled` false stops the runner. Macro `releaseStop` is `nextUp` or `finish`.
- `speed` scales waits, with a floor of 0.05.
- `scanWait` ends the runner when the trigger finger is up.
- `run` starts the target as `once` and does not restart it if it is already running. There is no cycle guard. Do not add one during the port.
- `exclusive` calls `StopAll`. `priority` is stored and ignored. Leave it ignored.
- `variables` is stored and ignored. `pressHold` is legacy: the editor rewrites it, the engine still compiles a raw file that contains it.
- `activeId` is already on the state snapshot. Command acks do not echo an id.
- Output mode is the shell `output` message (`software` / `rp2040` / `rp2350`). `profiles/shell.json` currently stores only the close mode.
- Profile path today is `A_ScriptDir\..\profiles\default.json`. The shell will pass `--profile` with the full path. Do not keep the relative default for the new exe. The native process reads that argument and does not create the file.
- Own output is tagged `dwExtraInfo = 0x56454E44`.
- Panic is the Pause key. It calls `StopAll`.
- Command `start` arms. Command `stop` disarms and calls `StopAll`. A trigger edge starts the runner. #70.
- Publish before dropping a finished runner.
- Delay modes (recorded / fixed / no delay) stay in the editor.

## Decisions already made

- No kernel driver. Low-level hooks only.
- Do not raise the process integrity level.
- Both engines share `Local\MacroUI.Engine`. A second process exits if the mutex is held. Do not copy `#SingleInstance Force` (that kills the running engine and releases keys).
- Switching engines is: release keys, quit, wait until the mutex is free, then start the other.
- Hot path uses integer QPC ticks. The rounding rule that replaces AHK `Round` after dividing by `speed` is written in the architecture doc, or listed as an accepted parity diff.
- `WindowListJson` and foreground lookup do not run on the playback thread.
- The native process is Per-Monitor V2 DPI aware.
- `randomWait` is compared as "inside min/max", or the test injects the roll. It is not an exact-interval benchmark.
- Jitter, trigger latency, and board timing are measured on the Windows PC, from a separate process. The board probe is the serial line, not a timer inside AHK. `windows-latest` can build and can run `--self-test`. It is not the jitter report.

## What needs the Windows PC

| Work | PC required |
|---|---|
| #38 analysis doc | No. It is a reading of `engine/MacroEngine.ahk`. |
| #49 first slice: run the existing AHK `--self-test` in CI, and a fake-clock harness | No, once the analysis rules exist. |
| #39 baseline numbers | Done on this PC. `docs/engine/benchmarks.md`. |
| #40 language micro-benchmarks | Done on this PC. `docs/engine/decision-language.md`. C17. |
| #41 architecture and empty project | No. `docs/engine/architecture.md`. CI builds `engine-native/`. |
| #42 protocol spec | No. `docs/engine/ipc-protocol.md`. |
| #53 comparison | Yes, same PC, same harness. |
| #70 Notepad and the board | Yes. Linux CI covers frame decode, the command ring, and trigger edges. |
| Hooks, SendInput, and the board | Yes. Linux CI covers the core with a fake clock. |

## Next step

The in-game freeze on #76 was the play arena. Every start copied its steps into a 256-step arena that was cleared only at process start, so about 50 starts filled it and every later start was refused without a log line. `engine_play_remove_done` now compacts the arena and the mute-id table. Mutes are kept by id. Board reports go through an ordered queue, and echo tokens start at the write. A start needs a down edge, like AHK. A new profile reseeds triggers. A silent keyboard hook is reinstalled after 8 s. A trigger finger is forgotten when focus, output, or the trigger set changes. `profiles/engine.log` has a line for every matched edge, start, stop, and refused start. The full native vs AHK list is in `docs/engine/parity.md`.


The fake-clock harness is in CI. `engine-runner-test` passes `now` and a QPC frequency into the runner and does not call `SendInput`. The tests use frequency 1000, so one tick is one millisecond. Windows CI also runs the AHK `--self-test` from AutoHotkey 2.0.26. That script still calls `timeBeginPeriod`. The native clock does not.

The runner in `engine-native/src/core/runner.c` executes `key`, `mouse`, `move`, `scroll`, `wait`, `randomWait`, the `repeat` step, `goto`, `run`, `holdLoop`, `swapLoop`, `burst`, `ifShort`, `onceHeld`, `edgeHold`, and `scanWait`. Play modes set the top frame. `Advance` does not allocate. Publish still runs before the finished runner is removed, through `engine_output_publish`. `run` starts the catalog entry as `once` and does not restart a live id. There is no cycle guard. `goto` reads the caller's mouse and window snapshot and publishes an absolute point. `holdLoop` and `swapLoop` read the caller's finger snapshot and a mute list. Mute counts pause the named runners and can start a hold whose key is still down when the count hits 0. `swapLoop` waits until `afterMs` on the wall clock, then pushes the same hold frame. `burst` reads that finger snapshot, waits while the trigger is down, and repeats its children until `forMs`. `forMs` is divided by speed. `0` or less runs the children once. `ifShort` reads held time and `cycles`. `underMs` is not divided by speed. `took_short` skips later top-frame steps except `burst` and `ifShort`. `onceHeld` reads that finger snapshot. It runs its children, then waits out `gapMs` on release. `gapMs` is divided by speed. `0` or less does not wait. A hold starts the next pass without another gap. `edgeHold` is `tapHold` and `tapSpam`. It holds the edge key and a different trigger, polls every 5 ms, and repeats a keyboard key that stays down. A watched rising edge releases for `armMs` then `gapMs`. Spam toggles `holdMs` and `restMs`, and a release pops so the next block can run. `armMs` and `gapMs` are divided by speed at the wait. `holdMs` and `restMs` are divided when the frame is built. The 5 ms poll is not. `scanWait` stores `ms` in `a`. A non-empty trigger that the finger snapshot says is up marks the runner done. An empty trigger does not. While that wait is armed, `stopping` or a trigger finger that is up ends the runner. `ms` is divided by speed. `0` still waits 1 ms. `pressHold` expands in `engine_expand_press_hold` and does not get a step number. Child steps are copied through. A non-empty key with no children becomes key down, wait 18, key up. `scanWait` is always appended. `holdMs` defaults to 200, which is not the editor's 80. That finishes the block list in #46. The trace corpus is `engine-native/bench`. `engine-trace` and AHK `--trace` play the same profile and the same script on the fake clock. The diffs are empty.

Profile load is in `engine-native/src/core/profile.c`. `engine-profile-test` compiles a temp file and does not arm `profiles/default.json`. A missing `--profile` file stays missing and becomes the empty document in memory. A corrupt file keeps the last good image and stores `the saved profile could not be read`. `pressHold` expands through `engine_expand_press_hold` and is not a step. `priority` and `variables` are stored and ignored. `swapClicks` is read from the document. `1`, true, `"true"`, and `"1"` turn it on. Software `SendInput` swaps `LButton` and `RButton`. Middle stays. The report image stays logical, and the shell still swaps board bits.

#70 applies `start`, `stop`, `reload`, `profile`, and `output` in `engine-native/src/core/command.c` and `engine-native/src/win/win_entry.c`. `start` arms. `stop` disarms and calls `StopAll`. A held key at the moment of arm does not start until it goes up and comes down again. While armed, playback drains hook events, polls triggers, and advances runners. Software mode calls `SendInput`. A board mode queues the report frame; the IPC thread writes it. `reload` re-reads `--profile` on the IPC thread. Failure keeps the last image and sends `error` `profile-read` before the command ack. A `profile` object publishes an image. A non-object applies nothing and still acks. Playback adopts the image on a later tick. State frames carry running rows, held names, the active config, the foreground exe, and the window list. The once-lock pass list is applied when a lock is armed: that trigger is not swallowed, and a done lock does not start the macro again. `pauseWatch` `"once"` does not arm a lock, so the list stays empty and the key stays swallowed. `"block"` still mutes. The trace corpus does not play this poll.

The report image and the shell `K` / `M` lines stay #45. Playback calls `SendInput` for software output and to release keys on exit. A board exit queues the ups and does not call `SendInput`. On Windows the process takes `Local\MacroUI.Engine`. `--self-test` prints `macroui-engine 0` and returns before the mutex. The language stays C17. MMCSS stays off. `timeBeginPeriod` stays off. Playback priority is the table in `docs/engine/architecture.md`. The hooks stay `engine-native/src/core/hook.c` and `engine-native/src/win/hook_win.c`.
