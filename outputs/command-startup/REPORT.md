# Small-command startup investigation

29 November 2026. Isolated `codex/command-startup-20261129`, baseline local main
`15f6d418039b6f8d22567d8da4959822d121b3a2`. Main, font Preferences, utility
qualification, physical hardware and releases are untouched.

## Finding and bounded correction

Warm small external commands spend most of their time in pathname lookup and
loading, not terminal painting or upstream command execution. The loader resolved
the same pathname once to open the executable, then again before receipt checks.
Retain the already resolved name in its existing invocation-local buffer. The
second namespace traversal is eliminated; no resident cache, new allocation,
ABI change, verification omission or utility change is involved. All identity,
receipt, checksum, relocation/import validation and post-load identity checks
remain. No cooperative yield occurs between initial resolution/open and receipt
identity validation. Error paths retain their existing retry/revocation handling.

Research reused the accepted `outputs/userland-perf/REPORT.md`, current loader
and native HFS namespace implementation, the sorted import lookup, and the genuine
mrsh parser/runtime sources. Those earlier improvements are already in the baseline;
no duplicate implementation or borrowed third-party code was added. Retaining an
already resolved native path is the smallest native/reusable change. It saves one
HFS namespace traversal per image load, with no persistent RAM cost.

## Matched diagnostic Snow evidence

Normal 68000 CPU/no FPU, 4 MiB, System 6 fixture, Monaco 9, 66x24; same pinned
Retro68 and Snow controls as accepted terminal tests. Snow runs at video speed.
The existing fixture reports System 0607; this is not new physical 6.0.8 evidence.
Exact fixture paths/hashes are in inherited terminal-layout-share/provenance.json.
Only private cloned disks are mounted. Three accepted 1979 utility payloads
(basename, ls, cat) are copied unchanged into each clone.

Seven executions per command, first separately and six warm samples. Guest 60 Hz
TickCount, never host capture latency. CSVs retain individual samples and phase
counters; measurements do not time logging or preparation of the blank viewport.
Total includes parsing through final explicit presentation, excludes command echo,
history disk recording and initial keyboard processing. Parser counter is parse
work only, not expansion; remaining shell work is included in total.

| Command | First before/after ticks | Warm median before/after ticks |
|---|---:|---:|
| `:` |32 / 32|3 / 2.5|
| builtin `pwd` |8 / 8|4 / 3|
| `basename /tmp/example` |80 / 76|37.5 / 34.5|
| explicit `/bin/basename` (already warm) |37 / 34|37 / 34|
| `ls /tmp/p2-text` |82 / 79|42 / 39|
| `cat /tmp/p2-text` |78 / 77|41.5 / 39|

Do not attribute builtin tick-level movement to the loader correction. First here
means first invocation within this session, not a claim of cold host/HFS caches.
Explicit-path basename follows PATH basename and is already warm.

Warm basename phase medians: parser3 ticks, lookup7, loading23→20,
file reads/open9.5→9.5, verification-receipt work8.5→5, import resolution1→1.5,
relocation1→1, loader preparation2.5→2.5. Stage medians need not sum to total.
Full first-use checksum verification is21–25 ticks; receipt creation adds I/O.
The current advisory receipt policy is preserved, not bypassed for speed.

First stdio-pool preparation2→3 ticks (quantisation), repeat0. Basename's entire
loaded entry, including its port runtime setup, upstream execution and port
cleanup, is a warm median1 tick. These internal stages are **not individually
resolved** by this Core-only probe; their aggregate bounds their individual cost.
Native ls/cat do not use the upstream port stdio startup. Loaded execution is
approximately4–7 ticks including native file/catalog operations and event yields.
Loader teardown is0–1 ticks. No runtime-init optimisation is justified here.

First output is measured at the stream write; first framebuffer appearance is
bounded by that write and the explicit final presentation, not directly timestamped.
Warm basename write median36.5→33.5 ticks; final total37.5→34.5. Short-output
presentation adds0–1 ticks normally; first builtin pwd paint costs4 ticks.
These bounds do not claim precise sub-tick rendering or keyboard-to-pixel latency.

## Memory and compatibility

Loader allocation sites remain three (image, relocation metadata, argv), all
freed as before. No new heap allocation; basename invocation-owned peak1620B,
remaining0; native ls/cat report0 owned heap. Diagnostic warmed free/largest heap
is identical375654/373154 throughout both external-command sequences. Newlib's
existing first-use FILE pool remains an intentional bounded retained allocation.
Internal Toolbox allocation counts and peak stack are not measured.

Ordinary final build resource fork445428→445427B; MacBinary445568 unchanged;
text243400→243420, data35296→35276, BSS41464 unchanged. The Pascal pathname
scratch now resides in the loader rather than its old open_path helper frame;
no persistent buffer is introduced. Exact ordinary binary hashes are in
build-identities.json. Diagnostic counters/harness are compile-time opt-in and
absent from ordinary builds.

Host ASan/UBSan:92 loader/installer/failure/cleanup cases,15 command-selection
cases,203 ordinary/205 profiling import bindings,48 shell comparisons and3
cancellation cases pass. The broad legacy updates.py entry point could not finish
because this fresh worktree has no prebuilt packer core.o fixture; its actual
loader executable was run directly and passed. No packer change is involved.

The first guest driver falsely recognised the completion string in the executable;
it was corrected to require the preceding output newline. That run is excluded.
The first ordinary timing script used unsupported `time { ... }`; it is excluded
and replaced with `time sh -c ...`. Neither was a product defect.

## Ordinary-build complete-command confirmation

No diagnostic defines in either application. Three ten-command batches per case,
normal video speed, identical private disks/settings, unmodified accepted utility
payloads, full output to terminal. Shell `time` uses guest TickCount; displayed
hundredths are decoded back to their unique guest ticks in measurements.json.
These totals include nested sh parsing/loop/setup and incremental terminal work;
`time` begins after the outer command is parsed. They are complementary to the
instrumented parse-through-presentation samples, not interchangeable with them.

| Case | First invocation before/after ticks | Three warm 10-command batches before | After | Median reduction |
|---|---:|---|---|---:|
| `:` |0 / 0|166,162,161|166,161,161|tick noise|
| builtin `pwd` |0 / 0|170,191,219|174,191,219|0%|
| basename |107 / 101|691,676,676|672,644,642|4.7%|
| ls, one file |86 / 83|664,648,648|617,614,614|5.2%|
| cat, 17-byte file |85 / 81|660,671,659|628,637,626|4.8%|

This is roughly3.2–3.4 ticks (53–57 ms of guest time) saved per warm external
invocation in the complete batch. A stronger standalone7–8% claim belongs only
to the controlled short-history diagnostic fixture, not these growing-history
ordinary runs. Builtin drift overlaps and is not a regression attributed to this
external-loader-only change. First-command setup remains expensive: the initial
no-op in the diagnostic takes32 ticks on both builds. Its unattributed shell/setup
residual is not silently assigned to CLX loading or rendering.

Exact basename and cat pipeline output files pass byte checks. Missing file=1,
invalid cat option=2, successful commands/pipeline=0. Candidate ordinary keyboard
Command-period cancellation returns130, next `echo alive` completes, normal Quit
returns to Finder. Ordinary samples retain zero invocation-owned allocations;
warmed free/largest heap remains bounded rather than declining. Large first-use
heap changes include the existing terminal compositor/stdio allocation as history
fills; they occur on both builds and are not newly retained by this correction.

All50 accepted standard CLX images also pass actual loader validation/import
checks in the host harness (validation, not execution/utility requalification).

## Decision and limits

Retain only the resolved-name reuse. It merits a focused physical SE first/warm
basename/ls/cat A/B, output/pipeline/cancel and heap check before integration. No
physical speedup or physical acceptance is claimed. No renderer development,
persistent cache, verification-policy change or new runtime architecture is needed.
Internal port-runtime stages and exact first framebuffer time remain bounded,
not individually instrumented; further invasive utility instrumentation is not
justified by their small aggregate cost for this correction. Physical storage
can change the relative HFS cost, so Snow cannot supply a hardware percentage.

Candidate stays isolated; no main merge, push, release/tag, canonical package or
physical installation change. Stop after this focused optimisation.
