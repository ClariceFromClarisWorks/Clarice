# Medium-exposure follow-up

Private System 6 Snow tests on `codex/terminal-phase2-20261127`. The before
product is `3436fd4` (same runtime as Phase 2 `7e75b4e`). Use the same new
`guest.inc` on both sides. No TE32K implementation source is needed or copied.
The final runtime correction is `ad1fb0f`. The report and exact identities live
in `outputs/terminal-exposure`.

## Builds and media

Reuse the pinned Retro68 build wrapper and existing 1979 updater resources as
described in `tests/terminal-phase2/README.md`. Build in isolated worktrees, or
save and restore `src/app.c` and `src/direct-view.inc` around the before build
with an exception-safe `finally` block. Only those two product files differ.
Do not substitute the current source while another build is running.

```sh
sh tests/terminal-phase2/build.sh exposure-before -DCLARICE_TE32K_BENCH=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_EXPOSURE_BENCH=ON
sh tests/terminal-phase2/build.sh exposure-accepted -DCLARICE_TE32K_BENCH=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_EXPOSURE_BENCH=ON
sh tests/terminal-phase2/build.sh exposure-accepted-main -DCLARICE_TE32K_BENCH=ON
sh tests/terminal-phase2/build.sh exposure-accepted-events -DCLARICE_USABILITY_DIAGNOSTICS=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_PHASE2_PROFILE=ON
sh tests/terminal-phase2/build.sh exposure-accepted-normal
```

Set `P2_BOOT_IMAGE`, `P2_ROM` and `P2_SNOW` to the recorded comparison seed,
ROM and frontend. All media are private copies; the preparation tool refuses
existing labels and writable mounted images.

```sh
export P2_EVIDENCE_ROOT=outputs/terminal-exposure/evidence
export P2_TIMEOUT_SECONDS=2400
python3 tests/terminal-phase2/media.py prepare medium-before exposure-before
P2_RESULTS_ONLY=1 python3 tests/terminal-phase2/bench.py medium-before
python3 tests/terminal-phase2/media.py prepare medium-accepted exposure-accepted
P2_RESULTS_ONLY=1 python3 tests/terminal-phase2/bench.py medium-accepted
python3 tests/terminal-phase2/media.py prepare medium-accepted-main exposure-accepted-main
python3 tests/terminal-phase2/bench.py medium-accepted-main
```

Repeat the existing Phase 2 event and ordinary application acceptance with
`exposure-accepted-events` and `exposure-accepted-normal`, using the gesture seed and
`P2_SNOW_CONTROLS`. Labels are `medium-accepted-events`,
`medium-accepted-normal-multi`, and `medium-accepted-normal-single`. The unchanged
event/normal drivers write beneath `outputs/terminal-phase2/evidence`; copy
those three result directories to this follow-up's evidence directory.

## What is measured

The focused matrix has 24 cases, three reset trials each, six operations per
trial (12 for the original quarter-window covering-window case). Every operation
checks the complete text viewport against a **native full redraw with staging
disabled**, checks the retained model, and tests the protected pixel in the
disconnected-damage case. The complete timed operation is `update_window`,
including native Begin/EndUpdate, layout, painting and control maintenance.
Damage generation, model hashing, the oracle and logging are outside timing.

Tiny and large damage, sparse/blank rows, dark mode, narrow rectangles, missing
or purged staging/planes, invalid glyphs, selection, native extended characters,
editable input, another font, disconnected regions, pending model changes and
a real covering window are exercised. A fully visible foreground viewport is
required before each trial. Cache-drop cases drop before **every** operation.

All clocks are guest ticks. `stage` and `native_rows` count frames and rows;
`compose`, `present`, and `native_glyph` are sampled **ticks**, not call counts.
Counters are diagnostic and can overlap with the complete-operation clock.
The source allocation order is NewHandle, SetHandleSize, DisposeHandle, NewPtr,
DisposePtr, NewRgn, DisposeRgn. Toolbox-internal allocations are not counted.
Heap checkpoints are between operations, not transient system-heap peaks.

The matched 14-case run has diagnostics disabled and compares against the
already accepted Phase 2 candidate. It checks that small updates, pages, dense
and batched output retain their behavior. Host checks cover correctness,
geometry, viewport and selection. The event and ordinary builds check Finder
activation, command cancellation/recovery, memory cleanup, and single Finder.

```sh
python3 tests/terminal-exposure/analyze.py
```

This rejects incomplete logs and pixel/model/protected-region failures before
writing the measured tables. Host capture latency is never a rendering result.
No production integration, publication, or physical hardware use is authorized.
