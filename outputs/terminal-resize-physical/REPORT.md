# Focused physical SE resize acceptance

29 November 2026 (Australia/Adelaide). Completed on the stock-baseline Macintosh
SE, 68000/no FPU, 4 MiB, MultiFinder, 512×342 monochrome. Clarice's banner reports
6.0.8; SysEnvirons again reports `0607`. This existing OS provenance discrepancy
is retained as a limitation, not silently relabelled.

## Result

The span-copy reflow correction improves the matched physical resize median
**787→707 guest ticks (10.2% less time)** for twelve operations: **13.12→11.78 s**.
All corrected batches are faster than all baseline batches. Worst individual
resize improves **74→68 ticks**. Reflow/layout median improves **228→145 ticks
(36.4%)**. Pixel/model checks, ordinary geometry persistence and warmed heap
stability pass. This supports integration review of the targeted correction;
no merge, commit, push or publication was performed.

## Pinned pair and measurement

Baseline runtime: **0f6e2b77df5b9a41a67be656e4c18ff1bd5fae9f**. Corrected runtime:
that commit plus the local `src/reflow.c` span-copy change documented in
[the Snow investigation](../terminal-resize/REPORT.md). There is no new commit
identity. The runtime source SHA-256 is in `state.json`.

Both physical test applications are the already Snow-validated
`CLARICE_RESIZE_PROFILE` pair. Identical fixture, 768 KiB application allocation,
Monaco 9, 66×24, 128 retained history rows, twelve alternating width changes per
batch and three batches. The fixture starts with 48 dense history lines.
Stage instrumentation is identical; compare these two profiled builds directly.
They are not the older uninstrumented full-suite executables.

Guest TickCount is 60 Hz. Complete operations include native SizeWindow,
layout/reflow and repaint. Setup, logging, reference comparisons and remote
capture are outside the timing. Automatic SEControl heartbeats were paused for
180 seconds before each run; no screenshots or input were requested during the
initial 105-second quiet period. Both were back at Finder when subsequently
captured. No host capture delay is presented as Macintosh rendering time.

| Measurement | Baseline 0f6e2b7 | Corrected |
|---|---:|---:|
| Twelve-resize batches, ticks | 755, 795, 787 | 710, 707, 700 |
| Median [range] | 787 [755–795] | 707 [700–710] |
| Worst individual operation | 74 | 68 |
| Median native sizing stage | 333 | 331 |
| Median layout/reflow stage | 228 | 145 |
| Median repaint stage | 223 | 231 |
| Preferences writes in timed fixture | 0 | 0 |

Repaint stage ranges overlap (216–234 before, 225–232 after); no reliable paint
regression is established. Component medians need not sum to whole-operation
medians, and timing calls have overhead. Native sizing and painting now dominate.

The previous original-renderer `0c61cd6` result was 725 uninstrumented ticks,
and the previous `0f6e2b7` result was 766. The new corrected 707 is numerically
below both, but **this task did not rerun 0c61cd6 with the focused instrumentation**.
Do not claim a fresh matched original-versus-corrected percentage or that this
identifies the cause of the earlier regression. The causal evidence here is the
large reflow-stage reduction with this minimal change.

## Correctness, geometry and memory

Both logs finish with **15 checks**, zero pixel/model/I/O/exposure errors, and
12-frame resize replay. Cross-build viewport comparison: **104,544 pixels,
zero differences**. Both benchmark runs lose only 18 bytes of free heap over the
whole fixture; largest block remains **308580**. Baseline free heap
312448→312430; corrected 312414→312396. The 34-byte starting difference is
consistent with the measured 33-byte code increase and allocator alignment.
Explicit allocation counts stay **12 NewPtr / 12 DisposePtr per batch**.
These counters exclude internal Toolbox allocations and are not a peak estimate.

The normal corrected application was separately verified as 445428 resource
bytes and 768 KiB allocation in Finder. It ran repeated width changes with real
Preferences saving. Initial heap samples were 323578/323450/323448 and largest
323410/323374/323374: a small initial settling cost followed by nearly flat
readings. A fresh-launch warmed sequence of four six-resize batches gave:

| Sample | Free heap | Largest block | Invocation-owned remaining |
|---|---:|---:|---:|
| 1 | 347596 | 347568 | 0 |
| 2 | 347598 | 347546 | 0 |
| 3 | 347596 | 347568 | 0 |
| 4 | 347598 | 347546 | 0 |

No monotonic loss: 2-byte free-heap range and 22-byte largest-block range.
Absolute heap values across sequences differ with loaded utility/history state;
only matched within-sequence samples are interpreted as stability evidence.

A native grow-handle drag changed 66×24 to **60×22**, with clean repaint and
correct visible cursor/scrollbar placement. Exported Preferences contain
**380×242**, Monaco 9, 128 history rows, windowed mode. Normal Quit/reopen
restored that smaller geometry (screenshot retained). Original **66×24** was
then restored and confirmed at a responsive prompt. The `prefs` builtin writes
its display directly; its redirected `resize-start` file was empty, so it is
not used as geometry evidence. On-disk Preferences and screenshots are used.

## Deployment, preservation and limits

Private archive **SE-Resize-AB.sit.bin**, 1346560 bytes, SHA-256
`4c0ef4c82e4c534e93850a0943c6743d65cd634d1e0532895dc5c0743c55d2b5`.
Downloaded with wget to **Macintosh SE volume root**; guest checksum
**3498581244 / 1346560** matches host. The established stored StuffIt writer
from the local MoofTCP tooling (SitStill MIT implementation) was used;
independent macunpack verified all three resource forks and APPL/CLRC metadata.
Exact source/application hashes are in `identities.json`.

MacExtract expanded into **Macintosh SE:SE Resize AB**, containing
**Resize Before**, **Resize After**, and **Resize Clarice**. Their native resource
sizes are 450253, 450286 and 445428 bytes respectively. The known-good
**Macintosh SE:SE Renderer AB:Candidate Clarice:Candidate Clarice** (`0f6e2b7`)
and the installed main Clarice were preserved. Original results were exported
before the corrected run could overwrite the new test folder's `Core-*` files.
Previous benchmark evidence was not overwritten.

The earlier control timeout occurred before any new runtime executed; after the
user restored SEControl, both tests and ordinary checks completed without a
system-error dialog. An extractor folder-selection error was dismissed and the
new destination was confirmed before extraction. Neither event establishes a
renderer fault or resolves the SE's wider historical instability.

The corrected normal test application remains open with original geometry.
Serial/Telnet settings, System, networking, SEControl, unrelated software, main
and published distributions were not changed. Temporary HTTP/FTP services are
stopped; the shared SEControl listener remains available. No general performance
campaign or repeated page/redraw suite was run: their accepted Snow results and
previous physical evidence remain separate.

Focused resize acceptance **passes**. Next step is review/integration only when
explicitly authorised. This task stops here.
