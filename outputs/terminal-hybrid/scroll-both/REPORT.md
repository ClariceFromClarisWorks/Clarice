# Bidirectional prepared-row scrolling

28 November 2026. Measured, validated and kept on
`codex/terminal-phase2-20261127`, after accepted hybrid **ce478aa**.
No main, release, canonical updater or physical-hardware changes; no push or merge.
The earlier cross-tree collation and baseline research remain in
[the hybrid report](../REPORT.md) and [collation](../COLLATION.md).

## Result and correction

The matched Snow single-line batch improves **122 → 116 guest ticks** (4.9% less
time); sparse scrolling improves **120 → 115** (4.2%). Relative to released
production, these are **134 → 116** (13.4%) and **133 → 115** (13.5%). The worst
individual step in this warmed fixture drops **6 → 5 ticks**. Repeated pages,
dense redraw and batched-output medians remain **331, 180 and 30** respectively.
TE32K still leads at **98** and **88** ticks for the two small-scroll fixtures:
Core takes 18.4% and 30.7% longer. Parity is not claimed.

The specific avoidable work was asymmetric history scrolling. The prepared-row
path handled upward movement only. Downward movement fell through to the generic
native scroll, which excludes the bottom row to protect live input; in a pure
history view that can repaint two rows. The new path moves the complete history
viewport and composes just the newly exposed bottom row, as the existing upward
path already does for its top row. This applies the established TE32K principle
of retaining pixels and drawing only exposed text, using Clarice's own code.
No TE32K implementation was incorporated or licensing permission assumed.

Only `src/prepared-scroll.inc` changes in the runtime. It chooses the retained
row pairing, incoming row and CopyBits rectangles for either direction. Existing
full-visibility, clipping, selection, source-caret, viewport-model, ASCII, font,
geometry and live-prompt guards remain. The existing 704-byte output row is
prepared before screen pixels move; there is no exposed-strip erase. Pages,
dense staging, input storage, editing, cancellation and history semantics are
unchanged. No new buffer, per-character allocation or dispatch layer is needed.

## Matched timings and regression scope

Same pinned toolchain, System 6.0.8 Snow Plus/68000, 4 MiB, no FPU, 512×342,
Monaco 9, 66×24 and normal-video fixture as the accepted hybrid. Entries are
medians of three complete-operation batches, using Macintosh TickCount (60 Hz).
Model work, rendering and controls are included; seeding, logging, reference
redraws and host captures are outside the timed interval. Production, Phase 1,
previous hybrid and TE32K evidence are reused without rewriting their runs.

| Operation | Production | Phase 1 | Previous hybrid | This candidate | TE32K | Candidate worst step |
|---|---:|---:|---:|---:|---:|---:|
| Initial 24 lines | 24 | 24 | 24 | 24 | 33 | 24 |
| First appended line, cold | 16 | 16 | 16 | 16 | 9 | 16 |
| 100 lines, paint each | 776 | 785 | 761 | 761 | 920 | 16 |
| 100 lines, one paint | 30 | 31 | 30 | 30 | 81 | 30 |
| 24 alternating one-line scrolls | 134 | 135 | 122 | 116 | 98 | 5 |
| One page | 14 | 15 | 14 | 14 | 27 | 14 |
| 24 repeated pages | 334 | 352 | 331 | 331 | 647 | 14 |
| 12 quarter-window repairs | 168 | 252 | 80 | 81 | 178 | 7 |
| 12 dense redraws | 194 | 204 | 180 | 180 | 323 | 15 |
| 100 selection endpoint changes | 15 | 17 | 17 | 18 | 59 | 1 |
| 100 insert/delete pairs | 432 | 438 | 369 | 368 | 279 | 4 |
| 12 resize/reflow operations | 552 | 559 | 549 | 548 | 595 | 47 |
| 12 sparse redraws | 193 | 206 | 183 | 184 | 198 | 16 |
| 24 sparse one-line scrolls | 133 | 133 | 120 | 115 | 88 | 5 |

The one-tick increases in quarter exposure, selection and sparse redraw have
overlapping trial ranges and unchanged worst-step bounds; they do not establish
a reliable slowdown. Their paths reject prepared scrolling before the new
logic. The same caution applies to one-tick decreases in editing and resizing.
All trial values, first-operation ticks, allocation calls and artifact identities
are in [measurements.json](measurements.json). No first-command setup improvement
is claimed. The previous fresh-launch and focused 450-check exposure evidence is
retained, not counted as newly rerun here.

The separate event fixture also improves six dense arrow actions **32 → 29**
ticks and short-row arrows **32 → 30**, with worst action-to-pixels **6 → 5**.
Keyboard pages remain **78**, whole exposure **114**, and resize **467** ticks.
Three real Finder-return observations are **48/48/48**, previously **49/48/48**.
These fixed-event tests use uncapped Snow, and real gestures use video speed;
they are not mixed with the headline normal-video measurements.

The additional 80×26 directional probe compares this prepared path with the
generic native path within the same diagnostic build. Downward batches improve
**147 → 132** in light mode and **154 → 135** in dark mode. This is supporting
mechanism evidence, not another before/after comparison with ce478aa. Its first
upward scroll can still cost **14 ticks** while warming glyphs: the headline
five-tick bound applies to the warmed matched fixture, not every cold scroll.

## Validation and measured costs

- **466** benchmark frame/model checks and four exact cross-build viewport
  comparisons pass, with zero I/O or exposure failures.
- **752** event assertions pass, including cursor placement, wrapping, wrapped
  Backspace, selection, history, clipping, window exposure, resize, command
  output and Finder restoration.
- **96** directional pixel comparisons cover both themes, upward/downward
  movement, narrow clipping, a hole in the clip region and selection fallback.
  All **24** preparation observations leave the displayed pixels unchanged;
  all expected prepared-path counts match.
- Seven focused host suites pass, including 30,000 model/layout comparisons,
  11,844 wrap transitions, caret guards, selection and pending-update correctness.
- Ordinary builds pass under both single Finder and MultiFinder: exact 100-character
  edited line, cancellation status 130, next-command recovery, heap checks
  and Quit. MultiFinder also passes three exact client-image restorations.

The initial optional arrow probe did not complete: its commands were absent
from guest history after the host typed at uncapped speed. The driver now waits
for the completed event/command report and uses video speed for typing. A fresh
clone passed the entire event suite and arrow probe. Initial completed event
records are retained separately; they are not substituted for the verified run.
This was a harness failure, not a passing arrow test.

Normal CODE 1 grows **132 bytes**, from **288,566 to 288,698**. Only CODE 1
changes among the resources; application partition requests are identical.
BSS remains **41,452 bytes**, the compiled paint frame remains **6,788 bytes**,
and no persistent or transient runtime buffer is added. Timed single-line
scrolls make zero explicit allocation calls. Main benchmark FreeMem changes
312,202 → 312,228 B and MaxBlock stays 308,600 B. Event FreeMem is unchanged;
MaxBlock drops 50 B across its warm workload (previous run: 18 B). Ordinary
checkpoint ranges are 26 B FreeMem / 0 B MaxBlock in MultiFinder and 18 B / 82 B
in single Finder, with zero invocation-owned bytes remaining. These small
bounded variations are retained explicitly, not reported as exact equality.

Private ordinary artifact: `work/hybrid-b-normal/Clarice.bin`,
444,800 bytes. CODE 1 SHA-256:
`ef932cece68d1e3a60707d4f84a5fdea98dff5c3aa8cb3970df9625a396ffa05`.
MacBinary SHA-256: `263cdbc77de9f9e6e2a79ef36681eb753b8437bdc28387ec639e83a276223efc`.
The embedded version is still **2026111979**; use the branch, source hashes and
artifact identities rather than that label. No install package was published.

## Reproduction, limits and next step

Use the existing Phase 2 build/media drivers with the environment recorded in
[measurements.json](measurements.json). Builds are `hybrid-b-bench` (TE32K
comparison flag), `hybrid-b-events` (usability/draw/profile flags), and
`hybrid-b-normal` (no diagnostic flags). Benchmark label: `hybrid-b`.
Event label: `hybrid-b-events-verified`, with `P2_ARROWS=1`. Ordinary labels end
in `normal-multi` and `normal-single`. Run guests sequentially on fresh private
clones, and move only the newly generated event/normal evidence into this
report's evidence directory. Then run:

```sh
python3 tests/terminal-hybrid/scroll-both.py
```

[provenance.json](provenance.json) records source hashes and stack cost;
[preservation.json](preservation.json) verifies all other 35 worktree heads and
tracked renderer files against the accepted snapshot. The remaining small-scroll
gap merits a separate investigation of scrollbar work if requested: the prior
profile attributed about 48–49 ticks per 24 moves to native control maintenance,
but that is an inclusive cost, not a demonstrated removable saving.

Recommend reviewing **ce478aa plus this follow-up** against the dev tree, then
separately authorized physical-SE tests of cold/warm arrows, both themes,
clipping, selection, page/dense redraw, resize and recovery before integration.
Snow is reproducible regression evidence; physical-SE performance is unmeasured
for this candidate. Stop here; no integration or publication is authorized.
