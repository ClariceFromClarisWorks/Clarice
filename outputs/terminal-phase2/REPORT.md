# Terminal performance Phase 2 — small updates

**Subsequent authorised follow-up:** the medium-exposure regression is fixed by
`ad1fb0f`, measured at **252 → 83 guest ticks** for 12 updates. See the
[follow-up acceptance report](../terminal-exposure/REPORT.md). The original
Phase 2 measurements below remain unchanged as historical evidence.

27 November 2026. **Investigation complete; local branch only.** Product change
`7e75b4ed92af4944cdb85fb387d3d7b7a6b7c01b` on
`codex/terminal-phase2-20261127`. It builds on Phase 1 `02fb74f` and reuses the
original comparison harness/evidence from `2fb2b27` (local cherry-pick `3cebb14`).
The profiling baseline is `ef772c6`; its ordinary CODE 1 exactly reproduces
Phase 1. Production main, released assets and physical hardware were untouched.
Nothing was pushed, packaged for publication or deployed.

**Result:** matched insert/delete pairs fell **438 → 386 ticks (11.9%)**;
alternating one-line scrolling fell **134 → 124 (7.5%)**, and sparse one-line
scrolling **133 → 123 (7.5%)**. Page scrolling, dense redraw and batched output
retain their advantages. Worst individual edit pair fell from **5 to 4 ticks**.
First-output glyph preparation remains a separate cost. A pre-existing Phase 1
medium-exposure regression is documented below, not concealed by the small-update
improvements.

## Measured causes and correction

The separate profiling runs measure guest ticks inside the real model and
rendering functions. Nested counters overlap and must not be summed. Sub-tick
work can sample as zero. [Before profile](evidence/baseline-profile/results.txt)
and [after profile](evidence/candidate-profile/results.txt).

1. **Editing rebuilt unnecessary state.** For 100 insert/delete pairs, Core
   calculated the wrapped viewport **600 times**: bulk-render admission, normal
   composition and scrollbar maintenance. The bulk renderer cannot accept live
   editable input because the prompt is in view. Rejecting that case before
   calculating its layout reduces this to **400** calls. Layout samples fell
   from **79–84 to 54–61 ticks**. Each compositor also cleared all 40 available
   rows. Clearing only the displayed rows avoids **2,112 bytes of writes per
   24-row paint**; history/clear samples fell from **59–63 to 38–43 ticks**.
   The visible model, full-width row metadata and stack buffer size are unchanged.
2. **Upward one-line scrolling used a byte comparison for retained rows.**
   The already-used 68000 fixed-row comparator performs this check in native
   longwords. Its samples fell from **10–12 to 2–4 ticks** per alternating
   24-scroll batch (12 upward checks). Both row arrays are explicitly even
   aligned. It checks padding and line-ending metadata as well as characters;
   a mismatch conservatively takes the existing fallback. Visibility, selection
   and caret guards remain in place.
3. **Remaining work is measurable.** A 24-scroll batch still spends about
   **48–50 ticks** updating the offscreen native scrollbar. A 100-pair edit batch
   still spends **94–98 ticks** in row glyph/QuickDraw work and **31–35** presenting
   rows. Core composes and compares a terminal viewport and paints a block caret;
   TE32K updates its document paragraph/caret. These are source-backed differences
   consistent with the measurements, not a separately timed breakdown of TE32K.
   Core remains slower than TE32K's **98-tick** scroll batch and **279-tick** edit
   batch. This phase narrows that gap rather than claiming parity.

The requirement was to eliminate repeated small-update work. The reusable
alternatives were already present: bounded visible-row composition, the existing
dense-path eligibility guards and the existing native comparator. The correction
adds no loader, abstraction or resident cache. It costs **67 code bytes**, adds
no allocation or stack buffer, and was measured as complete operations. It uses
no TE32K implementation code; the original comparison's licensing boundary stands.

## Matched System 6 Snow benchmarks

These are **emulator results**, not physical SE measurements. Both sides use
System 6.0.8, Snow's Plus/68000 model, 4 MiB, no FPU, 512×342 monochrome, Monaco 9,
6×11 cells, 66×24, and 128 retained history rows. The System file is 6.0.8;
`SysEnvirons` reports `0607`. The matched comparison runs use normal-video speed.
The original fixtures, font origin and real covering-window operation are retained.

Each cell gives the median and range of **three prepared-state trials** in guest
ticks (approximately 60 Hz). Setup, fixture generation, evidence writes, host
captures and reference redraws are outside timing. Timed operations include
model updates, drawing and scrollbar maintenance. Optional renderer buffers are
disposed between cases. This is not three cold OS boots. The final column is the
worst individual operation across all three trials; an edit operation is one
insert/delete pair. [Raw baseline](evidence/baseline/results.txt),
[raw candidate](evidence/candidate/results.txt), [machine-readable results](measurements.json).

| Operation | Count | Before ticks | After ticks | Worst before → after |
|---|---:|---:|---:|---:|
| Initial 24 lines | 1 | 24 (24–25) | 24 (24–24) | 25 → 24 |
| First appended line, cold renderer | 1 | 16 (15–16) | 15 (15–16) | 16 → 16 |
| Append 100 lines, paint each | 100 | 781 (781–783) | 774 (768–774) | 16 → 16 |
| Append 100 lines, paint once | 1 | 31 (31–31) | 30 (30–31) | 31 → 31 |
| One-line scroll, alternating | 24 | 134 (134–135) | 124 (123–124) | 6 → 6 |
| One page | 1 | 15 (14–15) | 15 (15–15) | 15 → 15 |
| Repeated pages | 24 | 351 (351–352) | 349 (349–349) | 15 → 15 |
| Quarter-window exposure | 12 | 252 (252–261) | 252 (252–253) | 22 → 22 |
| Dense full redraw | 12 | 203 (203–204) | 201 (201–202) | 17 → 17 |
| Selection endpoint change | 100 | 16 (15–19) | 16 (15–17) | 1 → 1 |
| One-character insert/delete | 100 pairs | 438 (437–438) | 386 (383–386) | 5 → 4 |
| Resize/reflow | 12 | 560 (559–560) | 558 (558–558) | 48 → 47 |
| Sparse full redraw | 12 | 207 (206–207) | 206 (205–206) | 18 → 18 |
| Sparse one-line scroll | 24 | 133 (132–133) | 123 (122–123) | 6 → 6 |

Core's after values remain well below the prior matched TE32K **647** for repeated
pages, **323** for dense redraw, and **81** for batched 100-line output. Small
one-tick differences in other cases should not be promoted as reliable gains.

## Event-to-framebuffer and Finder checks

The existing Phase 1 probe posts keys, receives them through the Event Manager,
dispatches through Core and paints before stopping the guest clock. It includes
the queued-event interval and verifies the resulting model/pixels. It exercises
the same handlers, but is not a measurement of physical keyboard scan latency or
the ordinary main loop under a saturated 32-event queue. Real Finder gestures
use native suspend/resume, activation and update events. Automated matrices run
at fixed uncapped speed; actual gestures use video speed. These values are kept
separate from the matched comparison above. [Before](evidence/events-before/results.txt)
and [after](evidence/events-after/results.txt).

| Event/action | Samples per trial | Median ticks before → after | Worst before → after |
|---|---:|---:|---:|
| Character echo | 6 | 12 → 10 | 2 → 2 |
| Caret left | 6 | 13 → 12 | 3 → 2 |
| Backspace within a row | 6 | 11 → 9 | 2 → 2 |
| Type across a wrap | 6 | 53 → 53 | 10 → 10 |
| Backspace across a wrap | 6 | 48 → 46 | 9 → 8 |
| Dense history arrow | 6 | 36 → 33 | 6 → 6 |
| Keyboard page | 6 | 78 → 78 | 14 → 14 |
| Partial exposure inside one row | 6 | 14 → 14 | 3 → 3 |
| Full exposure | 6 | 115 → 116 | 20 → 20 |
| Resize including saved geometry | 6 | 468 → 466 | 82 → 82 |

Three real Finder returns were **49/49/49 → 49/49/49 ticks**, including the last
restoration paint. Exact final pixels and subsequent keyboard use passed. The
worst measured operation remains resize/persistence at **82 ticks**, not typing.
The normal application's three additional Finder switches restored identical
client-area pixel hashes. Host capture times are never Macintosh rendering times.

## First command output and loading

The cold-renderer probe separates the echo of the submitted command, shell
execution, first actual output write, first output paint and final frame. It also
reads Core's existing CLX timing counters. The small `echo` output's first pass
cost **15 → 15 ticks** event-to-final-frame; subsequent passes were **12/11 →
12/11**. Native glyph extraction accounts for **four ticks** on the first pass.
The 62-character append fixture additionally prepares shifted glyph planes in
**four to five ticks**, explaining much of its **15–16-tick** first paint.

For `cat /tmp/p2-text`, the warmed-harness first passes were **68 → 70 ticks**;
repeat passes **66/66 → 69/66**. CLX loading alone was **34–36 ticks** before and
**34–35** after; first actual output arrived about **59–60 ticks** after shell
entry. This small sample does **not** establish a first-command speed gain or
exclude a small regression. The improved editing path does not remove glyph
initialization, shell/HFS work or external loading. The first-output-to-frame
interval can include remaining command work; it is not pure rendering time.

Fresh-launch observations are recorded separately in
[first-before](evidence/first-before/results.txt) and
[first-after](evidence/first-after/results.txt). They retain the real startup scene,
run no preparatory shell command, and preload only the disposable cat data file
on the host. First `echo` costs **51 → 50 ticks**, then **12/11 → 12/11**. The
first external `cat`, following those echoes, costs **54 → 55**, then
**49/53 → 50/52**; its first CLX load is **28 → 28** ticks. These are one fresh
launch per side, not a statistically established speed change.

This probe posts Return at the first diagnostic entry before the ordinary idle
loop. Pending native startup/window events can run during the command. For the
first echo, **27 → 28** ticks are accumulated inside paints, overlapping the
**43 → 42** ticks to first output after shell entry. Only four ticks are glyph
initialization, and there is no CLX load. Thus the remaining first-command cost
cannot all be assigned to glyph preparation or external loading. Later repeated
commands use the prepared five-line scene. These launch observations, the warmed
renderer-reset experiment and application startup time are distinct measurements.

## Correctness, cancellation and memory acceptance

- **466 exact pixel checks per matched run**, before and after, with zero model,
  exposure or I/O errors. Every intermediate operation is replayed against a full
  redraw. Separate profiled runs also pass 466 checks each. Four saved before/after
  scenes match all **104,544 text-viewport pixels** apiece.
- **752 guest assertions per event run** pass, including both themes, selection,
  wrapping/unwrapping, clipped pending input, disconnected damage with a protected
  hole, editor restoration and native extended-character fallback.
- The eleven existing Phase 1 host suites pass, plus the existing input-layout
  suite and **30,000 pre/post compositor comparisons** with unused-row canaries.
  The reused comparator passes **532 actual M68000 execution tests**, covering
  every differing byte, both even alignments, ABI preservation and read bounds.
  [Host results](evidence/host.txt), [comparator](evidence/comparator.txt).
  Initial missing scratch-directory failures are retained in
  [preflight](evidence/host-preflight.txt); the unrelated legacy native-glyph host
  harness was not counted as an executed acceptance suite. Real glyph pixels are
  checked in Snow.
- Ordinary, non-diagnostic builds pass under **single Finder and MultiFinder**:
  exactly 100 edited characters plus LF, Command-period loop cancellation with
  status **130**, the next command, and Quit to Finder. No command allocations
  remain after successive batches of 12 external commands.
  [MultiFinder](evidence/normal-multi.txt), [single Finder](evidence/normal-single.txt).

There are **no new allocations**. The matched small scroll/edit cases retain zero
explicit allocation calls. First cold wide output still allocates the existing
24,320-byte glyph-plane handle (24,328 bytes including observed overhead). Dense
fixtures still use the existing 21,888-byte staging handle. Source allocation
counters exclude Toolbox internals and are not a claim of transient system-heap
peak measurement. Invocation-owned peak/cleanup and free/largest heap values
are recorded separately.

Both matched runs finish with **26 more free bytes** than their starting
checkpoint and an unchanged **308,600-byte** largest block. Normal MultiFinder
checkpoints have **368,616 / 368,590 / 368,598 bytes** free and largest blocks
**368,376 / 368,376 / 368,364**. Single Finder has
**3,301,818 / 3,301,796 / 3,301,800** free; the largest block falls 74 bytes after
the first batch and holds at **3,301,564** after the second. These show bounded
Toolbox variations in the exercised runs, not accumulating command allocations.

## Code size and exact identities

Ordinary CODE 1 is **288,033 → 288,100 bytes (+67)**. MacBinary stays **444,160
bytes** because of padding. BSS stays **41,452 bytes**, the existing viewport
stack array remains **5,280 bytes**, and the requested minimum/preferred partition
remains **768 KiB**. Only CODE 1 differs among resource entries. No independent
utility or runtime contract changes. [Resource sizes/hashes](evidence/code-size.json).

The accepted ordinary guest-test MacBinary SHA-256 is
`f3293406cfd0ce4b0e849eb96a22aa926348fd3bd3bc939e3fe19985e669e7e3`;
CODE 1 SHA-256 is
`ca1c6cfeb65c5ce6b633d97abe1a08133609c15dec1f93054cb181bf260aff4a`.
The final rebuild, after guarding the optional profiling-header include, has
MacBinary SHA-256
`700f83a98ec1b9840eca2f4acaa6d63cda27023118a2eba31cb0590e7a78b766`.
Its complete data/resource forks match the accepted HFS application readback
exactly; regenerated MacBinary header metadata accounts for the different hash.
The embedded build label remains **2026111979**. That label alone does not identify
these private experiments: use the commit, build mode and hashes in
[provenance](provenance.json). There is no deployed hardware/package identity.

## Regressions, limitations and integration recommendation

No matched Phase 2 benchmark median shows a slowdown. Tiny-exposure/full-exposure
event samples vary by a tick or two; fresh/first-output measurements are separately
reported rather than declared improved. Core still trails TE32K for small edits
and one-line scrolling. Scrollbar maintenance, viewport composition/diffing and
cold glyph/plane initialization remain measured costs.

**Existing Phase 1 exposure tradeoff:** `2fb2b27` measured the quarter-window case
at **169 ticks** for Core. Adding Phase 1 gives **252**, unchanged by this phase.
The profile shows **168 row blits per 12 exposures**: the bounded damage path
paints 14 rows individually through native text drawing instead of using the dense
staging path. Phase 1's one-row exposure gain remains intact. Medium dense
exposure therefore needs a measured selection between these existing paths;
blindly choosing full staging can penalize sparse text and cold buffers. That
policy change is left explicit for review rather than hidden in this correction.

Recommend reviewing the three localized production changes in **`7e75b4e`** for
integration on top of the accepted Phase 1 work. Keep the comparison and opt-in
profiling harness separate from the release build. Review the inherited exposure
tradeoff before promoting the combined branch. Physical SE validation remains a
separate, explicitly authorized step; no hardware acceptance is claimed here.
Reproduction is described in [the harness notes](../../tests/terminal-phase2/README.md).
**Stop after Phase 2.**
