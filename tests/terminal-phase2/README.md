# Phase 2 isolated terminal probes

Use a disposable worktree and private disk clones. The production delta is
`7e75b4e`; the pre-change product is `ef772c6`. Both contain Phase 1 `02fb74f`
plus the original `2fb2b27` comparison harness. No historical TE32K source is
needed for these Core runs. Exact accepted binary, ROM, seed and runner identities
are in `outputs/terminal-phase2/provenance.json`.

## Build both sides

Supply the existing 1979 `work/update-command/clarice.clx` and `SelfUpdateData.r`.
`build.sh` uses the pinned Retro68 container; it never builds/publishes an updater.
Use the same final test harness on each side. For before, use these three source
files from `ef772c6`: `src/app.c`, `src/direct-view.inc`, `src/prepared-scroll.inc`.
For after, use `7e75b4e`. Use separate worktrees, or snapshot and restore those
three files around each build. The accepted fresh-command before build used that
bounded substitution with restoration in a `finally` block.

```sh
sh tests/terminal-phase2/build.sh p2-before -DCLARICE_TE32K_BENCH=ON
sh tests/terminal-phase2/build.sh p2-profile-before -DCLARICE_TE32K_BENCH=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_PHASE2_PROFILE=ON
sh tests/terminal-phase2/build.sh p2-events-before -DCLARICE_USABILITY_DIAGNOSTICS=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_PHASE2_PROFILE=ON
sh tests/terminal-phase2/build.sh p2-first-before -DCLARICE_USABILITY_DIAGNOSTICS=ON -DCLARICE_DRAW_DIAGNOSTICS=ON -DCLARICE_PHASE2_PROFILE=ON -DCLARICE_PHASE2_FIRST_COMMAND=ON
sh tests/terminal-phase2/build.sh p2-normal-before
```

Repeat with the after sources and target suffix. The normal build has no
diagnostic flags. The embedded version stays 2026111979: identify private builds
by their hashes, not that version label alone.

## Matched comparison

Set `P2_BOOT_IMAGE`, `P2_ROM` and `P2_SNOW` to the recorded benchmark seed, ROM and
private frontend. The frontend source is `tests/te32k/snow.rs`; it uses the
recorded Snow core, normal-video speed, Plus/68000 and 4 MiB.

```sh
python3 tests/terminal-phase2/media.py prepare baseline p2-before
python3 tests/terminal-phase2/bench.py baseline
python3 tests/terminal-phase2/media.py prepare candidate p2-after
python3 tests/terminal-phase2/bench.py candidate
```

Use labels `baseline-profile` and `candidate-profile` for profiling builds.
Each new label creates an independent clone. The runner waits for Finder,
launches the test, waits for a numeric guest completion record, stops Snow and
extracts evidence. Its Finder detector accepts Snow's 238-valued white pixels;
the embedded completion format string is not treated as a finished run. Early
boot-detection attempts are excluded. Media preparation refuses an existing
label, and mounting refuses a writable live image.

Fixtures, font origin, allocation counters and intermediate-frame oracles are
unchanged from `tests/te32k/README.md`. Timing uses guest TickCount, with setup,
logging and screenshot capture outside the interval.

## Events, fresh commands and ordinary builds

Set `P2_BOOT_IMAGE` to the recorded Phase 1 gesture seed and
`P2_SNOW_CONTROLS` to the recorded keyboard/mouse frontend. Its source is the
existing Phase 1 `work/phase1-lab/work/run/runner.rs`. `events.py` uses uncapped
speed for the fixed guest matrix and video speed for native gestures.

```sh
python3 tests/terminal-phase2/media.py prepare-events events-before p2-events-before
python3 tests/terminal-phase2/events.py events-before
python3 tests/terminal-phase2/media.py prepare-events events-after p2-events-after
python3 tests/terminal-phase2/events.py events-after
python3 tests/terminal-phase2/media.py prepare-events first-before p2-first-before
python3 tests/terminal-phase2/first.py first-before
python3 tests/terminal-phase2/media.py prepare-events first-after p2-first-after
python3 tests/terminal-phase2/first.py first-after
```

Preparation clears only the clone's profile, creates the disposable cat fixture
and gesture marker, and formats a private 1 MiB auxiliary disk. The original
warm event runs created the cat fixture with an untimed builtin. Fresh mode
preloads it on disk, runs no preparatory shell command, keeps the startup scene
for its first echo and does not artificially invalidate glyphs. It posts Return
at diagnostic entry; native startup events can still run during the command.
Subsequent samples use the five-line scene. These are not whole-launch timings.

For ordinary acceptance, copy the unchanged Phase 1 `normal-profile` and
`normal-script` fixtures into `work/terminal-phase2`. Prepare labels
`normal-after-multi` and `normal-after-single` with `p2-normal-after`, then run
`normal.py` for each. The single variant changes only its clone's boot application
to Finder. The script verifies typed bytes, status 130, recovery, heap checkpoints
and Quit; MultiFinder also performs three native application switches. Screenshot
hashes establish content, not Macintosh rendering time.

## Counters and validation

Profile `ticks`/`calls` order: wrapped layout, whole composition, history/clear,
input overlay, retained-row comparison, glyph initialization, plane filling,
`draw`. Nested phases overlap. Clean partial exposure calls `paint_window`
directly: use its complete-operation/native counters, not the zero `draw`
counter. Headline runs do not enable this profiling.

`analyze.py` validates completion, pixels, models, statuses and memory records and
writes `measurements.json`. `size.py` parses the MacBinary resource fork and
requires a byte-identical Phase 1 baseline CODE 1; ELF sums are not substituted
for stored resource size.

The focused host suites are listed in `outputs/terminal-phase2/evidence/host.txt`.
Create their expected `work/snow-performance` directory first. `host.py` compares
30,000 visible models with the baseline and checks unused-row canaries. The
existing input-layout test now inspects only visible rows. For the existing
`tests/terminal/frame-68k.py`, assemble `src/kernels.S` at address 0x10000 and put
`kernels.raw`/`symbols.txt` under `work/frame-perf`; run it with Unicorn in a private
test environment. No production dependency is added.

```sh
python3 tests/terminal-phase2/analyze.py
python3 tests/terminal-phase2/size.py
```

No hardware access, integration or publication is part of this harness. Stop
after the Phase 2 report.
