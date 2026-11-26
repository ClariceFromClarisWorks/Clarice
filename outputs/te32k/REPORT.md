# TE32K and Clarice terminal comparison

Investigation date: 27 November 2026 (Australia/Adelaide).
Isolated branch: `codex/te32k-comparison-20261127`, based on Clarice `0c61cd6`.
Production main, release worktrees, shared Snow infrastructure and physical
Macintosh hardware were not changed or accessed. The earlier serial/SE work
remains paused. This report does not authorise a renderer replacement.

**Completed: TE32K is faster for small scrolls and character edits; Core is
faster for page scrolling, dense redraws, selection changes and batched output.**
A single append with cold Core glyph data also favours TE32K, but sustained
per-line output favours Core after that setup is paid. This supports targeted
work on Core's first response and small updates, not replacing its renderer.

The accepted matrix contains 84 timed batches (14 cases × 3 trials × 2 engines),
466 pixel checks per engine, matching text models, and zero recorded I/O errors.
A TE32K-only 40,319-byte document check also passes. These are Snow results.

## Sources and provenance

The supplied [Info-Mac archive](https://ftp.funet.fi/index/files/Historical/pub/index/mac/info-mac/_Development/src/te32k-12a-c.hqx)
contains C source, headers, documentation, demo source/resources, and historical
68k/PPC objects. The source identifies Roy Wood's version 1.2 and Michael J.
Lowe's 1.2a changes dated 11 January 1994. The archive submission is dated
21 July 1994 and says Wood permitted Lowe's interim release. The older source
date literally says “32 December 1992”; that is an archival typo, not a valid
release date. Hashes and exact tested binary identities are in
[`provenance.json`](provenance.json).

The documentation calls the code free of charge, invites modifications and
sharing improvements, and requires a $1 donation to the World Wildlife Fund
for each sold copy of software incorporating it. These are custom charityware
terms, not an identified permissive licence. This investigation does not infer
unconditional redistribution or compatibility with Clarice's other licences.
Historical source and compiled TE32K/Liteline applications remain in the private
external directory `/Users/williamprestwich/Documents/TE32K-Research-20261127`.
The repository contains original harnesses and findings only.

For the current Retro68/Multiversal compiler, the adapter supplies the missing
Scrap header, a correctly sized 128-bit KeyMap and pointer conversion, and maps
GetCaretTime to the native low-memory accessor exposed by these headers. Source
text is converted from MacRoman/CR to UTF-8/LF; the pilcrow literal retains its
original MacRoman byte through an octal escape. The historical file uses GNU89
for old implicit-int definitions. No engine algorithm was changed.

System 6 compatibility is established for the exercised paths by native guest
execution, rather than inferred solely from historical descriptions. The boot
System's `vers` resources identify **6.0.8**; SysEnvirons reports **0x0607**.
Both values are recorded, rather than treating the reported word as the disk
version. This is a monochrome Plus-ROM Snow configuration, not physical SE
acceptance and not validation of every TE32K API or colour-only feature.

## Exact experimental build identities

No installer/update package was deployed. The diagnostic Core retains the base
metadata build **2026111979**; its executable hash, not that reused number,
identifies this experimental application. Both old and corrected binaries are
retained privately; full source-input and binary hashes accompany this report.

| Executable | Bytes | SHA-256 |
|---|---:|---|
| Main TE32K | 65,152 | `8b9091f1f08660cc4852eb942ae8f448b77987d3fa4b54d26854a46c66c2cded` |
| Main Core | 449,536 | `f3e4a8c1ba71fdeb68c345527bb3d35d2156787bfba95152d8e9562b0ffeece7` |
| Corrected/focused TE32K | 66,176 | `33fce54b5b0d911f7d5184f23b4159a532f8e78bc8b0a37688233c3c401d7702` |
| Corrected/focused Core | 449,920 | `bfa04b1fdf8b9125404d193ff4dce5cd369fe4e39943a1f965d92dd360ba2dd2` |

Compiler/container identity is pinned in the harness. The main and corrected
runs have separately recorded input hashes; the final harness defaults to the
complete corrected matrix and supports a focused rerun. The raw main log retains
superseded rows for audit, and the analyser explicitly excludes them.

## What the source actually does

Line references below are to the normalised 1.2a files retained outside Clarice.

| Area | Source-confirmed mechanism | Cost or limitation |
|---|---|---|
| Text storage | One movable handle holds contiguous bytes; a second holds `TE32KRec`, 256 cached character widths and trailing 32-bit line offsets. `TE32K.h`; C 297–375. | No gap buffer, rope or per-line objects. Middle insertion moves the suffix. One font/face/size applies to the document; there is no styled-run model. |
| Layout | `TE32KCalText` scans the text, counts CR/LF and tabs, caches visual line starts, and rewinds to spaces for word wrapping. C 388–500. | Whole-document work after wholesale replacement or resize. Terminal hard-wrap semantics differ. |
| Visible lookup | Update obtains the first/last visible row from vertical coordinates divided by line height, then indexes `lineStarts`. Offset-to-line lookup uses a halving search. C 180–223, 570–700. | Scrolling does not rescan the document from its beginning. Clarice already has constant-time row lookup. |
| Scroll | Offset the destination/selection, use native `ScrollRect`, then redraw the exposed region's bounding box. C 707–761. | Two temporary regions per ordinary inactive scroll/update in this harness. The signed OR-based size test is not a general absolute-distance fallback test. |
| Redraw/clipping | Round vertical damage to line boundaries, intersect the view, erase that area and DrawText visible runs; tabs split runs. Save/restore native clip and font state. C 570–700. | No full-window backing bitmap. Bounding-box damage may include more than a complex region needs, while native visibility still clips painting. |
| Font work | Cache 256 `CharWidth` values and metrics when the font changes. C 69–115. | Avoids repeated Toolbox width calls during layout. Clarice already caches fixed-cell/font information and additionally has optimised glyph composition. |
| Caret | XOR a thin vertical caret with saved pen/clip state; caller-driven Idle handles blinking. C 227–281, 766–806. | NewRgn/DisposeRgn on caret paints. Core uses a cell/block caret; visual semantics differ. |
| Selection | Coordinate-to-offset walks widths within one indexed row. Region XOR highlights ranges; SetSelect removes old and paints new highlights. C 810–1150, 1446–1486. | Actual mouse tracking can extend ranges incrementally; this benchmark uses programmatic fixed-anchor range changes, not a claim about drag-loop speed. |
| Insert/delete | Move the contiguous suffix with native BlockMoveData, adjust following offsets, recalculate affected paragraphs and scroll/redraw changed pixels. C 1564–1748, 1828–2550, 2661–2920. | Local painting is economical; text and index maintenance can still be linear in the suffix. |
| Allocation | Initial text slack 256 bytes, line-index growth in roughly 32-entry chunks; SetText allocates a replacement handle; update/selection/caret allocate temporary regions. | No claim of allocation-free editing. Error exits are not a uniform transactional editing contract. |
| Events | The engine does not own the application loop. The demo calls SystemTask, GetNextEvent, idle handling and window handlers; click tracking invokes an optional callback. `main.c` 104–146, `windows.c` 580–611/812. | Application scheduling and repaint policy remain separate performance variables. The demo is not evidence of an optimal modern event loop. |
| Assembly | The engine is C with `register` hints and a segment pragma. It relies on native QuickDraw/Memory Manager routines. | No handwritten 68000 renderer was found in this source. Core already uses measured 68000 routines. |

One source-level hazard affects straightforward terminal-style append:
TE32KInsert starts searching inserted newline positions at insertion+1, and its
inner scan has no text-end bound (C 1684–1695). A leading CR can therefore be
skipped. The benchmark avoids that case through the public Return-key API,
then inserts the remaining text. Activation, Return, deactivation, insertion,
selection-following and scrollbar work are all included in its append timing.
This is a documented harness adaptation, not a silent source fix or a claim
that all historical insert cases are safe.

## Matched measurements

The pinned Retro68 container and private Snow frontend are identified in
[`tests/te32k/README.md`](../../tests/te32k/README.md). Both applications target
68000 at `-Os`, monochrome 512×342, 4 MB guest RAM, Monaco 9, 6×11 cells and a
66×24 viewport. Each requests the same 768 KiB application partition and 64 KiB
stack reserve. Both use ordinary native scrollbars. Core's existing native,
prepared-scroll, dense compositor and glyph paths remain enabled.

Timings are **guest 60 Hz ticks at normal Snow video speed**. They include
model mutation/layout, painting and scrollbar maintenance for the operation.
They exclude fixture generation, screenshot checks, disk logging and window
cover/uncover setup. They do not include shell parsing, command loading,
application launch, network transport or queue-to-event latency. Two independent
emulators used separate cloned disks; no shared image was mounted live.

The dense fixture has 62 ASCII characters per line: 24 lines = 1,511 bytes;
100 lines = 6,299 bytes. Append starts at 24 lines and ends at 25 or 124. Resize
uses 48 unbroken logical lines, alternating 66 and 50 columns, so both engines
can retain the complete text. The page step is 23 rows, preserving one row of
overlap; repeated scrolling alternates direction. The edit task inserts then
deletes one character in the middle of a 40-character command line, including
both paints. Selection changes a fixed anchor's endpoint on the first row.
Supplementary sparse cases vary line lengths from 7 to 56 characters.

| Workload (batch) | TE32K ticks: trials 1 / 2 / 3 | Core ticks: trials 1 / 2 / 3 | Median TE32K/Core |
|---|---:|---:|---:|
| initial24 (1) | 33 / 33 / 33 | 23 / 24 / 24 | 1.38× |
| append1 (1) | 9 / 9 / 9 | 15 / 16 / 16 | 0.56× |
| append100_paint_each (100) | 919 / 920 / 920 | 777 / 778 / 777 | 1.18× |
| append100_paint_once (1) | 81 / 81 / 81 | 30 / 30 / 31 | 2.70× |
| scroll1 (24) | 98 / 97 / 98 | 134 / 134 / 134 | 0.73× |
| scroll_page (1) | 27 / 27 / 27 | 14 / 14 / 14 | 1.93× |
| repeated_pages (24) | 647 / 647 / 647 | 335 / 334 / 335 | 1.93× |
| expose_quarter (12) | 181 / 177 / 178 | 169 / 169 / 168 | 1.05× |
| full_redraw (12) | 324 / 323 / 323 | 194 / 194 / 193 | 1.66× |
| selection (100) | 59 / 58 / 59 | 17 / 16 / 18 | 3.47× |
| insert_delete (100) | 278 / 282 / 279 | 432 / 432 / 432 | 0.65× |
| resize_reflow (12) | 595 / 595 / 596 | 552 / 552 / 552 | 1.08× |
| sparse_full (12) | 198 / 196 / 198 | 192 / 193 / 192 | 1.03× |
| sparse_scroll1 (24) | 88 / 88 / 87 | 133 / 133 / 133 | 0.66× |

Lower ticks are better; a ratio below 1 favours TE32K. One tick is approximately
16.7 ms. Key median comparisons:

- Dense one-line scrolling: TE32K 98 versus Core 134 ticks for 24 moves, **27%
  less time**; short-line scrolling improves that lead to **34%**.
- Character insertion/deletion: 279 versus 432 ticks for 100 pairs, **35% less
  time** in TE32K. Both handlers actually mutate and restore the text.
- First single append after renderer-cache reset: 9 versus 16 ticks. Within the
  100-line run, Core pays about 15 ticks for the first append and averages about
  7.7 for the remaining 99; TE32K averages about 9.2. Do not describe the single
  append result as a sustained-throughput advantage.
- Page scrolling: Core takes 335 versus TE32K's 647 ticks for 24 moves, **48%
  less time**. Dense full redraws take 194 versus 323 ticks, **40% less time**.
- Full redraw with short lines is nearly tied: 192 versus 198 ticks. Core's
  dense-text advantage is workload dependent.
- Core's 100-line output takes 777 ticks when each line is painted and 30 ticks
  when submitted as one batch. TE32K takes 920 and 81. These explicit harness
  policies demonstrate batching's importance; normal Core already batches
  output, so this is not a newly achieved production speedup.
- A genuinely exposed quarter-window is 169 versus 178 ticks for 12 updates.
  TE32K's selective row strategy did **not** beat Core in this tested geometry.


Trials repeat an identical preparation within one application launch. Core's
optional renderer buffers are disposed before each case and TE32K's document
handle is recreated; setup then paints the starting scene. This does not measure
cold OS/font caches or application launch. Within each batch, later operations
retain the scene and renderer state. The logs also record first-operation and worst-operation ticks
inside each batch. Sub-tick selection operations are evaluated through batches,
not interpreted as zero-cost work.

The first append trials also used a mismatched TE32K inset: a leading Return
caused selection-following to move the document horizontally by one pixel.
Those append results were superseded. The corrected TE32K view includes its
native one-pixel left margin, giving the same character origin and the same
396×264 compared text area as Core. All three append cases were rerun for both
engines; the 100-line screenshots then match bit-for-bit.

The original covered-window preflight did not put the cover in front, making
TE32K's update a no-op. Those exposure numbers are excluded. A separate focused
build selects and paints the covering window, hides it, checks for nonempty
damage, and times the update. It also runs the sparse cases. No preliminary
inactive-key or hidden-viewport measurements are used in the accepted table.

## Correctness, memory and code size

Each accepted timed trial checks the final text model and compares incremental
pixels with that engine's forced full redraw. An untimed replay checks every
intermediate frame. Editing also checks the inserted character before deletion,
so two no-op key calls cannot pass merely by leaving the original text intact.
Separate PBM comparisons check equivalent visible output across engines where
their semantics match. Caret and selection geometry are not assumed identical.

All accepted batch/replay model and pixel checks passed. Main logs contain
424 checks each; removing superseded append/exposure cases leaves 298. The
focused logs add 168 each, for **466 accepted checks per engine**. A further
TE32K check loads 40,319 bytes / 640 rows, scrolls to row 616, verifies text,
line offsets and pixels, and recovers its allocation completely. This verifies
the >32 KiB capability on the exercised native System 6 path.

The initial 24-line, completed 100-line append and restored resize viewports
match **all 104,544 pixels** between engines; see
[`cross-engine-pixels.json`](cross-engine-pixels.json). Raw guest text evidence
is in [`TE32K-results.txt`](TE32K-results.txt),
[`Core-results.txt`](Core-results.txt) and [`focus/`](focus/).
[`measurements.json`](measurements.json) retains every accepted timing and
allocation row. The quicker focused pixel oracle independently passed 20,000
host checks for rectangle edges and both inside/outside bit changes. Representative
[24-line](TE32K-initial24.png) and [40 KiB](focus/TE32K-over32k.png) guest screens
are retained with the raw PBMs.

Coverage limits: one installed font/size, light monochrome theme, fully visible
window except the exposure case, bounded ASCII fixtures, fixed-anchor
programmatic selection, and no human event-queue latency measurement. Long
word-wrapped prose, proportional fonts, Unicode/ANSI processing, arbitrary
historical document edits, clipboard/drag APIs, OOM recovery and other Macintosh
models were not validated by this matrix. No physical hardware result is implied.

Allocation counts cover explicit NewHandle, SetHandleSize, DisposeHandle,
NewPtr, DisposePtr, NewRgn and DisposeRgn call sites in the instrumented engine
or Core UI source. They do **not** count hidden Toolbox allocations. FreeMem and
MaxBlock are sampled around setup, the batch and cleanup; transient internal
Toolbox peaks are not measured. The original report buffer, fixture buffers and
21,888-byte screenshot oracle are harness overhead, not renderer requirements.

| Representative working state | TE32K | Core |
|---|---:|---:|
| 100 dense rows: text/record payload | 6,555 + 1,114 B, dynamic | 16,896 + 128 B, static ring/wrap flags |
| Additional measured heap for that ready scene | 7,686 B | 46,224 B |
| 100 short rows: additional measured heap | 4,636 B | 46,224 B |
| First single append: newly retained heap | 0 B | 24,328 B |
| 100 per-line appends: timed explicit resize calls | 24 | 0 |
| 100 per-line appends: timed region create/dispose pairs | 1,300 | 0 |
| 24 one-line scrolls: region pairs | 48 | 0 |
| 100 selection changes: region pairs | 200 | 0 |
| 100 insert/delete pairs: region pairs | 600 | 0 |
| 12 resizes: explicit pointer allocation/free pairs | 0 | 12 |

Core's 46,224-byte working heap corresponds to its 21,888-byte discardable
staging image and 24,320-byte discardable glyph planes, plus handle overhead.
The initial one-line append creates the latter. Its compact native glyph cells
are also built lazily. Source and allocation evidence identify this setup as a
candidate for the first-append gap; the time attributable to each setup phase
has not been isolated in this investigation.

Core additionally has the 5,280-byte last-screen model, 4,096-byte row/glyph
staging area and 1,368-byte scrollbar pixels in static storage. These and its
ring account for 27,768 bytes within the UI object's BSS. A viewport composition
array is 5,280 bytes on the stack; TE32K's paragraph scratch index is 128 bytes.
These array sizes are not whole-call-chain peak-stack measurements.

Repeated operation cleanup has no accumulating renderer allocation in these
runs. End-of-suite FreeMem changes are small: main TE32K −26 B, main Core −8 B;
focused TE32K 0 B, focused Core +26 B. MaxBlock is unchanged from start to finish
in each suite. Small region/Window Manager variations around resize recover on
subsequent setup. This is bounded evidence, not a general leak/OOM proof or a
measurement of all transient peaks. Absolute application FreeMem is not a fair
engine comparison because the Core executable contains additional services.

Uninstrumented 68000 object sizes are:

| Object boundary | Text | Data | BSS |
|---|---:|---:|---:|
| Historical TE32K engine | 17,732 B | 0 B | 12 B |
| Existing Core `app.c` | 51,958 B | 73 B | 37,694 B |

These boundaries are deliberately labelled: Core's UI object also includes
menus, preferences, input handling, diagnostic commands and editor integration.
It is not a renderer-only counterpart to TE32K. Nor should whole executable
sizes be treated as an engine comparison: the Core application contains the
shell and other services, while the TE32K application is a minimal test host.
Instrumented object and linked-application sizes are recorded in
[`code-size.txt`](code-size.txt); baseline object sizes are in
[`uninstrumented-size.txt`](uninstrumented-size.txt). TE32K's explicit allocation
counters add 372 bytes of object text in this build.

## Liteline: engine versus application

The [developer's description](https://tinkerdifferent.com/threads/hotline.5302/)
says Liteline incorporated a modified TE32K. The
[official download page](https://agora.vespernet.net/downloads) supplied a
[1.1 floppy image](http://get.vespernet.net/Liteline.dsk); its version resource
also says 1.1. The linked [public repository](https://github.com/fogWraith/Hotline/)
contains protocol documentation, not Liteline application source. No local
Liteline source was found in the bounded workspace search.

The executable retains MacsBug routine names. Inspection of CODE 1 and direct
call sites confirms TE32K integration in the **board window**: New/Dispose,
Update/Scroll, Click/SetSelect, Idle, font setting and handle adoption. Board
resize/prepend call CalText. `board_adopt_text` calls UseTextHandle. The routine
still resizes incoming text with 256 bytes of slack, disposes the old handle,
adopts the new one and recalculates layout.

The chat path is different: `win_chat_append` reaches `append_line` and
`insert_body`; `insert_end.part.0` calls native **TESetSelect and TEInsert**.
Chat update calls native TEUpdate. Thus TE32K's presence does not mean every
Liteline text window uses it. Direct-site evidence and resource inventory are in
[`liteline-binary.json`](liteline-binary.json), with binary hashes in provenance.
This bounded disassembly is not a recovered source tree or exhaustive indirect
call graph. It establishes the distinction, but cannot establish all scheduling,
buffering, rendering modifications or their contribution to perceived speed.
No Liteline performance numbers are fabricated from its UI or executable size.

## What to adapt, and what to retain

TE32K's advantage on small operations comes from doing less display work:
scroll retained pixels and draw the exposed row; for editing, move the affected
horizontal pixels and redraw local text. Core already moves pixels too, but
composes a viewport model and checks rows even when the requested edit is
small. The measurements establish the operation-level gap; they do not allocate
every saved tick among those internal phases.

Core's strengths are equally concrete: its dense compositor and derived glyph
planes avoid repeated DrawText/font work on full pages, and its fixed-anchor
selection routine changes the XOR interval directly without TE32K's temporary
region work. TE32K's lighter heap does not make it universally faster.

| Rank | Small experiment after review | Cost, complexity and smallest useful acceptance |
|---|---|---|
| 1 | Reduce work before the first useful output row; compare existing allocation-free/native paths with immediate glyph-cell/plane preparation. | Low–medium complexity, no new persistent cache. Target the 9-versus-16-tick first-append gap without losing Core's 7.7-tick warmed throughput or page advantage. Measure complete first/repeated commands and cleanup; no speedup promised yet. |
| 2 | Reduce retained-row comparison/composition work on a one-row history move. Start by evaluating the already-investigated assembly row comparator at the remaining prepared-scroll memcmp call. | Small candidate using an existing routine, no new heap object. The separate older Scroll investigation measured about 15% for upward scrolling and −126 code bytes, but that was base 464e449, not acceptance on this base. Recheck both directions, clipping, selection/caret guards and full-redraw equivalence. |
| 3 | Give command-line edits a bounded dirty-row/span path using the existing renderer and native pixel operations. | Medium complexity; preserve input wrapping, caret changes, selections, clipping and fallback. Aim at the measured 279-versus-432-tick edit-pair gap. No worker/process layer or new text model is needed. |
| 4 | Investigate damage-bounded preparation for very small exposed regions. | Medium complexity, scalar row bounds rather than another backing store. Quarter-window evidence shows no TE32K win, so first measure narrower damage and ensure pending content is never incorrectly marked painted. This is a hypothesis, not an established speedup. |
| 5 | Evaluate a lower-memory existing rendering mode under constrained application memory. | Small diagnostic comparison before any policy change. The optional 46 KiB buffers demonstrably help dense rendering; removing them solely to match TE32K's footprint would discard measured benefits. Preserve current adaptive admission/purgeability and measure latency, MaxBlock and cleanup together. |

Keep current batching, constant-time history lookup and selective XOR selection.
Do not copy TE32K's per-operation region allocation or document-wide reflow into
terminal hot paths merely because those features belong to a historically fast
engine. No new loader, dependency, security mechanism or abstraction is needed
for the ranked experiments.

TE32K's contiguous document, proportional word wrapping and arbitrary historical
text editing are not a terminal model. Adopting them would introduce suffix/index
movement and different retention, CR, wrap and selection semantics. Its native
regions and width table are useful historical techniques, but Core already has
native pixel scrolling, constant-time visible-row lookup, font/glyph caching,
selective selection XOR and batching. Reimplementing those features would add
cost without filling a demonstrated gap.

The recommended next step is one separately reviewed, small Core experiment
against these same workloads, with the full-redraw oracle retained. No production
renderer change, new cache policy, general terminal rewrite, merge, push or
release is part of this comparison. Physical SE performance remains unmeasured
here, as explicitly requested.
