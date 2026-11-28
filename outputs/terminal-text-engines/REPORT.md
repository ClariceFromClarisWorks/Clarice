# TextView and WASTE reuse investigation

28 November 2026. Review of Clarice **c97d6f3** on
`codex/terminal-phase2-20261127`. Source and evidence review only; no runtime
implementation, merge, push, publication or physical Macintosh access.

## Result

There are useful techniques, but **no additional performance gain has yet been
measured**. TextView is the practical licensed donor for a small, separable
adaptation. WASTE supplies a useful incremental-layout reference, but its
reviewed versions require System 7 and have licensing restrictions that prevent
treating the source as freely incorporable into Clarice's GPL-2.0-only code.
Neither is a justified replacement for Clarice's renderer or history storage.

The smallest next experiment is to share one paint's input-layout result with
scrollbar maintenance, then measure whether longer editable input benefits from
recalculating only the affected suffix. Preserve the current page/dense compositor,
row buffer, cursor, selection, scrollback, clipping and cancellation paths.
This is a recommendation for review, not an implemented candidate.

## Sources, permissions and credit

Exact archive and inspected-file SHA-256 identities are in
[sources.json](sources.json). Original files and separate readable conversions
remain in the ignored `work/text-engines` research directory. No upstream source
is added to Clarice's tracked runtime or redistributed by this report.

### TextView

Reviewed [jcs/textview](https://amendhub.com/jcs/textview) at amendment **95**,
17 November 2026, including all six core source/header files and the example's
utility files. This is the classic Macintosh, read-only text/image viewer, not a
modern macOS text editor. Joshua Stein links this project from his
[System 6 development series](https://jcs.org/2026/11/25/detritus).
System 6 suitability is supported by that context and source inspection;
this review did not compile or execute TextView on System 6.

The core files carry **joshua stein** copyright notices and the ISC-style
permission/disclaimer: 2023–2024 in most files, 2026 in `tv_select.c`.
These allow copying, modification and distribution with the original notices
retained. [Core notice](https://amendhub.com/jcs/textview/files/textview.c).
The [FSF identifies ISC as GPL-compatible](https://www.gnu.org/licenses/license-list.html#ISC).
A future adapted function should preserve its exact notice, identify the upstream
file/amendment, distinguish Clarice's changes, and include the licence in shipped
notices. Credit Joshua Stein in the adaptation and project acknowledgements.

Do not assume every example file has identical terms. `main.c` has no explicit
file-level grant. `util.c` also credits **Todd C. Miller** and **the Regents of
the University of California**, and its case-insensitive string functions carry
separate BSD-style conditions. Preserve the applicable notices if any such code
is adopted; importing that utility collection is unnecessary for this task.
[Utility notices](https://amendhub.com/jcs/textview/files/util.c).

### WASTE

Reviewed **WASTE 1.3**, January 1998, from the
[author-submitted Info-Mac distribution](https://www.nic.funet.fi/pub/mac/info-mac/_Development/lib/waste-13.hqx),
and the primary introduction/header included in the
[archived WASTE 2.0 package](https://www.macintoshrepository.org/2141-waste-2).
The latter's SHA-1 matches the archive listing. Its introduction calls it a beta
release; do not infer a later release's terms. The 2.0 package contains libraries,
headers and demo sources, **not the engine implementation**. Algorithm inspection
below is of 1.3, not an assertion about uninspected 2.x source.
The old Merzwaren link supplied by Wikipedia redirected to unrelated content;
it was not used as authority. [Dan Crevier's historical WASTE page](https://www.boingo.org/waste/)
helped locate the original distribution.

Credit **Marco Piovanelli**, WASTE's author, and **Dan Crevier**, credited in the
1.3 source for the original Pascal-to-C port. The documentation also credits
**Jonathan Kew** for bidirectional support and **John C. Daub** for the C demo;
retain relevant contributor notices if those components ever become usable.

The 1.3 manual, pages 1 and 43, requires **System 7.0+** and specifies custom
terms: author credit, notification, a right to request a complimentary product
copy, and restrictions on non-network distribution of the package. This is not
an established GPL-compatible grant. The 2.0 introduction requires **System
7.1+**; its source licence expressly restricts redistribution of original or
modified source. Its no-cost binary/freeware provisions do not remove that
restriction. **Crediting the author alone does not clear WASTE code reuse.**
No author was contacted, fee paid, or permission presumed.

## TextView source comparison

Line references below use the downloaded files with CR converted to LF. They
identify the inspected revision, even if the public default later changes.

| Technique and source | Clarice equivalent and decision |
|---|---|
| `TVCalcLinesLocked`, `tv_layout.c:131`: resume at dirty chunks near the end; preserve completed layout. `TVAutoCalc`, `textview.c:193`, batches append layout/redraw. | Clarice already stores completed wrapped history and batches output. Its remaining editable-input preparation still scans the command. Useful data-flow principle; copying TextView's slabs/chunks would add a second architecture. |
| `TVFindInRectLocked`, `tv_layout.c:392`: find the first intersecting line and stop at the view boundary. `TVLineForY` / `TVLineForOffset`, lines 518/544, use binary search. | Fixed-height Clarice rows are directly addressable, and partial exposure already limits rows. Binary search is not an improvement over direct row indexing. Keep the measured exposure path. |
| `TVCharWidth`, `tv_layout.c:493`, caches widths; `TVFindStyle`, `tv_store.c:281`, reuses matching font metrics. | Clarice's `font_layout` measures the font on changes, then uses fixed cell dimensions and existing glyph data. There is no repeated per-character `CharWidth` call in the matched typing/scroll path to eliminate. The earlier port-setter trial was already rejected for negligible gain. |
| `TVScrollLocked`, `tv_draw.c:400`, moves pixels with `ScrollRect` and redraws the vacated strip; page-sized moves redraw. | Clarice already uses clipped `CopyBits`, prepares the incoming row before movement, and avoids `ScrollRect`'s exposed-area erase. Copying this function would reintroduce temporary regions and a different presentation sequence, with no demonstrated saving. |
| `TVUpdateScrollbar`, `tv_draw.c:23`, directly updates control bounds before setting the value, with special handling for endpoints. | Relevant to avoiding duplicate native control redraws when range/value change together. Clarice already skips unchanged range/value and preserves an offscreen control strip. TextView's code still calls the value setter and can allocate a region/update the control; it does **not** prove a faster one-line scroll. Do not copy its control-record writes as an assumed safe optimisation. |
| `TVUseCanvas` / `TVRevealCanvas`, `tv_draw.c:456/479`, nest drawing and optionally present a canvas. | `USE_CANVAS` is disabled in the reviewed header. When enabled, it adds a persistent bitmap and copies the full view on reveal. Clarice already batches and uses an existing row/dense stage. Adding this buffer violates the current focused scope and has no measured benefit. |

TextView has no insert/delete editor API to transplant. Its slab allocation is
suited to large styled documents, but adopting the engine would initially allocate
an 8 KiB text slab, 512 line records, style/chunk slabs and a view record. These
are source-level allocation quantities, **not measured guest memory or a code-size
estimate**. A borrowed narrow algorithm need not inherit them.

## WASTE source comparison

- **Incremental reflow:** `_WERecalBreaks`, `WELineLayout.c:211`, starts at the
  preceding affected line, passes the modified range, and stops when the next
  line boundary converges with the old layout. `_WERedraw`,
  `WELowLevelEditing.c:294`, uses the affected range and old/new text height to
  determine redraw coverage. This is useful for Clarice's longer wrapped input.
  Clarice wraps at fixed cells rather than WASTE's styled word breaks: copy neither
  the word-break semantics nor its line/style tables. The existing committed rows
  can supply comparison evidence for a future bounded adaptation.
- **Scroll/exposure:** `WEScroll`, `WESelecting.c:2107`, hides the caret, moves
  pixels, repairs the exposed region, and handles selection outlines. It allocates
  a temporary region. Clarice already has guarded pixel movement and cursor/
  selection fallbacks, so this is corroborating design evidence, not a new speedup.
- **Flicker-free row drawing:** `_WEDrawLines`, `WEDrawing.c:689`, can draw each
  line offscreen and copy it to the display. It uses `GetGWorld`, `NewGWorld`,
  pixel locking and related services. Clarice already implements the useful
  presentation principle with its System 6 monochrome row buffer. Importing
  WASTE's machinery creates compatibility/adaptation work without a proven gain.
- **Batching:** `weFInhibitRecal` / `weFInhibitRedraw` separate editing, layout and
  presentation. Clarice's batching already wins the accepted comparison; maintain
  it rather than adding a second dispatch/hook layer.

## Remaining opportunities, ranked

**1. Share layout within a paint — smallest experiment.**
`compose_input_rows` (`src/app.c:194`) computes prompt, input extent and viewport.
After drawing, `paint_window` calls `sync_history_bar`, whose `scroll_limit`
calls `viewport_live_first` and can format/scan the same input again. Even an
unchanged bar does that work before returning. Pass only the needed local result
through the existing paint path; retain fallbacks for other compositors,
scrollback/clamping, wrapped input, active output and forced/partial redraw.
No upstream code, persistent cache or allocation is needed. Instrument this
boundary before changing it. Native Toolbox calls cannot remove duplicated
application layout work.

**2. Bound editable-input work — larger, conditional opportunity.**
`input_position` walks a prefix of the input, and composition overlays the entire
prompt/input each time. Consider computing extent/cursor together and preparing
from the first affected row, stopping only after unchanged layout is established.
Avoid a new line-index buffer. End edits, middle edits, explicit newlines, prompt
changes, history recall, completion and viewport changes need separate guards.
WASTE is credited as algorithmic evidence; its implementation is not copied.
This may help long commands substantially more than the tiny matched edit case.

**3. Scrollbar presentation — profile, do not assume.**
The prior inclusive scrollbar counter is roughly 48–50 ticks per 24 scrolls.
Separate layout, native control drawing, port/region setup and final copy before
selecting a change. The logical value must stay exact even when two values map
to the same thumb pixels. Preserve pressed arrows, range changes, partial clips,
activation and native controls. The prior changed-scanline copy experiment was
already rejected; do not repeat it merely because TextView has a scrollbar helper.
The entire counter is not removable overhead or the measured TE32K difference.

**Do not pursue here:** another text store/renderer, permanent full-view canvas,
imported styled-text/WorldScript machinery, new width caches, repeated font-setter
trials, or unsafe omission of retained-row/pixel correctness guards. Neither
source establishes a better cold-output glyph initialisation strategy.

## Evidence and proposed acceptance

These are the **existing** matched c97d6f3 System 6 Snow medians, not new engine
benchmarks. Complete-operation guest ticks at 60 Hz; normal video, 66×24 Monaco 9.

| Operation | Clarice | TE32K | Remaining comparison |
|---|---:|---:|---|
| 100 insert/delete pairs | 287 | 279 | Clarice takes 2.9% longer |
| 24 dense one-line scrolls | 110 | 98 | 12.2% longer |
| 24 sparse one-line scrolls | 110 | 88 | 25% longer |
| 24 page scrolls | 329 | 647 | Clarice advantage to preserve |
| 12 dense redraws | 180 | 323 | Clarice advantage to preserve |
| 100 output lines, one paint | 30 | 81 | Clarice advantage to preserve |

The earlier instrumented preparation trial still records 400 layout-phase entries
for 200 edit paints. Its nested counters overlap; they are neither a sum of
independent costs nor a prediction of savings. See the
[accepted report and raw evidence](../terminal-hybrid/close-gap/REPORT.md).
No TextView/WASTE timing, parity with TE32K, or physical-SE speedup is claimed.

For an authorised follow-up, test the shared-layout change first against c97d6f3.
Use the existing matched insert/delete and dense/sparse line-scroll fixtures,
plus editing below history, long/wrapped input and actual keyboard events.
Then retain the page/dense/batch and medium-exposure checks, native-reference
pixels, selection/cursor/history guards, Finder activation/resizing, cancellation
and command recovery, and single Finder/MultiFinder heap cleanup. Record medians,
first/worst ticks, allocations, normal CODE/BSS/stack costs. Reject changes whose
complete-operation benefit is within noise or compromises large updates.
Keep production and hardware unchanged until separately authorised acceptance.

## Validation and cost of this review

Source archives extracted; original BinHex payload CRC checks passed. WASTE 2.0
archive SHA-1 matched its listing. Core TextView notices and WASTE requirements/
licensing were inspected, including rendered 1.3 manual pages 1 and 43. Source
identities are recorded, and Clarice runtime hashes remain those of c97d6f3.
Only this report, provenance and the isolated current-state entry change.
**Runtime CODE/RAM/allocation delta: zero.** No build, host regression suite,
Snow run or hardware test was performed for this documentation-only review.
Stop after the investigation; no automatic implementation or integration.
