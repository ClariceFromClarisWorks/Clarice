# Deeper CLX startup pass

29 November 2026. Isolated `codex/command-startup-20261129`, continuing **2a5240a**
and retaining its validated native-path reuse. Original baseline **15f6d41**.
No main, release, canonical distribution, utility qualification, font Preferences
or physical Macintosh change. Memory/cache feasibility was coordinated through
its existing chat; no resident cache is implemented here.

Normal artifact: `work/startup-deep-normal/Clarice.bin`, private build identifier
**2026111979** retained from the baseline (not a release/version bump), 445568 B.
SHA-256 `fa55ccae03d68a2f24fda19e3691645eb7f53859d11d5a51404cdcd7e06d451b`.
Resource fork SHA-256
`b9517fab177df9088ac06fc527c92d7084930037dd641770bed15573bb5f8acf`;
all resources are byte-identical to the preserved ordinary acceptance artifact.
All original, initial, normal and diagnostic identities are in
`build-identities.json`. MacBinary timestamps can differ without code changes.
Other authorized chats advanced development main during this task; both observed
main references are recorded in `provenance.json`. This task did not modify main.

## Accounting and evidence

Same pinned Retro68 68000/no-FPU compiler, private System 6 Snow Plus, 4 MiB fixture,
Monaco 9 / 66×24, video speed as the accepted startup pass. Existing OS provenance
caveat remains: guest SysEnvirons 0607, target physical System 6.0.8 untested here.
Four diagnostic runs per workload (first plus three warm), three ordinary batches
of ten. Guest TickCount at 60 Hz, no host capture time. Exact source/build identities
and raw samples accompany this report. File Manager call durations are **native
API time**, not physical disk-seek/cache-miss measurements.

The detailed probe partitions each total into exclusive shell, parsing, path,
open/header, receipts, loader preparation, reads, validation, imports, relocation,
entry/runtime, cleanup, output, paint and events. For every accepted sample the
sum equals total exactly. Native API and allocation times are overlapping subsets
of their parent stage. Tick sampling cannot resolve every individual short call;
counts and bounded repeated workloads accompany it. Timing overhead is present
in both detailed builds; ordinary builds have no diagnostic hooks.

The frame endpoint is after native paint completion; first stream write may be
to a pipeline spool, so pipeline stream-first is not terminal-first. Fixed empty
viewport setup and report writing are outside timing. Keyboard scan, command-line
echo and history-file recording are not inside the diagnostic total. The ordinary
`time` suite includes command dispatch/loader/utility work and sh-loop setup, but
not its outer parser; the detailed probe covers that parsing separately.

## Changes retained

1. Keep 2a5240a's resolved-name reuse within module loading.
2. Command selection uses existing `cli_resolve_info` to reuse the final catalog
   result instead of immediately querying the same object again.
3. Pass the selected native pathname directly into the synchronous loader. No
   event yield occurs between selection and that open; there is no stale retained
   lookup cache. Scripts, explicit checks/installations and embedded updater paths
   retain their existing routes and full validation.
4. `clx_identity` reuses the unique volume reference already bound by `info` for
   its catalog operation, rather than enumerating mounted volumes again.

Both FCB/catalog identity checks remain, before and after reading/validation.
Receipt matching/revocation, full hash on first/unmatched/strict launches, bounds,
imports, relocations, error statuses, cancellation and allocation ownership are
unchanged. There is no CLX format, ABI, required-runtime or import-table change.

Research reused the accepted native HFS/volume/namespace and prior loader reports,
actual source and genuine mrsh/port runtime, rather than introducing a new loader.
No third-party implementation is copied or rewritten. Existing authorship remains.

## Detailed phase results

Warm medians below compare 2a5240a with the deeper path/metadata correction.

| Workload | Before | After | Native API subset before/after |
|---|---:|---:|---:|
| builtin `:` |3|3|0 / 0|
| builtin `pwd` |3|3|0 / 0|
| basename |36|30|23 / 18|
| ls, single file |39|34|27 / 23|
| cat, short file |41|36|29 / 24|
| awk BEGIN print |101|95|56 / 54|
| basename pipe cat |108|90|75 / 58|
| five repeated basenames |245|195|184 / 139|
| five builtin no-ops |15|14|0 / 0|

Warm basename stage medians:

| Stage | Before | After |
|---|---:|---:|
| parser |3|3|
| residual shell/argument handling |1|1|
| PATH/catalog selection |8|6|
| executable open/header reads |6|2|
| receipt processing |5|5|
| loader preparation and closing metadata |3|3|
| payload/metadata read |4|4|
| header/checksum processing |0|0|
| import resolution |1|1|
| relocation validation/application |1|1|
| runtime+utility entry |1|1|
| loader unload |0|0|
| output feed |0|0|
| paint |1|1|
| event servicing |3|2|

Medians do not sum; individual complete samples do. First-use checksums remain
costly: basename 95→86, ls 77→70, cat 78→72, awk 419→412 ticks in this profiled pair.
First is first invocation/receipt state on a fresh clone, not proven cold host
storage caches. Warm basename frame samples 38/36/35→33/29/30; median 36→30.
The no-op first invocation remains 32 ticks on both builds: that first-use shell
cost is not attributed to the CLX loader.

Per warm basename native calls: opens 3, reads 6, closes 3, EOF 2, FCB 2 unchanged;
catalog 7→4 and volume-information 20→10. File reads include type probe, header,
payload/metadata and receipt. CLX execution loads the data fork; resource fork
length is identity metadata, not another utility image being loaded. Native
operation count is not a disk-access count: the Macintosh disk cache may serve
those reads, while catalog traversal/driver/API work still costs CPU time.

## Larger images and limits

Accepted basename: 7940 B image, 234 relocations, 32 imports, 12844 B file.
Accepted ls/cat: 10056 B image, 190 relocations, 41 imports, 15008 B file.
Accepted awk: 137960 B image, 3963 relocations, 64 imports, 189644 B file.
Awk's relocation table alone is 47556 B (about 25% of its file). Warm reads 40 ticks
and relocation checks/application 17 ticks explain why pathname savings matter
less there. The current format materialises BSS and fixed-width metadata; it has
no trusted zero-fill-range descriptor allowing the loader to skip arbitrary
payload bytes. No format revision or validation bypass was attempted.

The same-operation redundant work was avoidable and removed. Remaining native
calls are **not declared inherently unavoidable**. Reusing an open descriptor or
an image across invocations would need different ownership/invalidation evidence;
cache feasibility remains in the separate investigation. Tiny imports/relocations,
small allocation/clearing and already-guarded cleanup show no large unexplained
inner-loop bottleneck. No broad renderer or parser rewrite is justified here.

## Acceptance and costs

Host ASan/UBSan: 92 loader/install/failure scenarios on the existing route, repeated
92 on the selected-native route; 50 actual standard images/imports; 203 normal / 205
profiling bindings; 15 command-selection cases; namespace same-operation metadata,
links/dot/dotdot, volume ambiguity/failure and cross-volume rename regressions;
48 shell comparisons and 3 cancellation cases pass. Actual identity helper checks
verify exact receipt bytes, four FCB/catalog mismatch cases and three native errors.

Compiler stack-usage reports: sh_dispatch 2796 B unchanged, loader 2860 B unchanged,
selection helper 684→172 B. The passed native name is at most 255 bytes and uses a
256-byte transient local, not persistent storage; the compiler fits dispatch into
its existing maximum frame. These are compiler frames, not a new measured peak
stack depth. No new allocation site or retained executable/context is introduced.
Normal BSS 41464 B and 768 KiB application partition unchanged. Exact code/resource
size comparison is recorded separately; profiling wrappers are absent normally.

Excluded evidence: the first detailed wrapper experiment failed because native
Pascal-callable exports were wrapped with C calling conventions; corrected wrappers
preserve those signatures. Interrupted deep-before is excluded. Preliminary host
orchestrator syntax/path typos were corrected before acceptance. Native production
calling conventions/imports were never changed. Temporary baseline source swaps
were completed/restored before subsequent builds; no running guest disk was mounted.

## Runtime separation

Private rebuilt basename/awk probes mark runtime entry, upstream entry and cleanup
through the existing stats binding, only in the profiling application. They do
not replace installed/published tools, and their absolute timings are not mixed
into the unchanged-tool A/B. Warm basename initialization 1 tick, upstream 0 sampled,
cleanup 0 sampled. Five basename invocations accumulate 5–6 ticks initialization,
0–1 upstream and0–1 cleanup. Warm awk initialization 1–2, upstream 6, cleanup 1.
Event servicing, output and paint are accounted separately; no unmeasured runtime
block is being silently called utility execution. The instrumentation adds calls
and code, so these are diagnostic costs rather than exact ordinary-build minima.
No runtime/command-context caching or ownership relaxation is justified by this.

## Expanded ordinary-build confirmation

Fresh matched 2a5240a→deeper-candidate normal binaries, same full script/AST and
unchanged tools. Three ten-command batches, total guest ticks:

| Workload | Before batches | After batches | Median reduction |
|---|---|---|---:|
| no-op builtin |209,206,209|211,206,209|0%|
| pwd builtin |215,236,264|215,235,264|noise; overlapping|
| basename |743,730,731|699,676,675|7.5%|
| ls single file |691,680,679|627,626,625|7.9%|
| cat short file |693,701,692|641,648,639|7.5%|
| awk BEGIN print |1784,1430,1428|1477,1380,1376|3.5%|
| basename pipe cat |1407,1408,1408|1330,1296,1295|8.0%|

The expanded script differs from the earlier five-case script. Controlled
retained-AST measurements below establish a significant heap-context effect.
Do not combine the initial pass's 64-tick mean
with this fixture's 67.6-tick mean to claim a regression, or multiply unrelated
percentages. Fresh original-main results below provide the matched cumulative
comparison. First standalone basename 108→103, ls 83→84, cat 82→76, awk 440→435.
The one-tick first ls movement is not a repeatable regression (single first sample).
Pipeline first `time` covers its first stage only and is excluded from whole-
pipeline first-latency claims; the diagnostic and enclosing batches cover both.

All ordinary runs check exact basename output and cat pipeline bytes; statuses
0 success, 1 missing file, 2 invalid option, 130 keyboard cancellation; prompt recovery
and normal Quit. Remaining invocation allocations stay 0. First-use compositor,
stdio and awk-related settling is separated from warmed repeated free/largest
readings. No progressive retained-command allocation was observed.

Ordinary resources versus 2a5240a: CODE1/resource fork −4 B, MacBinary unchanged,
BSS unchanged. Diagnostic-only context/paint refinements were rebuilt ordinarily
and compared resource-by-resource: byte-identical to the tested normal candidate.

## Cumulative normal-build result

Fresh original-baseline, initial-correction and final-candidate builds use the
same expanded fixture. Median guest ticks for ten invocations; each median has
three batches. Ranges and all first samples are in `measurements.json`.

| Workload | Original 15f6d41 | Initial 2a5240a | Final | Original → final less time |
|---|---:|---:|---:|---:|
| `:` builtin |209|209|209|0%|
| `pwd` builtin |236|236|235|overlapping noise|
| `basename` |764|731|676|11.5%|
| `ls`, one file |713|680|626|12.2%|
| `cat`, 17-byte file |726|693|641|11.7%|
| `awk`, BEGIN print |1465|1430|1380|5.8%|
| `basename \| cat` |1475|1408|1296|12.1%|

Final complete-batch ranges: basename 675–699, ls 625–627, cat 639–648,
awk 1376–1477, pipeline 1295–1330 ticks. These are observed batch ranges, not
worst individual keystroke latency. Original first standalone samples are
112/91/85/444 ticks for basename/ls/cat/awk; final 103/84/76/435. Only one first
sample per build, so warm matched repetitions carry more evidential weight.

## Why a large shell script costs more than the clean-prompt probe

The 61–64 ticks reported by the initial pass, and the 62.6–67.6 ticks per small
command in this expanded ordinary fixture, are **not intrinsic CLX startup
constants**. To isolate context, the exact scoped probe was also run while the
expanded fixture's AST remained allocated inside an unexecuted `if false` branch.
Both cases clear the terminal before each measurement; the unused script does
no file I/O or output. Same profiled binary and private fixture, four runs each.

| Scoped workload | Small outer AST, warm median | Retained expanded AST, warm median |
|---|---:|---:|
| `sh -c ':'` |11|72|
| `sh -c` ten builtin no-ops |40|263|
| `sh -c` ten basenames |321|709|
| `basename \| cat` |74|137|

For ten basenames, warm stage medians rise as follows: shell handling 29→185
ticks (its measured allocation subset 21→150), parsing 18→110, loader preparation
37→81 (allocation 6→52), runtime 19→104 (allocation 5→51). File Manager work
remains approximately 190 ticks and paint remains 6. Saving/restoring context
itself increases 0→7 ticks. Shell allocation call counts remain 93 malloc/calloc
and 106 free calls in both contexts; calls inside separately compiled mrsh
parsing are included in parser time but not those wrapper counts.

The normal linked Retro68 `_malloc_r` disassembly calls native `_NewPtr` directly
(trap A11E); it is not an independent Clarice heap allocator. Thus retaining
many script objects measurably raises allocation-path costs across shell,
loader and utility initialization. This experiment changes the surrounding
scope as well as the retained AST; it establishes the context effect, not an
exact per-node model of Memory Manager internals. It does not establish that
all extra parsing time is allocation. No claim of unavoidable disk delay or
unaccounted fixed CLX overhead is warranted.

The compatible next investigation is reducing necessary short-lived allocation
traffic, with native low-memory/cancellation behavior preserved. A persistent
image cache would not address the builtin result. Replacing the allocator,
introducing parser arenas or changing upstream AST ownership is deliberately
not part of this pathname candidate; the findings were shared with the separate
memory investigation instead of duplicating its work.

An additional trace instruments the **exact ordinary script's `time` scope**,
without clearing its viewport or replacing its surrounding AST. The three
basename batches take 692/690/687 ticks versus ordinary 699/676/675; the probe
has measurable overhead and is used for attribution, not the speedup claim.
One actual 690-tick batch partitions exactly as follows:

| Exclusive stage | Guest ticks |
|---|---:|
| shell/argument handling |163|
| nested parser |83|
| PATH/catalog selection |58|
| executable open/header reads |21|
| receipt processing |52|
| loader preparation |69|
| image/metadata reads |40|
| checksum verification |1|
| import resolution |11|
| relocation validation/application |12|
| runtime and utility |101|
| unloading |1|
| terminal painting |54|
| event service |18|
| scoped context save/restore |6|
| **Total** |**690**|

The sampled header and terminal-feed stages are zero in this batch. Of the 690
ticks, 174 are inside wrapped File Manager calls and 242 inside allocation/free
wrappers; those are subsets, not extra rows. Parser-library internal allocations
and runtime memory-admission calls are not independently sampled, so this is a
lower bound on memory-management costs, not a complete allocator breakdown.
There is no unexplained entry-to-exit remainder outside the recorded stages.
For the equivalent no-op batch, 211 ticks partition into shell 125, parser 75,
events 4 and context 7, with **zero File Manager calls**.

The exact-script awk median sample is 1423 ticks: image/metadata reads 400,
relocations 169, runtime/utility 323 (214 allocation subset), shell 161, parser
86 and the remaining stages 284. The exact-script pipeline median is 1351 ticks;
context save/restore takes 170 and includes 160 allocation ticks in one median
sample. Its ten pipes perform ten native creates, deletes, rewinds and writes,
as well as 70 opens/closes. These results establish both filesystem and shell/
memory costs without assuming all latency is disk time.

In `deep-time-after.csv`, only **TIMEPROFILE** totals/stages are evidence: the
following human-readable `real` line includes diagnostic report writing and
must not be used. The `time` endpoint can precede a pending frame; the earlier
complete probe includes `term_present` and supplies the first-frame measurements.

## Low-memory, compatibility and recommendation

Both legacy and selected-native loader entries also pass cumulative admission,
contiguous-allocation failure, cancellation and recovery tests. Six independent
allocation/stdio/headroom failure cases return status 126 / memFullErr, preserve
existing receipts byte-for-byte and retry successfully. No descriptor or owned
allocation remains. Successful pressure recovery preserves at least 32 KiB
headroom. These are host fault-injection results, not physical low-memory claims.

The 50 pinned standard utility images are unchanged and pass real loader/import
validation. Host installer/update failure tests cover existing packages; no
package or runtime version, import binding, utility source or published payload
changes. The separate utility-qualification and font work are untouched.

Normal CODE/resource fork is 4 bytes smaller than 2a5240a and 5 bytes smaller
than original 15f6d41; MacBinary length and BSS are unchanged. No cache, persistent
allocation, new allocation site or application-partition increase. Warm ordinary
free/largest blocks settle within a few bytes rather than declining; all runs
report zero invocation-owned remaining allocations. See raw Runtime lines for
first-use pool growth and exact readings, rather than interpreting warmed state
as a promise that no global pool is retained.

**Recommendation:** this candidate merits focused physical-SE A/B testing of
first and warm basename/ls/cat plus a short pipeline, output/cancellation and
heap recovery. Snow establishes reproducibility, not stock-SE disk performance.
The remaining cost includes native catalog/read work, receipt checks, larger
image relocation and context-sensitive native allocations; it has not been
proven irreducible. Keep the candidate isolated until that acceptance and an
integration review against the then-current development tree. Stop here: no
merge, push, release, canonical package change or physical deployment performed.
