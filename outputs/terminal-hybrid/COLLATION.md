# Scrolling and terminal rendering: cross-tree collation

28 November 2026. Read-only inventory of all attached worktrees at the start of
this investigation: [heads, dirty-state hashes and source identities](trees-before.json).
The new candidate lives only in `codex/terminal-phase2-20261127`. This inventory
does not merge the trees, reset local edits, or authorize work on other features.

## What is already combined

The starting renderer at `298e613` contains the accepted viewport renderer,
Phase 1, Phase 2 and the medium-exposure correction. Its production sources
match the renderer integrated into local dev main at `f02cbfe`. Released
production `0c61cd6` (v0.5.1) is the earlier comparison baseline, not that newer
local main. The TE32K branch contains comparison tooling, not a replacement
production renderer.

| Lineage / evidence | Useful change and current disposition |
|---|---|
| [Early scroll correction](../scroll-fix/TEST-REPORT.md) | Compose exposed text in the existing row bitmap; remove erase-before-draw; guarded native/68000 overlapping pixel movement; bounded thumb tracking; Plus shifted-key handling. Later checkpoints contain this foundation. |
| [Drawing measurements](../draw-performance/REPORT.md), [automatic rendering](../auto-render/REPORT.md) | Reuse native screen scrolling and changed rows; avoid redundant full Control Manager painting. Native rendering selected from complete listings; the optional full history cache was not made an always-resident default. |
| [Frame work](../frame-perf/REPORT.md), `7185b68` | Native BlockMove for retained model movement and the existing even-aligned 132-byte row comparator; reduces needless byte-level work. |
| [Glyph grouping](../jump-perf/REPORT.md), [tail clearing](../clear-perf/REPORT.md) | Reuse existing prompt bitmap for Monaco glyphs; grouped 68000 glyph composition; overwrite complete groups and clear only necessary tails. No second text model. |
| [Alignment](../align-perf/REPORT.md), `33f0075` | Match source/destination bit offsets for sufficiently wide spans. Broad C shifting and shifting every short span were rejected after regressions. |
| [Direct composition](../direct-perf/REPORT.md), `7eb7064` | Compose at the destination bit phase instead of a separate alignment pass; retain clipping and unsupported-font/selection fallbacks. |
| [Viewport investigation](../viewport/REPORT.md), `96dc862` | Preserves experiments and evidence. Not every experiment was accepted: snapshot-plus-compose-plus-copy and progressive cached painting were rejected. Do not cherry-pick the whole experiment as another optimization. |
| [Accepted viewport implementation](../viewport/direct-1713/README.md), `273661d` | Integrates verified 1713: existing discardable glyph planes and dense staging; sparse admission; completed bulk output; prepare the exposed top row before moving retained pixels. Native clipped fallback remains. |
| `ce53aa7`, `c23d913`, `2ad0967` | Editor cursor/damage reductions, unchanged-motion avoidance and reuse of the accepted glyph compositor by full-screen editors. Related rendering work already integrated; these are not extra terminal scroll gains to add to this benchmark. |
| `9444864`, `c2c4a0e`, `0689d24` | Grid/native-window consistency, clipped pending updates, tracking cancellation and clipboard fixes, then retained-pixel wrapping and effective preference no-ops. These correctness prerequisites are present. |
| [TE32K comparison](../te32k/REPORT.md), `2fb2b27` / local `3cebb14` | Matched source/algorithm analysis and 14-case timing fixture. No TE32K implementation code incorporated. |
| [Phase 1](../terminal-responsiveness/REPORT.md), `02fb74f` | Bounded partial exposure, reverse wrapped editing and reduced MultiFinder redraw work. Its medium-exposure regression is a documented historical result, subsequently corrected below. |
| [Phase 2](../terminal-phase2/REPORT.md), `7e75b4e` | Reject inadmissible dense editing before layout, clear only visible model rows, reuse the native row comparator for upward retained-row validation. |
| [Medium exposure](../terminal-exposure/REPORT.md), `ad1fb0f` | Reuse the existing dense stage and committed display model for eligible clean exposure; small/cold/unsupported cases keep native bounded painting. No new buffer. |
| Integration review `5067b18`, dev `f02cbfe`, hardware report `a702812` | Review, integration and validation evidence, not additional rendering algorithms. The latest matched Snow evidence found small repeated-page/dense/sparse redraw regressions; this task explicitly measures those rather than repeating the earlier broad preservation claim. |
| This isolated hybrid candidate | Share prompt/layout inputs, skip empty-input prompt formatting for viewport maintenance, and omit unused changed-span counting on forced dense redraws. Full details and measured costs are in [REPORT.md](REPORT.md). |

[Ancestry verification](lineage.json) confirms all 14 listed historical runtime
checkpoints are already ancestors of local dev main.
[Preservation verification](preservation.json) found no changes to the other 35
worktrees' heads, tracked diffs, status or recorded renderer hashes. This task
adds only the final row of the table. The historical reports use
different geometries, binaries and workloads: their percentages must not be
multiplied, added together, or treated as a single original-to-current result.
In particular, command selection, HFS enumeration, `ls` formatting and nano
loading gains are separate from scrolling and are not counted here.

## Local work not to reapply

- **Clarice-Scroll**, `codex/incremental-scroll-20261119`, base `464e449`:
  uncommitted retained-row `memcmp` → `asm_terminal_row_changed` change and
  diagnostic counters. Its useful production change is already implemented in
  Phase 2, including padding/ending metadata and even-address guards. The old
  80×27 fixture measured upward movement 159→135 ticks (light), 161→137 (dark),
  unchanged downward movement, and 306 pixel checks. These are historical
  results on a different baseline. Leave the local experiment intact.
- **Clarice-Terminal** stops at integrated 1713; **Clarice-Editor-Damage** and
  **Clarice-Vi-Response / Vi-Logic** preserve the editor checkpoints above.
  Their newer uncommitted utility/platform patches are outside this task.
- **Clarice-Integration-Filesystem / SE-Performance** have local application
  differences for remote preferences/password settings, not another scrolling
  algorithm. **Clarice-Telnet** has remote-session/worker and remote publication
  changes; these are a separate transport/integration scope and are not imported.
- **Clarice-Wallops** has comparison hooks, not another accepted runtime speedup.
  **Clarice-TE32K** preserves the accepted comparison. **SE-Baseline** adapts the
  production renderer to the same current benchmark harness; **SE-Validation**
  preserves hardware and later matched Snow evidence.
- The remaining attached trees are earlier shared lineage or utility,
  filesystem, networking, installer, update and serial work. Their source hashes
  and dirty-state identities remain in the inventory. No unrelated changes are
  swept into this candidate.

## TE32K lessons retained, and limits

The full accepted report/source analysis describes contiguous movable text with
line offsets, cached widths, local edit/reflow, native ScrollRect and native
DrawText. It is not a gap buffer, rope, custom operating-system layer or a special
68000 assembly renderer. Local invalidation and moving already drawn pixels are
the relevant lessons; Core already uses those techniques where safe.

TE32K's document/paragraph and caret semantics differ from Core's history,
wrapped prompt and block caret. Replacing Core with a parallel text model would
discard existing strengths and is explicitly excluded. Its custom charityware
terms do not establish a compatible incorporation grant; no code is copied.
The candidate uses Core's existing data and routines and removes redundant work.

Historical memory-heavy alternatives remain rejected: no new persistent history
cache, second viewport bitmap or shifted-text cache is introduced. Existing
24,320-byte glyph planes and 21,888-byte dense staging remain discardable with
the established low-memory/native fallback. The new measurements separately
report source allocation calls, retained heap and executable growth.

## Attached worktree inventory

36 worktrees inspected; names below omit the common parent directory. Dirty counts include pre-existing untracked evidence.

| Worktree | HEAD at start | Renderer lineage through | Dirty entries |
|---|---|---|---:|
| Clarice | `c99c6220` | early renderer | 1402 |
| Clarice-Builtin-Share | `ceb3094c` | accepted viewport | 1 |
| Clarice-Busybox | `3a34f50b` | accepted viewport | 7 |
| Clarice-Busybox-Additions | `a46168d9` | accepted viewport | 0 |
| Clarice-Busybox-Replacements | `6a0546ab` | accepted viewport | 0 |
| Clarice-Busybox-Tools | `a2a9595d` | accepted viewport | 0 |
| Clarice-CLX-Memory-Audit | `c99c6220` | early renderer | 24 |
| Clarice-Core-Responsiveness | `02fb74f9` | Phase 1 | 0 |
| Clarice-Editor-Damage | `2ad0967b` | editor compositor | 17 |
| Clarice-File-Progress | `464e4492` | accepted viewport | 0 |
| Clarice-Filesystem-Fixes | `47eb033f` | accepted viewport | 0 |
| Clarice-Integration-Filesystem | `47eb033f` | accepted viewport | 75 |
| Clarice-Ls-Asm | `4cc7eb6a` | accepted viewport | 0 |
| Clarice-Main | `464e4492` | accepted viewport | 55 |
| Clarice-Main-SelfUpdate-Merge | `f02cbfe8` | Phase 2 + medium exposure | 144 |
| Clarice-Nano | `d69b3311` | accepted viewport | 22 |
| Clarice-Network | `2df1684d` | early renderer | 54 |
| Clarice-Scroll | `464e4492` | accepted viewport | 15 |
| Clarice-SE-Ls-Acceptance | `464e4492` | accepted viewport | 53 |
| Clarice-SE-Performance | `7e3e0363` | accepted viewport | 138 |
| Clarice-Self-Update | `ed74f56c` | accepted viewport | 0 |
| Clarice-Serial-Throughput | `a9fe185b` | accepted viewport | 28 |
| Clarice-TE32K | `2fb2b277` | released production | 0 |
| Clarice-Telnet | `7e3e0363` | accepted viewport | 105 |
| Clarice-Telnet-Rearm | `a9fe185b` | accepted viewport | 18 |
| Clarice-Terminal | `273661d0` | accepted viewport | 0 |
| Clarice-Terminal-Integration-Review | `5067b18d` | Phase 2 + medium exposure | 0 |
| Clarice-Terminal-Phase2 | `298e6132` | Phase 2 + medium exposure | 0 |
| Clarice-Terminal-SE-Baseline | `a4a2326d` | released production | 0 |
| Clarice-Terminal-SE-Validation | `a7028124` | Phase 2 + medium exposure | 0 |
| Clarice-Update-Source | `d69b3311` | accepted viewport | 30 |
| Clarice-Vi | `d20c41a4` | accepted viewport | 0 |
| Clarice-Vi-Logic | `c23d913f` | accepted viewport | 0 |
| Clarice-Vi-Response | `ce53aa77` | accepted viewport | 0 |
| Clarice-Wallops | `464e4492` | accepted viewport | 16 |
| Clarice-Xvi | `79a10007` | accepted viewport | 0 |
