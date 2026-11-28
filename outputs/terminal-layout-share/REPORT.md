# Shared terminal layout: TextView/WASTE follow-up

28 November 2026. Isolated `codex/terminal-phase2-20261127`, after review
**3c9e22f**, runtime baseline **c97d6f3**. No integration, push, release,
canonical update-repository or physical Macintosh changes.

## Result

The matched 100-pair edit median improves **288→259 guest ticks**
(**10.1% less time**), compared with TE32K's **279**.
That is **7.2% less time than TE32K** in this particular fixture.
The final long/wrapped input median improves **1620→1427**
(**11.9%**), with worst pair **17→15** ticks.
One-line scrolling is unchanged; its TE32K gap remains. Page/dense/batched
performance retains the accepted gains. This is **Snow evidence**, not physical
SE acceptance or a speed ranking of TextView/WASTE themselves.

## Retained correction

Painting an editable command computed its prompt, input extent and live viewport.
Scrollbar maintenance immediately computed that viewport again, even when the
control's range and value were unchanged. The paired diagnostic fixture records
**400 layout entries for 200 edit paints** before the change and **200 afterward**.
Its complete 100-pair edit median falls **306→279 guest ticks**. These instrumented
values include profiling overhead; they are not the TE32K comparison timings.
Median nested layout samples fall **61→29 ticks**, and inclusive scrollbar
maintenance falls **34→2** in this unchanged-control edit fixture. These counters
overlap; they are not separate savings to add together. Native glyph work still
paints the same 200 edit frames.

The compositor now returns its **unscrolled** first row through a nullable output
parameter. The paint passes this local result to scrollbar maintenance. Scrolled
and clamped screen coordinates cannot substitute for the live viewport. Other
renderers retain the existing calculation when no native result is available.
The value is local to one synchronous paint, with no cache lifetime or invalidation
protocol. Terminal-only locals are initialized after the editor/absent-window
returns. The large-update compositor, prepared scrolling, native control staging,
glyph rendering, wrapping, text ring and cancellation code remain in place.

This independently written correction follows the avoid-repeated-work lesson from
**Joshua Stein's TextView** and the incremental-layout research into **Marco
Piovanelli's WASTE**, whose C port credits **Dan Crevier**. No upstream engine
implementation is incorporated. [The source review](../terminal-text-engines/REPORT.md)
records authors, exact versions, original notices and the WASTE licensing/
System 7 limitations. Attribution is not treated as permission to copy restricted
source. No new library, persistent buffer, per-character allocation or second
text model is introduced.

## Rejected long-input trial

A separate trial calculated fixed-cell wrapping over runs between explicit
newlines. It was independently written, not copied from WASTE. Short-edit
instrumented medians remain **279→279**. For 800 input bytes, cursor at 400,
newlines every 97 bytes and 100 completed history lines, it reduces the shared-
layout median **1,429→1,350** ticks, with 103 pixel/model checks passing.

The adversarial 800-newline case exposes the cost of repeatedly calling the scan
and division helpers on tiny spans. The first fully checked 100-pair batch jumps
**1,003→6,910 ticks**, worst pair **11→70 ticks**. Both completed batch checks
have zero pixel/model errors; this is a performance rejection. The rejected run
was deliberately stopped after that first completed batch. A second repeat
had begun; the remaining repeats and replay were not completed. It has **no
completed replay or memory-stability acceptance**.
The retained shared-layout run completes all 103 stress checks (median 1,004).
Raw partial evidence and the rejected source patch are retained, not shipped.

The modest additional long-line gain does not justify that regression or another
input-state/cache architecture. Keep the original wrapping walk and only share
its already-computed result. Bounded changed-suffix reflow is not implemented or
claimed as complete.

## Measurements

Median of three complete-operation batches, guest `TickCount` at 60 Hz.
Same pinned compiler, System 6 Snow Plus/68000, 4 MiB, no FPU, 512×342,
Monaco 9, 66×24 and normal-video fixture. The guest reports `system=0607`.
Mutation, layout, paint, cursor and control maintenance are timed; setup,
logging, reference comparisons and host capture are outside the timed operation.
The fresh c97d6f3 and final runs use the same parameterised test harness. The
40-byte/cursor-20 timed edit is unchanged. Accepted production (0c61cd6), Phase 1,
c97d6f3 and TE32K results are reused unchanged and labelled separately.

| Operation | n | Production | Phase 1 | Accepted c97 | Fresh c97 | Final | TE32K | Final worst |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Initial 24 lines | 1 | 24 | 24 | 24 | 24 | 24 | 33 | 24 |
| First appended line, cold | 1 | 16 | 16 | 16 | 15 | 15 | 9 | 16 |
| Append, paint each line | 100 | 776 | 785 | 763 | 762 | 762 | 920 | 16 |
| Append 100 lines, one paint | 1 | 30 | 31 | 30 | 30 | 30 | 81 | 30 |
| One-line history scrolls | 24 | 134 | 135 | 110 | 110 | 110 | 98 | 5 |
| One page | 1 | 14 | 15 | 14 | 14 | 14 | 27 | 14 |
| Repeated pages | 24 | 334 | 352 | 329 | 331 | 330 | 647 | 14 |
| Quarter-window repair | 12 | 168 | 252 | 81 | 82 | 80 | 178 | 7 |
| Dense redraw | 12 | 194 | 204 | 180 | 180 | 180 | 323 | 15 |
| Selection endpoint changes | 100 | 15 | 17 | 16 | 18 | 17 | 59 | 1 |
| Insert/delete pairs | 100 | 432 | 438 | 287 | 288 | 259 | 279 | 3 |
| Resize/reflow | 12 | 552 | 559 | 549 | 549 | 549 | 595 | 47 |
| Sparse redraw | 12 | 193 | 206 | 183 | 184 | 183 | 198 | 16 |
| Sparse one-line scrolls | 24 | 133 | 133 | 110 | 109 | 110 | 88 | 5 |

The accepted/fresh c97 edit medians differ by one tick (287/288); all fresh
before/final edit batches are preserved in `measurements.json`. The final edit
worst remains three ticks. Dense and sparse one-line scrolls remain 110 ticks,
versus TE32K's 98/88. No single-line scrolling or cold-output parity is claimed.
The only upward fresh-main median is sparse scrolling **109→110** ticks,
overlapping the before range and matching accepted c97. Small movements and
one-tick quantisation should not be interpreted as a reliable speed change.

The separate long-input fixture has 800 bytes, cursor 400, newlines every 97
bytes and 100 completed output lines. Its three final batches are
1427, 1428, 1425 ticks.
It is not a TE32K comparison; there is no matched TE32K result for this fixture.

### Events, first output and exposure

The diagnostic event fixture uses six-operation batches with uncapped Snow;
actual mouse/Finder gestures use video speed. Keep these guest measurements
separate from the main normal-video table.

| Event batch | Before median | Final median | Before worst | Final worst |
|---|---:|---:|---:|---:|
| echo | 6 | 6 | 2 | 1 |
| cursor | 7 | 7 | 2 | 2 |
| backspace | 5 | 5 | 1 | 1 |
| wrap | 52 | 52 | 10 | 9 |
| unwrap | 45 | 44 | 8 | 8 |
| arrow | 28 | 28 | 5 | 5 |
| key-page | 78 | 78 | 14 | 13 |
| bar-page | 78 | 78 | 13 | 13 |
| thumb-position | 78 | 77 | 13 | 13 |
| partial-expose | 12 | 12 | 2 | 2 |
| full-expose | 114 | 114 | 20 | 19 |
| activate | 11 | 10 | 2 | 2 |
| resize | 465 | 468 | 82 | 82 |
| selection | 3 | 3 | 1 | 1 |
| short-arrow | 29 | 28 | 5 | 5 |

Actual Finder returns: **48/48/48→49/48/48 ticks**.
Ordinary typing and cursor medians are unchanged at this resolution. The resize
batch moves 465→468 ticks; its worst remains 82. These small movements are
reported, not concealed in an aggregate score. The warmed main scroll maximum
of five ticks is not a universal bound for cold/large-window guard probes.

Fresh-launch `echo` records **49/11/9** ticks;
previously 50/11/10. Its cold glyph setup remains four sampled ticks and has no
CLX load. `cat` records **53/48/51**,
with CLX-load samples **28/25/26**.
No reliable startup/loader speedup is established by this single fresh series.

The exposure matrix has 450 native-reference comparisons in 24 cases, three
trials each. All pixel/model/protected-area checks pass; explicit timed source
allocation calls remain zero. Medians and worst operations are reported below.

| Exposure case | Before median | Final median | Before worst | Final worst |
|---|---:|---:|---:|---:|
| dense1 | 15 | 16 | 3 | 3 |
| dense2 | 24 | 23 | 4 | 4 |
| dense4 | 14 | 15 | 3 | 3 |
| dense8 | 25 | 25 | 5 | 5 |
| dense14 | 40 | 42 | 7 | 7 |
| dense18 | 51 | 51 | 9 | 9 |
| dense24 | 70 | 71 | 12 | 12 |
| sparse14 | 42 | 42 | 7 | 7 |
| blank14 | 42 | 42 | 7 | 7 |
| dark14 | 45 | 46 | 8 | 8 |
| narrow14 | 39 | 39 | 7 | 7 |
| cold14 | 129 | 127 | 22 | 22 |
| no-stage14 | 128 | 128 | 22 | 22 |
| purged-stage14 | 128 | 129 | 22 | 22 |
| invalid-glyphs14 | 129 | 129 | 22 | 22 |
| purged-planes14 | 129 | 129 | 22 | 22 |
| selection14 | 300 | 300 | 50 | 50 |
| extended-inside | 129 | 130 | 22 | 22 |
| extended-outside | 42 | 42 | 7 | 7 |
| live-input | 51 | 50 | 9 | 9 |
| monaco12 | 108 | 109 | 19 | 19 |
| holes14 | 52 | 53 | 9 | 9 |
| pending-model | 90 | 90 | 16 | 16 |
| quarter-window | 81 | 81 | 7 | 7 |

The former medium-exposure regression does not return: quarter-window repair
stays 81→81 ticks. Dense 14-row median 40→42 overlaps the earlier 37–42 and new
39–42 ranges; dense 24-row median 70→71 lies in the same 70–71 ranges. Native
fallback worst latency remains 22 ticks. Every exposure case's worst bound is
unchanged or lower. Small median changes, including Monaco 12's 108→109,
remain explicit in the table; they do not establish a systematic slowdown.
The main non-diagnostic quarter-window fixture is separate (82→80), with the
same seven-tick worst operation.


## Costs and validation

Normal CODE 1 grows **66 bytes**, **289,414→289,480**. BSS remains **41,464 bytes**;
no new buffer or explicit allocation site is added. The terminal paint local
frame grows **6,788→6,792 bytes**. Composition locals remain **176 bytes**, with
one additional four-byte call argument. These are compiled local-frame costs,
not a whole-program peak stack or transient Toolbox allocation measurement.
Only CODE 1 changes among resources; partition requests are identical. The
66-byte loaded-code increase also accounts for the main fixture starting with
66 fewer free heap bytes. No new resident data field or buffer is added.

- Pinned 68000 builds pass for ordinary, benchmark, event, first-command,
  long-input and exposure variants.
- Seven focused host suites pass, including 30,000 full and 30,000 bounded
  old/new model comparisons with live-viewport equality, 11,844 wrap transitions,
  1,560 caret/scroll guards and 100,000 cursor/content updates.
- Fresh before/final main runs each pass **466 operation-end frame/model checks**.
  Four final viewports each match fresh c97, accepted c97, production and Phase 1
  at all 104,544 compared pixels.
- The final long-input run passes **103 checks**. The prototype's matched long,
  focused profile and retained newline-heavy runs pass their recorded checks.
- **752** event assertions and **144** directional/history/input guard comparisons
  pass, including 24 observations that preparation leaves displayed pixels intact.
- **18** fresh-command checks and **450** exposure checks pass.
- Ordinary single Finder/MultiFinder pass edited 100-character output,
  cancellation status **130**, next-command recovery and Quit; MultiFinder also
  passes three exact client-image restorations.

Main FreeMem is **311408→311434 B**;
MaxBlock stays **307564 B**. Warm edit/scroll allocation counts
are zero; cold glyph/cache allocations already present in the baseline remain.
No transient internal Toolbox peak-memory estimate is claimed.

Ordinary MultiFinder checkpoints span **34 B FreeMem / 12 B MaxBlock**.
Single Finder spans **32 B / 128 B**; its first-repeat MaxBlock change reaches
the previous analysis guard's strict **<128 B** boundary. This observation was
investigated, not silently discarded or treated as proof of a leak.

A new matched single-Finder fixture adds **256 `cat` invocations** and records
nine checkpoints per build, followed by the existing editing/cancellation/
recovery/Quit checks. After the first 32 extra invocations:

| Build | FreeMem over the remaining checkpoints | MaxBlock over those checkpoints |
|---|---:|---:|
| c97d6f3 | 3,301,064 B throughout | 3,300,850 B throughout |
| Final | 3,300,986 / 3,300,994 B, alternating | 3,300,776 B throughout |

The extended first-repeat MaxBlock dips are **74 B before / 84 B final**;
there is no further loss in any of the eight warm checkpoints. Invocation-owned
bytes remaining are zero at every checkpoint. The ordinary candidate's last
two readings also match exactly. This supports a bounded initial heap adjustment,
not a growing leak; its precise allocator cause has not been identified.

The analysis accepts the ordinary **exact 128-byte** boundary only with that
recorded first-repeat shape and the paired extended plateau. It still rejects a
larger ordinary drop, an unstable extended largest block, or more than the
observed eight-byte warm FreeMem range. This strengthens the stability evidence
rather than silently widening the old cutoff. These are checkpoint observations,
not a measurement of all transient Memory Manager/Toolbox allocations.

Private normal artifact: `work/layout-final-normal/Clarice.bin`, **445568 bytes**.
MacBinary SHA-256: `8ca87f421acd1cc828009a1bc2c83711c68cc9a97b8d0eff1dde7106090cbe2f`.
CODE 1 SHA-256: `5e0d4f0e5f83a262b8912d2d6240e43ff18922355843c44f30d5b7917975f2db`.
The embedded build remains **2026111979**; identify this candidate by source/
artifact hashes. `provenance.json` records the exact sources, test variants,
compiler, ROM, seed and frontends. No package was published or deployed.


## Reproduction and boundary

Use the existing pinned `tests/terminal-phase2/build.sh` and private stopped-disk
preparation/guest drivers. `provenance.json` records all variants and final flags.
Final targets use `layout-final-`: `bench`, `normal`, `events`, `first`, `exposure`
and `long`. The earlier sharing prototype initialized its local before the early
returns; the final version moves that initialization after them, restoring the
compiler's early-return split and removing four code bytes. Prototype records
remain separately labelled; final measurements are fresh. The long test adds `CLARICE_EDIT_HISTORY_BENCH` and
`CLARICE_LONG_INPUT_BENCH`; `CLARICE_LONG_INPUT_SPACING=1` selects the newline
stress case instead of the default 97. The ordinary 40-byte/cursor-20 edit
operation remains unchanged; the fresh c97d6f3 baseline uses the same fixture.

Run guests sequentially with fresh labels. `P2_ARROWS=1` includes the event guard
checks; `P2_RESULTS_ONLY=1` selects focused extraction, and the exposure matrix
uses a 2400-second host timeout. Host waits/captures are not render timings.
The extended memory check uses `tests/terminal-layout-share/heap-stress.py`
with the adjacent `heap-profile`/`heap-script` and fresh labels ending in
`-single`. It reuses the ordinary driver and waits for a guest completion marker;
its uncapped execution supplies memory/recovery evidence, not timing claims.

The event/first/ordinary drivers initially write their new labels under
`outputs/terminal-phase2/evidence`; move only those new directories into this
report's evidence directory. Run `python3 tests/terminal-layout-share/analyze.py`
to reject incomplete/failed accepted runs and regenerate the comparison.

[Preservation evidence](preservation.json) confirms all **35 other worktree
heads, branches and recorded renderer hashes** match the pre-task snapshot.
[Raw measurements](measurements.json), [provenance](provenance.json) and
[rejected-trial patch](rejected-span.patch) accompany this report.

Review this small correction together with the preceding isolated candidates
against current dev; preserve newer work rather than transplanting the older
branch wholesale. Physical SE acceptance remains required before integration:
ordinary/long/multiline typing, cursor/selection/history, page and one-line
scrolling, dense/batched output, partial exposure, Finder/resizing, cancellation,
heap cleanup and first/repeat command output. System 6.0.8 on the stock 8 MHz
SE remains the performance authority. Do not infer physical results from Snow.

This authorised follow-up stops after candidate validation. No automatic merge,
push, publication, updater change or physical-hardware access.
