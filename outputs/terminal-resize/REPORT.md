# Terminal resize investigation

28 November 2026. Isolated `codex/terminal-phase2-20261127`, based on
`0f6e2b77df5b9a41a67be656e4c18ff1bd5fae9f`. Correction is an uncommitted local
delta; no new commit identity is implied. No main, release, distribution,
physical Macintosh, merge or push changes.

## Cause and correction

The physical result supplied for this task is 725→766 ticks for twelve resizes
(original `0c61cd6` versus accepted `0f6e2b7`). That regression does **not**
reproduce in Snow: original 552, accepted 549. Consequently this investigation
cannot attribute the additional physical 41 ticks to a particular accepted
renderer change. The historical reflow implementation and its header are
byte-identical in both commits; `source-trace.json` records the comparison.

There is nevertheless a measurable, avoidable cost in that shared implementation.
It computes a destination ring row and copies one byte on every iteration.
The retained correction copies a span up to the next wrap boundary with existing
`memcpy`. It retains the exact deferred-wrap rule at an exact-width line end.
Hard breaks, blank rows, trailing spaces, ring eviction and viewport anchors use
the existing logic. No upstream engine code was copied.

The existing `layout()` caller still allocates its temporary reflow result,
copies the result into the existing history arrays, releases it, restores the
scroll anchor, and updates the control and saved layout dimensions. Allocation
failure still restores the previous geometry. Editable-command anchoring,
selection invalidation, cursor/compositor paths and window-size synchronization
are unchanged. No cache, persistent buffer or new allocation site is introduced.

## Resize stages and disk writes

The matched twelve-resize fixture calls `SizeWindow`, `layout` and `draw`.
It does **not** call `save_preferences`. Preferences/disk writing cannot account
for the reported physical difference in this fixture.

The optional diagnostic build measures the following stage medians, in guest
ticks, over three matched batches. It does not change the normal build.

| Twelve-resize stage | Accepted | Corrected |
|---|---:|---:|
| Native window sizing | 192 | 193 |
| Layout/reflow | 175 | 108 |
| Paint | 182 | 182 |
| Preferences writes | 0 | 0 |
| Whole batch | 549 | 483 |

Layout/reflow falls 38.3%; whole-batch time falls 12.0% in the instrumented
fixture. Its worst operation falls 47→42 ticks. Main uninstrumented timings
and ordinary event-path costs are reported separately below.

The ordinary resize event additionally fits/clamps the window, saves Preferences
and updates/repaints it. Its diagnostic fixture separates `fit`, `reflow` and
`prefs_io`; these timings must not be confused with the main fixture or added
to overlapping compositor counters. Geometry persistence is deliberately kept.

## Evidence provenance and costs

Original benchmark was freshly rerun from preserved renderer `0c61cd6`, harness
checkpoint `a4a2326`, binary SHA-256
`93485399e4604f7e6c5231f2ee0c173cdadc4fbd8cb05122422ea0833a502e35`.
Accepted `0f6e2b7` uses completed `terminal-layout-share` evidence, with the same
fixture/compiler/ROM/runner pins and a byte-identical benchmark application
(`27e5b193bfc0143c1eb26ccf3f47ded42027691fafa34187d2af758a49717975`).
An unnecessary duplicate accepted run was stopped; its partial private disk is
retained but is not counted as acceptance. `reused-baseline.json` identifies the
completed source evidence and its hashes. Corrected runs are fresh.

The pinned Retro68 compiler and Snow/ROM/seed hashes are in `provenance.json`.
Main measurements use System 6 Snow, Plus/68000, 4 MiB, no FPU, 512×342,
Monaco 9, 66×24, normal-video speed. The guest reports System `0607`.
Ticks are guest `TickCount` at 60 Hz, never host input/capture latency. Setup,
logging and reference pixel comparisons are outside timed operations.

Normal CODE resource grows **33 bytes**, 289480→289513; BSS remains **41464**.
The resource fork grows 445395→445428; padded MacBinary remains 445568 bytes.
Corrected normal application SHA-256:
`16907cf038d26ba071dbdd5e4f632fc6a00a067cdb2d31fbbca8cfb6deb85ea3`.
SIZE resource is unchanged. No added allocation calls or persistent RAM;
whole-program peak stack usage has not been measured. See `code-size.json`.

## Main matched results

Median guest ticks; brackets give the three-run range. Worst is the slowest
individual operation in any corrected batch. Original and corrected are fresh;
accepted evidence is reused as described above.

| Case | Original | Accepted | Corrected | Corrected worst |
|---|---:|---:|---:|---:|
| initial24 | 24 [24–24] | 24 [24–24] | 24 [23–24] | 24 |
| append1 | 16 [15–16] | 15 [15–16] | 16 [15–16] | 16 |
| append100_paint_each | 778 [777–780] | 762 [760–763] | 763 [763–764] | 15 |
| append100_paint_once | 30 [30–30] | 30 [30–30] | 30 [30–30] | 30 |
| scroll1 | 134 [134–135] | 110 [110–110] | 110 [108–110] | 5 |
| scroll_page | 14 [14–14] | 14 [13–14] | 14 [13–14] | 14 |
| repeated_pages | 334 [333–335] | 330 [330–331] | 331 [330–332] | 14 |
| expose_quarter | 168 [168–169] | 80 [80–82] | 80 [80–81] | 7 |
| full_redraw | 193 [193–194] | 180 [180–180] | 180 [180–180] | 15 |
| selection | 15 [15–16] | 17 [16–18] | 16 [16–18] | 1 |
| insert_delete | 431 [430–433] | 259 [255–260] | 260 [256–260] | 3 |
| resize_reflow | 552 [552–552] | 549 [547–549] | 482 [481–482] | 41 |
| sparse_full | 192 [192–193] | 183 [183–184] | 184 [183–184] | 16 |
| sparse_scroll1 | 133 [132–133] | 110 [110–110] | 110 [110–110] | 5 |

Resize median falls **549→482 ticks (12.2%)**, or 9.15→8.03 seconds per
twelve operations; it is also 12.7% below the original 552. Worst individual
resize falls **47→41 ticks**. Other small one-tick median movements overlap
the accepted ranges, with unchanged or improved worst values; they are not
evidence of a reliable regression or additional gain. In particular page
scrolling, dense redraw and batched output preserve the accepted performance.

## Event-path and ordinary-use acceptance

The diagnostic event batches use the existing uncapped Snow fixture; real
mouse/Finder gestures use normal-video speed. These are guest ticks but are
separate from the main normal-video table. Three batches, six operations each.

| Event | Accepted median [range] | Corrected median [range] | Worst before→after |
|---|---:|---:|---:|
| echo | 6 [5–6] | 6 [5–6] | 1→1 |
| cursor | 7 [7–8] | 6 [6–7] | 2→2 |
| backspace | 5 [4–5] | 4 [4–5] | 1→1 |
| wrap | 52 [50–52] | 52 [50–52] | 9→9 |
| unwrap | 44 [43–44] | 44 [43–44] | 8→8 |
| arrow | 28 [27–29] | 29 [27–29] | 5→5 |
| key-page | 78 [78–78] | 78 [78–79] | 13→14 |
| bar-page | 78 [78–78] | 78 [78–78] | 13→13 |
| thumb-position | 77 [77–78] | 78 [78–78] | 13→13 |
| partial-expose | 12 [12–12] | 12 [12–12] | 2→2 |
| full-expose | 114 [114–114] | 114 [114–115] | 19→20 |
| activate | 10 [10–12] | 11 [10–11] | 2→2 |
| resize | 468 [462–468] | 464 [463–468] | 82→81 |
| selection | 3 [1–4] | 3 [2–4] | 1→1 |
| short-arrow | 28 [28–28] | 27 [27–28] | 5→5 |

Short-history event resize changes 468→464 ticks, with overlapping ranges:
no reliable speedup established here. Median fit/reflow/Preferences ticks are
120/28/210 before and 119/30/208 after. Persistence is a large cost in this
fixture and remains untouched. The benefit is established for the history-heavy
main resize workload, not every possible resize. Event key-page/full-expose
worst samples move 13→14 and 19→20 ticks; medians stay 78 and 114. These
one-tick movements are recorded, not hidden; main page/redraw worst times do
not increase. Finder return ticks remain 49/48/48.

Validation completed:

- Existing reflow tests and 20,000 deterministic full-result differential reflows
  pass with address/undefined-behaviour sanitizers. Widths 1–130, exact/full/empty
  rows, hard/soft wrapping, ring eviction, anchors and extended bytes covered.
- Existing 30,000 full and 30,000 bounded-transition viewport/model comparisons
  pass under the same sanitizers.
- Fresh original and corrected main runs each pass 466 checks; reused accepted
  run also passes. No pixel, model, I/O or exposure errors. All eight cross-build
  viewport comparisons match (initial output, append, selection and resize).
- Fresh event run passes 752 assertions, including geometry after every resize,
  wrapping/cursor, exposure, selection and Preferences error/retry behaviour.
  Saved Preferences were extracted from the stopped private disk: Monaco 9,
  128-row history, 416×264 content geometry (66×24), windowed mode. This verifies
  on-disk saving, not a separate post-resize relaunch experiment.
- Ordinary normal builds pass under both MultiFinder and single Finder: exact
  100-byte edited/wrapped output, cancellation status 130, next-command recovery
  and Quit. MultiFinder also passes three exact content-restoration comparisons.

Main final free heap is 311376→311402; largest block remains 307564. The event
suite keeps free heap 281812→281812, largest 280116→280098. Ordinary repeated
command snapshots vary by 26 bytes of free heap, largest by 16 bytes under
MultiFinder and 18 under single Finder; later largest-block samples are stable.
All invocation-owned `remaining` values are zero. Resize retains the existing
12 NewPtr/12 DisposePtr calls per twelve-operation batch. Explicit allocation
counters exclude internal Toolbox allocation and do not establish peak memory.

## Recommendation and limits

The minimal correction is ready for integration review: measured Snow resize
improves beyond original baseline, accepted small-update gains remain, and
large-update performance/correctness pass. **Do not call the physical regression
resolved or give unconditional production sign-off yet.** Its cause cannot be
assigned to an accepted change from the available Snow evidence. A focused,
matched three-repeat physical-SE resize check against pinned `0f6e2b7` is the
remaining acceptance step, with pixel/geometry, Preferences and heap checks.
It was not conducted because this task explicitly excludes physical changes.

No renderer redesign, persistence weakening, production integration or deployment
is proposed within this task. Runtime source change is only `src/reflow.c`;
optional profiling and reproducible tests are separate. All changes remain local
and uncommitted on the isolated branch. This targeted task is complete; stop here.
