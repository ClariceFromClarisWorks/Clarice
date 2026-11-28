# TE32K-informed hybrid terminal candidate

The subsequent [bounded small-update follow-up](close-gap/REPORT.md) adds
input-only model preparation and compact history-row normalization: matched
editing **368→287**, line scrolling **116→110**, with page/dense gains preserved.
It remains isolated and does not claim full TE32K parity or hardware acceptance.

28 November 2026. **Measured and validated; local candidate only.** Isolated branch
`codex/terminal-phase2-20261127`, starting at `298e613`. The complete cross-tree
history, accepted/rejected experiments and 36-worktree inventory are in
[COLLATION.md](COLLATION.md). Main, release assets, canonical update repositories,
utility-selection work and physical hardware are outside this task.

The subsequently authorized [bidirectional scroll follow-up](scroll-both/REPORT.md)
extends this candidate: one-line scrolling **122→116** ticks, with the same
page/dense/batched medians and **132 additional CODE bytes**, no extra buffer.
The tables below preserve the original **ce478aa** comparison and its provenance.

## Result and scope

The new runtime patch removes redundant prompt/layout preparation and unused
changed-span comparisons. It retains the accepted Phase 1, Phase 2 and
medium-exposure work, with the existing large-update compositor and text model.
No new persistent buffer, allocation, renderer option or dispatch system is
introduced. No TE32K implementation code is copied.

Compared with released production, the candidate's matched Snow medians are
**134→122 ticks** for 24 one-line scrolls, **432→369** for 100 insert/delete
pairs, **194→180** for 12 dense redraws, and **168→80** for 12 quarter-window
repairs. Repeated pages are **334→331**; batched output remains **30**.
Relative to the previously accepted combined renderer, this new patch alone
changes repeated pages **340→331**, dense redraw **198→180**, sparse redraw
**200→183** and edit pairs **382→369**. These are guest measurements, not host
capture latency or physical-SE acceptance.

TE32K still wins the small-scroll and edit fixtures: **98** and **279** ticks,
versus **122** and **369**. Core retains its large-update advantages. The aim of
TE32K parity is not met, and no larger redesign is claimed or recommended by
these results.

## Causes and smallest correction

The complete route remains Event Manager → `handle`/`key` → input/history
mutation → `draw`/`paint_window` → viewport composition → retained-pixel movement
or changed-row drawing → glyph/QuickDraw presentation → caret/control repair.
Clean exposure instead enters through native BeginUpdate/EndUpdate and exact
region clipping. The tests time these complete operations, with reference
redraws outside the interval.

1. **Prompt preparation repeated within the same paint.** `compose_input`
   formatted the prompt and read the current row, called a viewport calculation
   that formatted the same prompt again, then measured input length again for
   overlay. It also formatted a prompt during busy output that cannot display
   one. A small pure helper now takes the already known lead/length. Composition
   and overlay share those values. Cursor-led wrapping, both history clamps,
   continuation, canonical read, search, paging and inactive-window caret rules
   remain identical. This removes 200 redundant prompt formats from the
   100-pair edit fixture, in addition to the earlier Phase 2 admission savings.
2. **Empty-input viewport maintenance did unnecessary formatting.** At four or
   more columns the existing capped prompt fits an empty output row. The common
   viewport query now uses that fact directly, including scrollbar maintenance.
   Nonempty output/input and tiny diagnostic widths retain full calculation.
   The dense renderer already used this proven shortcut privately.
3. **Forced dense redraw counted changes it never used.** The ASCII eligibility
   pass compared every row with the previous screen and counted changed spans,
   although `force_draw` bypasses the sparse-admission threshold. Skip only that
   unused count. Character validation, padding, staging, clipping, pixel copy,
   cursor/selection fallbacks and the non-forced threshold are unchanged. This
   addresses the later measured dense/sparse redraw regression without replacing
   the compositor.

The accepted earlier work remains important: Phase 1 bounds small exposure and
reuses pixels when Backspace unwraps a row; Phase 2 avoids an impossible dense
admission during editing, clears only visible model rows, and uses the existing
68000 retained-row comparator; the exposure follow-up reuses existing stage and
committed model for eligible medium damage. The older Scroll tree's comparator
experiment is already included and is not counted as another new change.

The requirement is less repeated CPU/data work, for which Core already has the
needed buffers and native drawing operations. The new helper and one guard cost
166 CODE bytes, no BSS and no new heap storage. The smallest useful measurement
is the existing complete paint/event fixture. A second text architecture,
resident cache or generalized dirty-reason dispatcher is unnecessary for this
correction and was not introduced.

## Matched comparison and provenance

All headline cases use System 6.0.8, Snow Plus/68000, 4 MiB, no FPU, 512×342
monochrome, Monaco 9, 6×11 cells, 66×24, 128 retained rows and normal-video speed.
The verified System file is 6.0.8 although SysEnvirons returns `0607`. Each value
is the median of three prepared-state trials, not three cold OS boots. Timed
intervals include model work, painting and controls; fixture construction,
cover manipulation, logging, host capture and pixel oracles are excluded.

Four Core versions are distinguished:

- **Production:** released `0c61cd6`, adapted to the same benchmark by `a4a2326`.
  Reuse the recently completed matched original run, with exact fixture, seed,
  ROM and runner hashes reverified.
- **Phase 1:** `02fb74f`, represented by profiling baseline `ef772c6` with the
  current test headers. Fresh ordinary CODE 1 reproduces the accepted Phase 1
  bytes exactly; the matched benchmark is freshly run.
- **Accepted start:** renderer `298e613`, also integrated in local dev main
  `f02cbfe`. Reuse its recent matched final run under the same fixture.
- **Hybrid candidate:** the two-file patch in this isolated tree, freshly built
  and measured. The accepted TE32K dataset is an additional reference.

The initial Phase 1 snapshot build embedded six longer mrsh assertion filenames
because of its temporary source directory, adding 112 CODE bytes. Its passing
run is retained as `hybrid-phase1` but excluded from final comparisons. Building
the same snapshot at the canonical container source path restores byte-identical
ordinary Phase 1 CODE. `hybrid-phase1-matched` is the accepted comparison.
No real worktree source was swapped to achieve this.

All table values are guest ticks; worst is one operation, not a whole batch.

| Operation | Count | Production | Phase 1 | Accepted start | Hybrid | TE32K | Worst production → hybrid |
|---|---:|---:|---:|---:|---:|---:|---:|
| Initial 24 lines | 1 | 24 | 24 | 24 | 24 | 33 | 24 → 24 |
| First appended line, cold | 1 | 16 | 16 | 15 | 16 | 9 | 16 → 16 |
| 100 lines, paint each | 100 | 776 | 785 | 769 | 761 | 920 | 16 → 16 |
| 100 lines, one paint | 1 | 30 | 31 | 31 | 30 | 81 | 30 → 31 |
| Alternating one-line scroll | 24 | 134 | 135 | 124 | 122 | 98 | 6 → 6 |
| One page | 1 | 14 | 15 | 14 | 14 | 27 | 14 → 14 |
| Repeated pages | 24 | 334 | 352 | 340 | 331 | 647 | 14 → 14 |
| Quarter-window repair | 12 | 168 | 252 | 83 | 80 | 178 | 14 → 7 |
| Dense full redraw | 12 | 194 | 204 | 198 | 180 | 323 | 17 → 15 |
| Selection endpoint changes | 100 | 15 | 17 | 17 | 17 | 59 | 1 → 1 |
| Insert/delete pairs | 100 | 432 | 438 | 382 | 369 | 279 | 5 → 4 |
| Resize/reflow | 12 | 552 | 559 | 554 | 549 | 595 | 48 → 47 |
| Sparse full redraw | 12 | 193 | 206 | 200 | 183 | 198 | 17 → 16 |
| Sparse one-line scroll | 24 | 133 | 133 | 122 | 120 | 88 | 6 → 6 |

Ranges, first-operation ticks, per-case allocation calls and all worst-case
values are retained in [measurements.json](measurements.json). A one-tick median
shift in a short batch is not evidence of a reliable gain. The selection median
is 15→17 ticks across 100 endpoint changes, with overlapping ranges and unchanged
one-tick worst operation; its code is unchanged. Batched output has the same
30-tick median, with an occasional 31-tick sample. The prior disjoint repeated-
page, dense and sparse redraw slowdowns are absent in this candidate's matched
Snow run. This is a fixture-specific result, not a promise for all workloads.

## Event path, wrapping and Finder

The existing posted-event probe records Event Manager queueing, dispatch and
final paint. Batch totals below start at dispatch (or the direct action); the
worst event-to-frame column also includes the recorded queue interval. Its fixed
matrix uses uncapped Snow; real mouse/Finder gestures use video speed. Keep these
figures separate from the headline fixture. Native keyboard scan latency and
host capture latency are not measured here.

| Six-operation batch | Production median (range) | Phase 1 median (range) | Hybrid median (range) | Worst event/action-to-frame, production → hybrid |
|---|---:|---:|---:|---:|
| Character echo | 12 (11–12) | 12 (12–12) | 11 (10–11) | 2 → 2 |
| Caret left | 13 (12–13) | 13 (12–14) | 11 (10–12) | 3 → 2 |
| Backspace within row | 10 (10–10) | 11 (8–12) | 10 (8–10) | 2 → 2 |
| Type across wrap | 54 (53–54) | 53 (53–54) | 52 (52–52) | 10 → 10 |
| Backspace across wrap | 115 (115–116) | 48 (46–49) | 44 (43–46) | 20 → 8 |
| Dense history line | 36 (36–36) | 36 (36–36) | 32 (30–33) | 6 → 6 |
| Keyboard page | 85 (84–86) | 78 (78–79) | 78 (78–78) | 15 → 14 |
| Scrollbar page action | 85 (84–86) | 79 (79–79) | 78 (78–78) | 15 → 13 |
| Large thumb-position change | 84 (84–85) | 78 (78–80) | 78 (77–78) | 15 → 13 |
| Tiny partial exposure | 96 (96–98) | 14 (13–14) | 12 (12–13) | 17 → 3 |
| Whole-window exposure | 115 (115–117) | 115 (115–116) | 114 (114–114) | 20 → 19 |
| Activation handler alone | 10 (10–10) | 15 (14–16) | 13 (13–14) | 2 → 3 |
| Resize and persist geometry | 467 (465–472) | 468 (467–473) | 467 (462–472) | 82 → 82 |
| Extend selection | 3 (3–4) | 3 (2–4) | 1 (1–3) | 1 → 1 |
| Short-row history line | 35 (35–36) | 36 (36–36) | 32 (31–32) | 6 → 6 |

Three actual Finder returns are **49/48/48** ticks; production's historical
returns were **89/90/89**, Phase 1's **49/49/49**. Production's recorded gesture
baseline has 47 incorrect grow-box pixels. Phase 1's corner repair remains
present; its correctness-only control measured 90/89/89, so the faster return
does not depend on accepting wrong pixels. Activation-handler-only cost remains
above uncorrected production (13 versus 10 ticks across six calls; worst 3
versus 2), while complete Finder returns improve. Three additional switches in
the ordinary build restore identical client pixels and accept the next command.
Resize/persistence remains the slowest event-matrix operation, worst **82 ticks**.

## First output and remaining profile costs

Fresh-launch first `echo` is **51→50 ticks** versus Phase 1, then **12/11→11/10**.
First external `cat`, after those echoes, is **54→54**, then **49/53→49/52**.
Its initial CLX load remains **28 ticks**. These are one fresh launch per side
and repeated commands, not a statistically established startup improvement.
The initial echo spends **four ticks** preparing glyphs, **27 inside paints**
and **42 before actual output after shell entry**; the latter includes pending
native startup/window work. These nested intervals overlap. Only assigning all
first-command time to CLX or all of it to rendering would be incorrect.

The matched first wide line still takes **15–16 ticks**, unchanged from
production. Existing cold glyph and shifted-plane preparation is separate from
shell execution and loading. Removing redundant warmed layout cannot remove
those initialization costs. Output-to-first-frame may also contain subsequent
command work and is not a pure rendering timer.

The separate profiling run passes 466 checks. Its nested counters show the
remaining work below; Phase 1 and Phase 2 columns reuse the accepted profiles,
with the Phase 2 column preceding the exposure follow-up. These are diagnostic
builds, not substitutes for the uninstrumented headline timings.

| Profiled work | Phase 1 | Phase 2 | Hybrid |
|---|---:|---:|---:|
| Wrapped-layout calls, 100 edit pairs | 600 | 400 | 400 |
| Complete composition, 100 edit pairs (ticks) | 143 | 122 | 110 |
| Whole draw, 100 edit pairs (ticks) | 466 | 414 | 397 |
| Retained-row comparison, 24 scrolls (ticks) | 11 | 4 | 5 |
| Native scrollbar, 24 scrolls (ticks) | 49 | 48 | 48 |
| Native glyph work, 100 edit pairs (ticks) | 96 | 97 | 96 |
| Cold glyph / shifted-plane setup, one wide line (ticks) | 4 / 4 | 4 / 4 | 4 / 4 |

These are medians, with overlapping ranges in small buckets. The new complete
composition reduction is consistent with removing duplicate prompt preparation.
The retained comparator and glyph algorithm are unchanged in this patch; their
one-tick movements are sampling variation, not new optimization claims. Native
control maintenance still consumes 48–49 ticks per 24-scroll batch. Character
editing still spends 92–99 ticks in glyph/QuickDraw row work across 100 pairs.
See [raw profile](evidence/hybrid-a-profile/results.txt) and
[phase summary](profile-summary.json). Counters overlap and must not be added.
The layout timer now encloses the shared prompt preparation; comparing its
individual tick subtotal directly with the old nested boundary would mislead.


TE32K's contiguous text/line-index model performs local paragraph/caret edits
with native pixel movement and DrawText. Core still composes/diffs a viewport,
maintains wrapped history and a block caret, and updates native controls.
Source inspection supports these distinctions; there is no instruction-level
timing breakdown of TE32K to subtract from Core's buckets. Its custom charityware
terms do not establish a compatible incorporation grant. All new code is an
independent adjustment to Core's existing routines.

## Correctness, memory and costs

- Candidate headline and profiled runs each pass **466** exact pixel/model
  checks, including every intermediate scroll/edit replay, with zero model,
  exposure or I/O errors. Cross-build comparisons check all **104,544 viewport
  pixels** in four saved scenes per baseline.
- The focused exposure run passes **450** native-reference checks across 24
  cases, including both themes, tiny/large damage, blank/sparse text, cold and
  purged storage, selected text, extended characters, alternate font, pending
  input and holes in clipping. All source allocation counters are zero; the
  protected marker and model hashes remain correct. Full-height repair improves
  **75→70** ticks per six operations, and pending-model repair **96→91**.
  Sparse/blank/Monaco-12 medians each increase by one tick with overlapping
  ranges; narrow damage has one 42-tick batch versus the earlier 38–40 range,
  with unchanged seven-tick worst repaint. Quarter-window median remains 81
  in this diagnostic build. None establishes a new repeatable slowdown, but the
  small variations are retained in [all exposure trials](exposure-summary.json).
  Selected-text exposure remains expensive: worst **50 ticks** per repair.
- **752** event assertions and **18** fresh-command assertions pass. They cover
  cursor placement, selection, wrapping, history, clipped pending output,
  native gestures and subsequent command use. The separate historical
  production grow-box failure is explicitly retained, not counted as a pass.
- All **13 host suites** pass: eleven existing terminal/geometry suites, input
  layout/continuation, and the expanded **30,000** old/new compositor/viewport
  comparisons with actual capped prompts, 7,500 empty inputs, widths 1–130 and
  unused-row canaries. These include 100,000 cursor updates, 11,844 wrap
  transitions, 8,505 geometry combinations and tracking cancellation. Sanitizer
  checks pass. No assembly changed; the earlier 532 actual-M68000 comparator
  checks are reused evidence, not newly executed tests.
- Ordinary, non-diagnostic applications pass under **single Finder and
  MultiFinder**: exactly 100 edited characters plus LF, loop cancellation with
  status **130**, the next command, and Quit to Finder. MultiFinder also passes
  three application switches with identical restored client pixels. Repeated
  batches of 12 external commands leave zero invocation-owned allocations.

The candidate headline run ends with heap **312,302→312,328**, largest block
**308,600→308,600**. The profiled run likewise gains 26 free bytes with unchanged
largest block; focused exposure ends **288,256→288,282**, largest
**284,396→284,396**. These harness checkpoints show bounded Toolbox variation,
not a transient system-heap peak measurement.

| Ordinary candidate mode | Free heap at three checkpoints | Largest block at three checkpoints |
|---|---|---|
| MultiFinder | 368196 / 368162 / 368178 | 367948 / 367948 / 367936 |
| Single Finder | 3301348 / 3301314 / 3301318 | 3301148 / 3301094 / 3301094 |

There are no new source allocation calls. Small scroll/edit cases allocate
nothing explicitly. Cold wide output retains the existing glyph-plane
allocation (24,320-byte payload; 24,328 observed including overhead), and dense
fixtures retain the existing 21,888-byte stage. Source counters exclude internal
Toolbox allocations. These buffers remain discardable with the native fallback;
this patch does not enlarge them or make a second text model.


The ordinary candidate's **CODE 1 is 288,566 bytes**: **+166** over the accepted
combined renderer, **+533** over Phase 1 and **+871** over released production.
Resource fork **444,481 bytes**; MacBinary **444,672 bytes**. Only CODE 1 changes
among resource entries. BSS remains **41,452 bytes**; minimum/preferred partition
remains **768 KiB**. The ordinary paint frame remains **6,788 bytes** and the
composition frame **164**; the factored helper uses an 8-byte local frame and
the viewport wrapper's local frame falls 140→132. These are compiler frame
observations, not a whole-program peak-stack measurement. Existing buffers and
the 5,280-byte viewport array are unchanged.

The candidate ordinary CODE SHA-256 is
`b316c936063ae886330210058bc2b84d1707a079486b90ff37cf4b4db07b6650`;
resource-fork SHA-256
`22e9c063b3aa9a16847df19562a0d4ee5e193ef98e1297efeb8dba41dc2ea1ed`.
The embedded version remains 2026111979 for these private test builds and is
not a sufficient identity. [Exact sizes](code-size.json),
[build/source/environment identities](provenance.json),
[reproduction](../../tests/terminal-hybrid/README.md).

## Limits and next integration gate

The candidate improves small updates but does not match TE32K: one-line batches
remain about **24.5%** slower (sparse rows **36.4%**), and edit-pair batches
**32.3%** slower. The first cold wide line remains 16 versus 9 ticks. Core's
repeated pages (**331 versus 647**), dense redraw (**180 versus 323**) and batched
output (**30 versus 81**) retain substantial advantages. Do not present these
batch values as interactive frame latency. Selection, history, cursor, wrapping,
cancellation and native low-memory fallbacks remain correctness requirements.

Before integration, separately authorize a stock 8 MHz SE / 4 MB / System 6.0.8
comparison of production, accepted start and this exact candidate: first/repeat
typing and output, both scroll directions, boundary Backspace, held arrows/thumb
drag, page/dense/batched output, small/medium/full exposure, selection, Finder
returns and resize. Record guest clocks, pixels, free/largest heap and cancellation
under the same geometry, with control/capture traffic excluded from timing.
Repeat both ordinary Finder modes where available. The earlier hardware run
showed a resize slowdown for the prior combined candidate; Snow improvements do
not close that physical acceptance item. Do not restart serial testing here.

Dev main already contains Phase 1, Phase 2 and the medium-exposure correction.
The eventual integration review should therefore take only this new runtime
delta plus its focused tests/evidence, preserving newer work; do not reapply the
Scroll experiment or remerge every historical tree. No merge, push, release,
canonical update, or physical deployment is performed by this task.

The cross-tree preservation check confirms the other 35 worktrees' heads,
tracked diffs, status and recorded renderer hashes remain unchanged. The candidate
is complete and stopped here, without automatic integration or publication.
