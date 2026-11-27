# Medium-exposure follow-up

27 November 2026. Isolated `codex/terminal-phase2-20261127`, on top of the
completed Phase 2 work (`3436fd4`, runtime `7e75b4e`). **Complete; local branch
only.** Runtime correction **`ad1fb0f063f17fd20ba85b6750336d7bf7d7860c`**.
Production main, releases and physical hardware are outside this follow-up.

## Cause and correction

The Phase 1 clean-update path correctly restricted drawing to damaged rows,
but always sent a medium-height exposure through the per-row native renderer.
The original quarter-window case therefore used **168 row blits for 12
exposures** (14 rows each) and took **252 guest ticks**, versus **169** in the
earlier pre-Phase-1 comparison. Phase 2's small-update optimizations did not
address that inherited tradeoff.

The correction reuses the existing staging bitmap for the **exposed row
interval**, with one clipped CopyBits presentation. It does not repaint or
publish the entire viewport. QuickDraw's actual update region still clips
horizontal edges and disconnected holes. A clean exposure reuses the existing
committed display model without rebuilding or rewriting its rows. Pending model
changes still take the existing unrestricted visible
paint after EndUpdate, so changes outside the damaged region are not lost.

Partial staging requires at least four affected rows and already-resident,
valid staging/glyph resources. Tiny, cold, purged, selected, editable, unsupported
font/geometry and non-ASCII cases retain the native fallback. Existing shifted
glyph planes are locked before Toolbox work; a partial repair does not allocate
or rebuild caches to qualify. Full redraws retain their existing admission and
allocation policy. No resident cache, loader, dependency or TE32K implementation
code was introduced.

The complete matrix caught two costs in the first candidate: purged-plane
repairs rose 129 → 138 ticks per six operations, and an extended character in
an exposed row rose 129 → 136. Both came from staging admission work before
falling back. [Superseded candidate evidence](evidence/medium-final/results.txt).
Checking plane residency early and using the already-committed
model avoids that duplicate layout and row comparison. The unchanged pending
update boundary and an explicit viewport-origin match guard this reuse.

This uses the existing independent Core compositor and native System 6
BeginUpdate/EndUpdate/CopyBits clipping. The requirement is to avoid repeated
row presentation, not to add another rendering architecture. The smallest useful
measurement is a complete exposure repair, plus native-reference pixels,
fallback cases, allocations and the existing full-render acceptance suite.

## Matched Snow results

The original quarter-window benchmark falls **252 → 83 guest ticks (67.1% less
time)** for 12 complete repairs. Worst individual repair falls **22 → 7 ticks**.
It is also below the earlier pre-Phase-1 result of 169 ticks. The current change
repairs the inherited regression without discarding bounded tiny exposures.

System 6.0.8, Snow Plus/68000, 4 MiB, 512×342 monochrome, Monaco 9, 66×24, the
same fixture origin and retained history as Phase 2. `SysEnvirons` reports 0607.
Each cell is the median and range of three prepared-state trials, in guest
ticks (approximately 60 Hz). These are not three cold boots. Setup, file writes,
pixel oracles and host capture are outside timing. The complete operation
includes model/drawing/control work. No rendering diagnostics are enabled in
this matched run. [Before](../terminal-phase2/evidence/candidate/results.txt),
[after](evidence/medium-accepted-main/results.txt).

| Operation | Count | Before ticks | After ticks | Worst before → after |
|---|---:|---:|---:|---:|
| Initial 24 lines | 1 | 24 (24–24) | 24 (24–24) | 24 → 24 |
| First appended line, cold renderer | 1 | 15 (15–16) | 15 (15–15) | 16 → 15 |
| Append 100 lines, paint each | 100 | 774 (768–774) | 770 (769–771) | 16 → 15 |
| Append 100 lines, paint once | 1 | 30 (30–31) | 31 (30–31) | 31 → 31 |
| One-line scroll, alternating | 24 | 124 (123–124) | 124 (124–124) | 6 → 6 |
| One page | 1 | 15 (15–15) | 14 (14–14) | 15 → 14 |
| Repeated pages | 24 | 349 (349–349) | 339 (339–341) | 15 → 15 |
| Quarter-window exposure | 12 | 252 (252–253) | 83 (83–83) | 22 → 7 |
| Dense full redraw | 12 | 201 (201–202) | 198 (198–198) | 17 → 17 |
| Selection endpoint change | 100 | 16 (15–17) | 18 (15–19) | 1 → 1 |
| One-character insert/delete pairs | 100 | 386 (383–386) | 382 (377–384) | 4 → 4 |
| Resize/reflow | 12 | 558 (558–558) | 554 (554–555) | 47 → 48 |
| Sparse full redraw | 12 | 206 (205–206) | 201 (200–201) | 18 → 17 |
| Sparse one-line scroll | 24 | 123 (122–123) | 122 (122–123) | 6 → 6 |

Pages, dense redraw and batched output preserve their advantages. The selection
median rises by **two ticks over 100 changes** with overlapping ranges and an
unchanged one-tick worst operation; this small sample does not establish a
reliable change or exclude a small overhead. Batched output's median rises one
tick within the same 30–31 range, and the worst resize rises 47 → 48 ticks even
though its batch median falls. These small variations are explicit; they do not
establish a material slowdown. Other one-tick differences should likewise not
be promoted as reliable improvements.

## Focused exposure matrix

The separate diagnostic matrix uses 24 cases, three reset trials each, and
checks every intermediate frame against native QuickDraw with staging disabled.
All operations time complete `update_window` calls in guest ticks. Cache-drop
cases drop before every operation. The real cover uses 12 operations per trial;
others use six. Its diagnostic instrumentation differs from the headline run,
so the two sets of timings are not pooled.
[Before](evidence/medium-before/results.txt),
[after](evidence/medium-accepted/results.txt).

| Case | Count | Before ticks | After ticks | Worst before → after |
|---|---:|---:|---:|---:|
| Dense, 1 row | 6 | 15 (15–15) | 15 (15–15) | 3 → 3 |
| Dense, 2 rows | 6 | 24 (24–24) | 24 (24–24) | 4 → 4 |
| Dense, 4 rows | 6 | 42 (40–42) | 15 (14–15) | 7 → 3 |
| Dense, 8 rows | 6 | 74 (72–78) | 25 (24–25) | 13 → 5 |
| Dense, 14 rows | 6 | 129 (128–130) | 42 (42–42) | 22 → 7 |
| Dense, 18 rows | 6 | 164 (164–165) | 51 (51–52) | 28 → 9 |
| All 24 rows | 6 | 77 (76–77) | 75 (75–76) | 13 → 13 |
| Sparse, 14 rows | 6 | 98 (98–98) | 40 (40–42) | 17 → 7 |
| Blank, 14 rows | 6 | 51 (51–52) | 42 (42–43) | 9 → 8 |
| Dark mode, 14 rows | 6 | 144 (143–144) | 46 (45–46) | 24 → 8 |
| 12-pixel-wide damage, 14 rows | 6 | 128 (128–128) | 39 (38–40) | 22 → 7 |
| Cold buffers | 6 | 130 (129–131) | 129 (128–130) | 22 → 22 |
| No stage | 6 | 128 (127–130) | 128 (128–129) | 22 → 22 |
| Purged stage | 6 | 130 (129–130) | 129 (129–129) | 22 → 22 |
| Invalid glyphs | 6 | 128 (128–128) | 129 (128–129) | 22 → 22 |
| Purged glyph planes | 6 | 129 (127–130) | 128 (127–129) | 22 → 22 |
| Selected text | 6 | 301 (301–301) | 300 (300–300) | 51 → 50 |
| Extended character inside damage | 6 | 129 (128–129) | 130 (129–132) | 22 → 22 |
| Extended character outside damage | 6 | 130 (129–130) | 42 (36–42) | 22 → 7 |
| Live editable input | 6 | 52 (51–52) | 51 (50–52) | 9 → 9 |
| Monaco 12 | 6 | 108 (108–113) | 108 (108–111) | 19 → 19 |
| Disconnected damage / protected hole | 6 | 134 (133–134) | 53 (52–53) | 23 → 9 |
| Pending model outside damage | 6 | 98 (97–99) | 96 (96–97) | 17 → 17 |
| Real quarter-window cover | 12 | 257 (257–258) | 81 (80–81) | 22 → 7 |

The first candidate's two clear fallback costs are reduced to the baseline
range: purged planes are **129 → 128** ticks, worst **22 → 22**; an exposed extended
character is **129 → 130**, worst **22 → 22**. The latter and invalid-glyph cases
retain a one-tick batch-median increase with overlapping ranges; a small
eligibility-check overhead cannot be excluded. Tiny exposures retain their
exact medians and worst cases. No functional acceptance failures remain.

Both sides pass **450 exact pixel checks** and finish with 26 extra free bytes
and the same **284,396-byte** largest block. All **72 timed batches per side**
have zero explicit allocation calls. The cached-model boundary is checked by
pending text outside the damaged region, protected holes, cursor/input,
selection, both themes and native-character/font fallbacks. The 12 real cover
updates use **12 stage presentations instead of 168 per-row presentations**.
[Machine-readable measurements](measurements.json).


## Correctness, recovery and memory

The final matched run passes **466 exact pixel checks**, with zero model,
exposure or I/O errors. The independent focused matrix is reported above.
Four saved scenes are additionally compared to the previously accepted Phase 2
candidate across 104,544 viewport pixels each by the evidence analyzer.

The existing event probe passes **752 assertions**, including wrapping,
selection, dark mode, extended characters, pending content, disconnected damage,
editor restoration and command recovery. Native Finder returns are **49/49/49 →
49/48/48 ticks**; one-row exposure batches are **14/12/16 → 12/12/12**, and full
exposure batches **115/116/117 → 115/117/115** (six operations each). Their worst
operations are **3 → 2** and **20 → 20** ticks respectively. The overall event
worst case remains **82 ticks** for resize/persistence. The event fixture runs
its fixed matrix uncapped and actual Finder gestures at video speed; it is kept
separate from the matched normal-video benchmark. [Event evidence](evidence/medium-accepted-events/results.txt).

The ordinary build passes under single Finder and MultiFinder: exactly 100
edited characters plus LF, Command-period cancellation with status 130, a working
next command and Quit. Three MultiFinder switches restore identical content
pixels. Invocation-owned allocations return to zero after repeated command
batches. MultiFinder heap checkpoints are **368,296 / 368,270 / 368,278 bytes**,
with largest blocks **368,056 / 368,056 / 368,044**. Single Finder checkpoints are
**3,301,530 / 3,301,506 / 3,301,514**, with largest blocks
**3,301,330 / 3,301,278 / 3,301,278**. These are bounded Toolbox variations in the
tested runs, not accumulating command allocations. The matched benchmark ends
with 26 extra free bytes and the same 308,600-byte largest block.
[MultiFinder](evidence/medium-accepted-normal-multi/p1-heap),
[single Finder](evidence/medium-accepted-normal-single/p1-heap).

Focused host correctness, geometry (8,505 combinations), viewport and selection
checks pass. These include clipped pending updates and geometry allocation
failure rollback. All four final 68000 configurations compile with warnings as
errors. [Host results](evidence/host-accepted.txt).

## Code and memory cost

The ordinary stored CODE 1 resource grows **288,100 → 288,400 bytes (+300)**.
BSS stays **41,452 bytes**; the minimum/preferred partition remains **768 KiB**.
Only CODE 1 changes among resource entries. The MacBinary grows by 384 bytes
because of padding. [Exact resource sizes](evidence/code-size.json).

The existing 5,280-byte local viewport array is unchanged. The ordinary
compiler-generated paint frame grows **6,784 → 6,788 bytes (+4)**, with unchanged
register saves. A single staging call site allows the compiler to share the
existing compositor stack space. [Frame evidence](evidence/stack-frames.txt).

The existing 21,888-byte discardable stage and 24,320-byte shifted glyph planes
are reused. No new heap buffer or persistent state is added. Allocation counters
cover explicit source calls, not hidden Toolbox allocations. Between-operation
heap checkpoints do not claim to measure transient system-heap peaks.

The user's final direction permits additional memory when justified by measured
performance gains. This correction achieves the reported gain by reusing the
existing buffers; its small memory delta is a measured outcome, not an imposed
prohibition on useful working RAM.

## Identity, limits and integration

The ordinary private build is `work/exposure-accepted-normal/Clarice.bin`:

- MacBinary SHA-256: `e8d0f9a58c17575addbf1d49dd4dd691819ab97c827617a2b4b2a49937bf4175`.
- CODE 1 SHA-256: `56a9e21f546263d500f6cb71d1b76befba704773cfd3da969efde76f333f8dd7`.
- Embedded build label remains **2026111979**; that label alone does not identify
  this private experiment. No distributable package or hardware build was deployed.

[Provenance](provenance.json) records all accepted private binaries, source hashes,
ROM, fixtures and runners. The seed images and runners match the prior Phase 2
hashes. The original benchmark and the Phase 1 event frontend remain separate
fixtures; their measurements are not pooled. [Reproduction](../../tests/terminal-exposure/README.md).

Preflight bookkeeping: an event launch missing its seed-image environment
variable was discarded and repeated on a fresh clone. The longer focused matrix
outgrew the original host supervisor timeout; baseline supervision was extended
without pausing or changing the guest, and extraction waited for its complete
450-check record. The final driver accepts an explicit longer host timeout.
No preflight or superseded-candidate timings are included in the final tables.
The discarded fallback timings are identified explicitly in the cause analysis.

These are emulator measurements, not physical SE acceptance. Host capture time
is never Macintosh rendering time. The result does not resolve the separate
small-scroll/edit gap against TE32K, cold first-output preparation, or physical
hardware stability. Those investigations are not reopened here.

Recommend reviewing runtime **`ad1fb0f`** (two files) with Phase 2's `7e75b4e`
changes for later integration. Keep the opt-in harness out of ordinary builds.
No integration, push, release work or hardware access is performed by this
follow-up. Stop after the focused exposure fix and its acceptance report.
