# Isolated hybrid terminal comparison

Use `codex/terminal-phase2-20261127`, with the existing pinned Retro68 image,
1979 updater resources, verified System 6 Snow seeds and private frontends
recorded in `outputs/terminal-hybrid/provenance.json`. Never operate on a live
HFS image. No physical hardware, main checkout, release or update repository is
part of this harness. Runtime changes remain in `src/app.c`,
`src/direct-view.inc` and `src/prepared-scroll.inc`; the renderer and text storage
are not replaced.

## Baselines and compiler paths

The accepted production run is the `0c61cd6` renderer with the current comparison
harness (`a4a2326`). The starting combined renderer is `298e613`, identical to
the renderer integrated into dev main `f02cbfe`. Their recently completed raw
Snow results are copied with hashes in `reused-evidence.json`; the fixture,
seed, ROM and normal-video runner are identical. Do not substitute hardware
results or earlier differently sized fixtures. TE32K reference results remain
in `outputs/te32k`.

For a fresh Phase 1 build, archive `ef772c6:src` into a private snapshot, use
the current test headers, and mount that snapshot at `/src/src` **inside the
container**. Mount the isolated worktree at `/src` for tests, existing updater
inputs and build outputs. The snapshot mount is read-only. Do not temporarily
replace real worktree sources while another build is running.

An initial snapshot built at `/src/work/hybrid-phase1/src` embedded six longer
mrsh assertion filenames, adding 112 CODE bytes. Its raw observation is retained
under `evidence/hybrid-phase1`, but excluded from final comparisons. The corrected
ordinary build must reproduce Phase 1 CODE 1 SHA-256
`a0ee532658a81d63462b660f1e2de28550feeb362440f2fb0b339ef06bd79830`.
The corrected fresh benchmark label is `hybrid-phase1-matched`.

## Candidate builds

The existing Phase 2 helpers build with the pinned toolchain and no network.
Use fresh output directories and fresh disk labels; they refuse to overwrite
existing evidence media.

```sh
sh tests/terminal-phase2/build.sh hybrid-a-bench -DCLARICE_TE32K_BENCH=ON
sh tests/terminal-phase2/build.sh hybrid-a-profile -DCLARICE_TE32K_BENCH=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_PHASE2_PROFILE=ON
sh tests/terminal-phase2/build.sh hybrid-a-events -DCLARICE_USABILITY_DIAGNOSTICS=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_PHASE2_PROFILE=ON
sh tests/terminal-phase2/build.sh hybrid-a-first -DCLARICE_USABILITY_DIAGNOSTICS=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_PHASE2_PROFILE=ON -DCLARICE_PHASE2_FIRST_COMMAND=ON
sh tests/terminal-phase2/build.sh hybrid-a-exposure -DCLARICE_TE32K_BENCH=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_EXPOSURE_BENCH=ON
sh tests/terminal-phase2/build.sh hybrid-a-normal
```

## Guest runs and acceptance

Set `P2_BOOT_IMAGE`, `P2_ROM`, `P2_SNOW`, `P2_SNOW_CONTROLS` from provenance, and
`P2_EVIDENCE_ROOT=outputs/terminal-hybrid/evidence`. Run guests sequentially.
Use the benchmark seed for `media.py prepare` and `bench.py`. Use the gesture
seed for `prepare-events`, `events.py`, `first.py` and `normal.py` as documented
in `tests/terminal-phase2/README.md`. Event/first/normal drivers write their
new labels beneath `outputs/terminal-phase2/evidence`; move only those newly
created result directories into this task's evidence directory afterward.

`hybrid-a` and `hybrid-phase1-matched` use the ordinary 14-case comparison.
`hybrid-a-profile` enables the existing nested counters. `hybrid-a-exposure`
uses the unchanged 24-case focused exposure matrix and `P2_RESULTS_ONLY=1`.
Its 450 native-reference checks include cold/purged buffers, selection,
non-ASCII, alternate font, pending input and disconnected clipping regions.
Ordinary labels end in `-multi` and `-single`; only the latter's private clone
is changed to boot single Finder.

Headline timing is guest TickCount around complete operations. The 14-case
comparison runs at normal-video speed. Fixed posted-event matrices use the
existing uncapped frontend; real gestures run at video speed. These datasets
remain separate. Host timeouts and captures are never rendering measurements.
The fresh command probe is one launch per side, followed by repeated commands;
it does not establish a statistically reliable startup improvement.

Run `tests/terminal-phase2/host.py`, `tests/terminal/input-layout.py` and the
eleven existing host programs listed in `outputs/terminal-hybrid/host-a.txt`.
The expanded layout comparison uses the actual capped prompt and includes
7,500 empty-input cases among 30,000 old/new models, checking viewport positions
and untouched rows under sanitizers. No 68000 kernel changed; its accepted CPU
execution evidence is reused rather than needlessly rebuilding it.

```sh
python3 tests/terminal-hybrid/analyze.py
```

The analyzer validates completed logs, four exact cross-build viewports, event
assertions, fresh commands, status 130, subsequent command recovery and heap
checkpoints. The production gesture baseline's known grow-box pixel error is
explicitly retained; it is not treated as a passing candidate. Exposure raw
records are independently checked against the accepted medium-exposure run.

Use actual MacBinary CODE/resource payloads for identity and size comparisons;
MacBinary timestamps and padding are not executable growth. Confirm all other
resources match and BSS/partition requests stay unchanged. Record worktree
preservation before committing only the isolated candidate and its evidence.
Stop after validation; do not merge, push, publish or deploy automatically.

## Bidirectional prepared-scroll follow-up

The follow-up after `ce478aa` changes only `src/prepared-scroll.inc` at runtime.
Build `hybrid-b-bench`, `hybrid-b-events` and `hybrid-b-normal` with the matching
flags shown above. Use `P2_EVIDENCE_ROOT=outputs/terminal-hybrid/scroll-both/evidence`
for benchmark label `hybrid-b`; the baseline remains `evidence/hybrid-a`.
Run event label `hybrid-b-events-verified` with `P2_ARROWS=1`. This adds the
existing directional probe after the completed event suite, at 80×26 in both
themes, including clipping and selection fallback. It does not alter the
matched timed event fixture. Ordinary labels are `hybrid-b-normal-multi` and
`hybrid-b-normal-single`; move these newly generated evidence directories as
above. Run `python3 tests/terminal-hybrid/scroll-both.py` for validation.

The keyboard frontend holds each key for host milliseconds. Type commands at
video speed, then switch to uncapped execution for the diagnostic probe. An
initial attempt at uncapped typing left no probe commands in guest history;
its completed event report is preserved as `hybrid-b-events`, but only the fresh
`hybrid-b-events-verified` run is accepted for the follow-up. The driver now
also waits explicitly for the final event/command report before typing.

## Bounded small-update follow-up

The follow-up to `82bace4` uses `hybrid-c-*` labels and
`outputs/terminal-hybrid/close-gap/evidence`. Its report is
[`outputs/terminal-hybrid/close-gap/REPORT.md`](../../outputs/terminal-hybrid/close-gap/REPORT.md).
Keep the same main, event, first-command, exposure and ordinary-build flags above.
Use `P2_ARROWS=1` for the event driver: the existing 96 directional comparisons
are followed by 32 history-row checks and 16 input/output/damage interactions.
`SMALL_ROWS` and `INPUT_ROWS` must each report zero failures, as must `ARROWS`.
The added guard cases are outside the matched timed fixture.

Two optional flags are confined to `CLARICE_TE32K_BENCH` builds:

- `CLARICE_SMALL_UPDATE_BENCH`: select dense/sparse one-line scrolling and
  insert/delete pairs for paired profiles (157 checks).
- `CLARICE_EDIT_HISTORY_BENCH`: select the same insert/delete operation below
  100 completed output lines (103 checks). It takes precedence over the other
  selector, identifies itself in the log, and has no accepted TE32K comparator.

Use `P2_RESULTS_ONLY=1` for these focused fixtures. The populated-window pair
uses the candidate harness on both the original `82bace4` runtime and candidate.
If temporarily restoring original runtime sources for a build, save bytes first,
restore in an exception-safe `finally` block, and never do it during another
build. Do not alter the other worktrees. The main 14-case fixture is unchanged
when neither selector is enabled.

After all final guest runs and source/size checks, use:

```sh
python3 tests/terminal-hybrid/close-gap.py
```

The analyzer includes the rejected instrumented trials, but does not mix their
profiling overhead into the normal-video acceptance table. It checks final
source hashes, exact viewport images, complete logs, metadata/caret guards,
first output, normal cancellation/recovery and bounded heap checkpoints.
