# Targeted terminal resize acceptance

Runs on the isolated terminal-performance worktree; never accesses the physical
Macintosh or distribution servers. Runtime baseline: `0f6e2b7`; original renderer:
`0c61cd6`. Read `outputs/terminal-resize/REPORT.md` for results and limitations.

`host.py` checks existing reflow examples and 20,000 deterministic randomized
whole-result comparisons against the pinned baseline, with address/undefined
behaviour sanitizers. The oracle is extracted into ignored `work/`, not shipped.

```sh
python3 tests/terminal-resize/host.py
```

Build with the existing `tests/terminal-phase2/build.sh` and pinned Retro68 image
recorded in `outputs/terminal-resize/provenance.json`. Normal build has no
diagnostic definitions; main benchmark uses `CLARICE_TE32K_BENCH`; the optional
focused stage profile additionally uses `CLARICE_RESIZE_PROFILE`. The events
build uses `CLARICE_USABILITY_DIAGNOSTICS`, `CLARICE_DRAW_DIAGNOSTICS` and
`CLARICE_PHASE2_PROFILE`. Check that build script for exact argument syntax.

`run.py` reuses the existing media, benchmark, event and normal-operation runners
and the accepted ROM/emulator/seed pins. Each label requires a fresh private disk
directory; it refuses to replace an existing disk. Run emulators sequentially.

```sh
python3 tests/terminal-resize/run.py bench resize-final resize-final-bench
python3 tests/terminal-resize/run.py events resize-final-events resize-final-events
python3 tests/terminal-resize/run.py normal resize-final-normal-multi resize-final-normal
python3 tests/terminal-resize/run.py normal resize-final-normal-single resize-final-normal
python3 tests/terminal-resize/analyze.py
```

The original was rerun from the preserved original benchmark binary. Completed
accepted `0f6e2b7` evidence is reused from `outputs/terminal-layout-share`; the
application is byte-identical and pins/fixtures match. `reused-baseline.json`
records file hashes. The interrupted duplicate accepted run is **not** evidence
of completed acceptance. Final benchmark and ordinary/event checks are fresh.

Main timing is guest TickCount at normal-video speed. Diagnostic event batches
use the existing uncapped guest fixture; actual gestures use normal-video speed.
Neither is host capture latency. Do not combine the two timing tables.
