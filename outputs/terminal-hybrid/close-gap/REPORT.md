# Bounded small-update follow-up

28 November 2026. Isolated `codex/terminal-phase2-20261127`, following **82bace4**.
No main, release, updater, integration, push or physical Macintosh changes.

## Result

The remaining gap narrows without giving up the page/dense compositor. In the
accepted matched Snow fixture, 100 insert/delete pairs improve **368 → 287 guest
ticks** (22.0% less time), versus TE32K's **279**. Worst pair latency falls
**4 → 3 ticks**. Dense and sparse one-line history scrolling improve
**116 → 110** and **115 → 110**. Core still takes **2.9% longer** for the matched
edit batch, **12.2% longer** for dense one-line scrolling, and **25% longer** for
short-line scrolling than TE32K. Full parity is not claimed.

A new paired test edits below **100 completed output lines**, rather than in
an empty window. It improves **415 → 290 ticks** (30.1%), worst pair **5 → 3**,
with all 103 checks passing on each build. This checks the everyday populated
terminal case; it is a separate fixture with **no TE32K result**.

Repeated pages remain fast (**331 → 329**, TE32K **647**); dense redraw is
**180 → 180** (TE32K **323**); batched output is **30 → 30** (TE32K **81**).
The two-tick page movement is not treated as a reliable new speed gain.

## Measured cause and retained changes

The [accepted TE32K analysis](../../te32k/REPORT.md) identified local layout and
painting as its small-update strength. Clarice already retained pixels and
painted changed spans, but often prepared and compared an entire visible model
before deciding that only one input row changed. This follow-up retains the
existing text ring, committed display model, row buffer and native rendering.
No TE32K implementation was copied or licensing permission inferred.

1. **Skip known-empty model tails.** Track the occupied height of the last
   native frame. Prepare through the larger of the old/new occupied heights,
   so deleting a wrapped suffix still clears its former rows. Forced paints,
   moved viewports, selections, paging and unusual prompts stay conservative.
   Other compositors record the full height. The 24-row edit fixture normally
   needs one row: it previously cleared/scanned 23 additional empty rows on
   each of 200 paints.
2. **Reuse completed history during an input-only update.** A key action that
   starts from a clean frame may omit preparation/diffing before the prompt,
   only when the viewport and current output row remain unchanged. Output and
   progress updates cancel this hint; terminal paints consume it. Wrapping,
   pending damage, scrolling, selection and forced redraw retain their existing
   fallbacks. This makes the benefit apply below a full screen of history too.
3. **Normalize one history row at a time for prepared scrolling.** The entire
   new viewport is known to contain completed history. A single temporary row
   replaces full-viewport composition; every retained row still receives the
   complete 132-byte comparison, including padding, logical ending and caret.
   Move the committed model with native overlapping `BlockMove`, then commit
   the incoming row. Clipping, visibility, font, ASCII, selection and source
   cursor guards remain. Paging explicitly falls back.

The three runtime files are `src/app.c`, `src/prepared-scroll.inc` and the
conservative extent bookkeeping in `src/direct-view.inc`. The large-update
pixel compositor, glyph routines, native scrollbar staging, shell/CLX execution,
terminal history representation and cancellation machinery are retained.

The paired instrumented preparation trial reduces the 100-pair total
**406 → 300 ticks**. Median composition falls **107 → 75** ticks; its nested history
clear/copy phase falls **38 → 4**. The native row loop falls **245 → 170**, while
glyph work remains in overlapping ranges and still paints the same 200 rows. Full-model
composition disappears from the prepared-scroll path. Its retained-row timer
now includes normalization previously counted under composition, so those
nested phase counters must not be added or compared as independent work.
Native scrollbar maintenance still costs roughly **48–50 ticks per 24 moves**;
that inclusive cost is not a demonstrated removable saving or a measured
TE32K/Core difference.

Two additional trials were rejected: avoiding unchanged QuickDraw font setters
changed the instrumented edit median **300 → 298**, and clearing long blank
suffixes instead of composing space glyphs changed sparse scrolling
**110 → 108**. These small, variable gains did not justify their extra paths.
Their raw records remain under `evidence`, but their implementation is absent
from the candidate. No new assembly or persistent buffer was introduced.

## Matched complete-operation measurements

Median of three batches, Macintosh `TickCount` at 60 Hz. Same pinned toolchain,
System 6 Snow Plus/68000, 4 MiB, no FPU, 512×342, Monaco 9, 66×24, normal-video
fixture. The guest reports `system=0607`, as in the accepted seed. Timings include
model mutation/layout, painting, cursor/control maintenance; seeding, logging,
reference redraws and host image capture are outside the timed operation.
Production (the accepted **0c61cd6** reference), Phase 1, previous candidate and
TE32K records are reused unchanged.
The candidate is a fresh complete run. No host capture delay is reported as
Macintosh rendering time.

| Operation | n | Production | Phase 1 | 82bace4 | Candidate | TE32K | Candidate worst |
|---|---:|---:|---:|---:|---:|---:|---:|
| Initial 24 lines | 1 | 24 | 24 | 24 | 24 | 33 | 24 |
| First appended line, cold | 1 | 16 | 16 | 16 | 16 | 9 | 16 |
| Append, paint each line | 100 | 776 | 785 | 761 | 763 | 920 | 16 |
| Append 100 lines, one paint | 1 | 30 | 31 | 30 | 30 | 81 | 31 |
| Alternating one-line history scrolls | 24 | 134 | 135 | 116 | 110 | 98 | 5 |
| One page | 1 | 14 | 15 | 14 | 14 | 27 | 14 |
| Repeated pages | 24 | 334 | 352 | 331 | 329 | 647 | 14 |
| Quarter-window repair | 12 | 168 | 252 | 81 | 81 | 178 | 7 |
| Dense redraw | 12 | 194 | 204 | 180 | 180 | 323 | 15 |
| Selection endpoint changes | 100 | 15 | 17 | 18 | 16 | 59 | 1 |
| Insert/delete pairs | 100 | 432 | 438 | 368 | 287 | 279 | 3 |
| Resize/reflow | 12 | 552 | 559 | 548 | 549 | 595 | 47 |
| Sparse redraw | 12 | 193 | 206 | 184 | 183 | 198 | 16 |
| Sparse one-line history scrolls | 24 | 133 | 133 | 115 | 110 | 88 | 5 |

The small upward movements are explicit: paint-each output **+2 ticks / 0.3%**,
resize **+1 tick / 0.2%**, and the one-paint batch has one **31-tick** observation
where the previous maximum was 30. They are not hidden behind an aggregate
score. Page/dense medians and their worst-operation bounds retain their gains.
One-tick variations and overlapping ranges do not establish broad speed changes.
All three trials, first/worst values and allocation records are in
[measurements.json](measurements.json).

## Events, exposure and first output

The separate diagnostic event fixture uses fixed six-operation batches with
uncapped Snow; real Finder/keyboard gestures use video speed. Do not combine
these clocks with the headline normal-video table.

| Event batch | Previous median | Candidate median |
|---|---:|---:|
| Ordinary character echo | 9 | 6 |
| Cursor movement | 11 | 7 |
| Backspace | 8 | 5 |
| Wrap forward | 52 | 52 |
| Wrapped Backspace | 45 | 45 |
| History arrow | 29 | 28 |
| Keyboard page | 78 | 78 |
| Scrollbar page | 78 | 78 |
| Tiny exposure | 12 | 12 |
| Whole-window exposure | 114 | 114 |
| Activation handler | 13 | 11 |
| Resize including preferences I/O | 467 | 465 |

Three actual Finder returns remain **48/48/48 ticks**. The candidate's observed
worsts include one-tick higher samples for forward wrap (10), keyboard paging
(14), full exposure (20) and resize (82); their batch ranges overlap previous
runs. Backspace's maximum falls 2→1. No universal latency bound is inferred.
The extra 80×26 directional diagnostic still observes a cold first upward
scroll of **14 ticks** and downward steps up to **6**; the headline five-tick
scroll maximum applies to its warmed matched fixture.

The focused exposure matrix passes **450** native-reference checks across 24
cases and 72 trial records, with zero protected-pixel failures or explicit
allocation calls. The former medium-exposure regression does not return:
quarter-window repairs stay **81 → 81** ticks, warm 14-row repairs are **42 →
40** (overlapping ranges), and dense 24-row repairs stay **70 → 70**. Native
fallbacks retain their **22-tick** worst operation. Every case's worst bound is
unchanged except blank rows, which improve 8→7.

Small median movements remain visible: sparse 14-row repair **41 → 42**, cold
repair **128 → 129**, purged planes **128 → 129**, extended characters outside
damage **40 → 42**, and live-input exposure **50 → 51**. Their trial ranges
overlap. All raw trials, masks, model checks and allocation records are retained;
these small movements do not establish a new medium-exposure regression.

Fresh-launch `echo` remains **50 ticks**, then **11/10**. Its cold glyph setup
still takes four sampled ticks and there is no CLX load. `cat` records
**53/48/51**, previously **54/49/52**; loader samples remain **28/25/26**.
The single fresh series does not establish a startup/loader speed improvement.
First-command output and pixels pass; shell and loading costs remain distinct
from terminal rendering.

## Validation, costs and identities

- **466** main frame/model checks and four exact cross-build viewport images
  pass; zero I/O, model, pixel or exposure failures.
- The paired populated-window edit fixture passes **103 checks per build**.
- **752** event assertions pass: input, cursor, wrapping, selection, history,
  exposure, Finder, command output and recovery.
- **96** directional comparisons plus **32** short/empty/history-metadata/guard
  cases and **16** input/output/damage/selection interactions pass. The 24
  preparation observations leave displayed pixels unchanged.
- **450** focused exposure checks pass, including holes, narrow clips,
  missing/purged buffers, selection, extended characters, alternate font and
  pending output.
- Seven focused host suites pass, including **30,000 full + 30,000 bounded
  transition** comparisons against the pre-change compositor, 11,844 wrap
  transitions, caret guards, selection and pending-update behavior.
- Ordinary single Finder and MultiFinder pass exact 100-character edited output,
  cancellation status **130**, next-command recovery, heap cleanup and Quit;
  MultiFinder also passes three exact client-image restorations.

Normal CODE 1 grows **716 bytes**, **288,698 → 289,414**; only CODE 1 changes
among resources, with identical partition requests. BSS is **41,452 → 41,464**
(**+12 bytes**). Two scalar tracking fields are added, with no new persistent
buffer or allocation call. Timed small-update allocation counts remain zero.
The compiled paint frame stays **6,788 bytes**. Composition's local frame grows
**164 → 176 bytes**, and its native call has five additional 4-byte arguments;
this is not an all-program peak-stack measurement.

Main benchmark FreeMem is **311,474 → 311,500 B**, MaxBlock unchanged at
**307,564 B**. Event FreeMem is unchanged across its warm workload, while
MaxBlock changes **280,116 → 280,066 B** (the same 50-byte movement as before).
Ordinary checkpoint ranges are **26 B / 0 B** FreeMem/MaxBlock in MultiFinder
and **24 B / 84 B** in single Finder; invocation-owned bytes return to zero.
These are bounded checkpoint observations, not a measurement of transient
Toolbox-internal allocation peaks.

Private normal artifact: `work/hybrid-c-normal/Clarice.bin`, **445,568 bytes**.
MacBinary SHA-256:
`10e16f8f616903ab6bd3e29ef7d29d306f4050927eeac64e391cfed6dd6907a1`.
CODE 1 SHA-256:
`a616603b547201e2d4a9cc8cdcdeb8b3c752d1b6bcea8d93db85c6a033ec7e9d`.
The embedded version remains **2026111979**, so use source/artifact hashes.
[Provenance](provenance.json) records source, ROM, seed, frontend and compiler
identities. No install package was published or deployed.

## Reproduction and integration boundary

Use `tests/terminal-phase2/build.sh` and the recorded environment on fresh
private clones. Final targets are `hybrid-c-bench` (TE32K flag),
`hybrid-c-events` (usability/draw/profile flags), `hybrid-c-first` (the same plus
first-command flag), `hybrid-c-normal` (ordinary), and `hybrid-c-exposure`
(TE32K, draw and exposure flags). The extra paired edit fixture uses the TE32K
and `CLARICE_EDIT_HISTORY_BENCH` flags on 82bace4 and the candidate; the optional
`CLARICE_SMALL_UPDATE_BENCH` flag selects the three profiling cases only.

Run guests sequentially. Use `P2_ARROWS=1` for the event suite,
`P2_RESULTS_ONLY=1` for exposure/focused fixtures and 2400 seconds host timeout
for the exposure matrix. The event/first/ordinary drivers initially write to
`outputs/terminal-phase2/evidence`; move only their new label directories here.
Then run `python3 tests/terminal-hybrid/close-gap.py`. It rejects incomplete logs
and failed correctness/memory/source checks before generating the comparison.

[Preservation check](preservation.json) confirms the other 35 worktree heads and
tracked renderer files match the accepted snapshot. The earlier all-tree
[collation](../COLLATION.md) still applies. Review this focused follow-up together
with the prior accepted candidates; do not transplant the entire older branch
into a newer dev tree without that review.

Before integration, separately authorized physical-SE tests should cover cold
and warm arrows in both themes, typing below a full history viewport, wrapped
Backspace, queued input with output/progress, clipped and Finder exposure,
page/dense/batched output, resize, cancellation and heap recovery. Snow is
reproducible regression evidence; physical SE performance remains unmeasured.
Stop after this candidate's validation. No automatic merge or publication.
