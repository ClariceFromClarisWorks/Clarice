# Clarice performance evidence

30 November 2026. Baseline stock SE, 8 MHz 68000, 4 MiB, System 6.0.8 target; partition 768 KiB.
This consolidates existing measurements. **No benchmarks were run for this handover.**
Do not add unrelated percentage improvements or turn a synthetic total into a
score for everyday use. Exact fixture/build/method takes precedence over a headline.

## Reading the evidence

Guest TickCount is approximately 60 Hz **elapsed** time, including native waits/
event work. Host endpoint/login/capture latency includes transport and observation.
Normal 68000 builds and opt-in profilers are separate. First means first in the
recorded receipt/guest state, not proven cold host/SD caches. Native File Manager
API ticks are not measured SCSI seek time. Ranges/first/worst are retained where
available; omitted ranges are not invented. Never sum overlapping phase counters.

## Physical Macintosh SE

### Renderer: keep the different acceptance generations separate

The published v0.6.0 notes/user-approved later 0f6e2b7 brief report these original
0c61cd6→combined candidate totals: 100 insert/delete pairs **9.27→5.13 s**;
24 sparse scrolls **2.73→2.07 s**; 24 dense scrolls **2.63→2.30 s**;
12 partial exposures **3.77→1.73 s**. Page scrolling was reported unchanged and dense
redraw preserved. These are **reported accepted headline values**, not newly
recomputed medians in this handover: the exact later small-update raw A/B run was
not located in the bounded primary-report review. Do not manufacture ranges or
substitute an older candidate's raw record. This provenance gap needs reconciliation
before another numerical before/after claim; it does not authorise a new benchmark
campaign or a rewrite of the immutable published release.

An earlier directly retained physical A/B at `a702812` is a **different candidate**:
[local report](../../Clarice-Terminal-SE-Validation/outputs/terminal-se-validation/REPORT.md),
Git object `a702812:outputs/terminal-se-validation/REPORT.md`, raw hardware records
in that branch. Three batches; totals exclude setup/logging/pixel oracle.

| Earlier A/B workload | Original median [range], ticks | Earlier candidate median [range] |
| --- | ---: | ---: |
|100 insert/delete |544 [508–556]|485 [474–500]|
|24 dense one-line scrolls |152 [150–167]|159 [136–159]|
|24 sparse one-line scrolls |160 [147–167]|146 [141–155]|
|12 partial exposures |218 [205–226]|103 [101–111]|
|24 repeated pages |415 [396–425]|429 [422–433]|
|12 dense redraws |241 [239–252]|242 [238–258]|
|12 resize/reflow |733 [704–745]|791 [787–806]|

These older 485-tick edit and 791-tick resize medians must not be labelled as the
later 308/766 or corrected 707 figures. The report has 466 pixel comparisons without
errors. Native slider observation later found correct repaint but perceived lag;
SEControl's failed drag is not a measured scrollbar-handle regression.

### Focused final resize correction: directly pinned matched physical evidence

[Resize report](terminal-resize-physical/REPORT.md), baseline 0f6e2b7 versus the
span-copy source correction subsequently committed 2c2bcad. Same CLARICE_RESIZE_PROFILE
pair, 66×24 Monaco 9, 128 history rows, 48 dense lines, 12 alternating width changes.

| Measure | Baseline | Corrected |
| --- | --- | --- |
|Three complete batches |755/795/787 ticks|710/707/700 ticks|
|Median [range] |787 [755–795]|707 [700–710]|
|Worst individual resize |74 ticks|68 ticks|
|Median reflow stage |228 ticks|145 ticks|
|Median native sizing / repaint |333 /223|331 /231|

Complete median 13.12→11.78 s; no Preferences writes in the timed fixture.
104544 cross-build pixels match, geometry survives Quit/reopen, warmed heap stable.
The original renderer was not rerun with this instrumentation; do not ratio 707
against the earlier uninstrumented 725 as a new matched comparison.

### Consolidated build 1986 physical acceptance

[Report](physical-1986/REPORT.md), [raw timings](physical-1986/performance.json),
[quiet recheck](physical-1986/listing-recheck-summary.json). Recorded normal geometry is Monaco 9, 69×26, 128 history rows; the 80-column pixel
fixture was separate and original 439×296 Preferences were restored. Guest `time`
output's hundredths display yields nearest ticks; host capture is excluded. Initial matrix
had occasional captures; quiet listings had no capture/input during timed work.

| Complete operation | Samples, ticks | Median / range |
| --- | --- | --- |
|10-entry redirected ls-lah |107/56/65|65 /56–107|
|1000-entry plain, quiet |726/554/563|563 /554–726|
|1000-entry long, quiet |1188/1263/1240|1240 /1188–1263|
|8 KiB numeric sort |518/381/287|381 /287–518|
|20 appends |796/703/733|733 /703–796|
|100 function/printf shell loop |3299|single 54.98 s|
|64 KiB numeric sort |3988|single 66.46 s|

Historical 1985 long listings 1085/1231/1055, median 1085 versus new 1240: about 14.3%
higher, ranges overlap, no fresh controlled A/B, Core CODE except build constant
and ls bytes identical. No disk/SD/fragmentation/network cause is established.
Sort 64 KiB is close to historical 1985 median 3985, not a new speedup claim.

Update recovery was cancelled after 33942 guest ticks (565.7 s **whole invocation**),
then resumed successfully. Native Core staging 2949 ticks/49.15 s and verification
1519 ticks/25.32 s; retry recovery and post-relaunch finish each took minutes.
These are not renderer or typing latencies. This is a major ordinary-use bottleneck.

### Sort, authentication and memory

[Physical 1980 sort](physical-1980/REPORT.md):8 KiB lexical 13.66→3.90 s,
numeric 27.60→4.51 s; 64 KiB previously OOM versus completed 64.73/70.21 s lexical/
numeric. These are single observations, not medians. The old executable outside /bin
pays full validation while installed sort has a receipt, so total startup is not
perfectly matched. Recorded 8 KiB lexical execution excluding load is 740→180 ticks.
Printed seconds and ticks/load represent different reported boundaries; preserve
the labels and raw data rather than assuming every column is the same interval.

[Authentication](private-lan-auth-20261129/REPORT.md): ordinary full-login samples
1.714/1.530/1.612 host seconds, median 1.612; password→prompt median 1.270.
Diagnostic derivation 37/40/37 guest ticks, median 37 (~0.617 s). Earlier sequential
1000-round ordinary median 20.916 s; this is a policy/cost change to 32 rounds, **not**
equivalent password-storage strength or an interleaved transport-only comparison.
1986's 27 reconnects needed 0 retries; endpoint medians 2.09–2.39 host seconds include
negotiation/authentication and different session conditions.

1986 three service stops returned native system free 51156/largest 23932 exactly;
idle listening free 30456/largest 23592. Extra native reconnect block 20692 B(+allocator
header) while connected, released on stop. Portable retained command counts 0.
App/system/stack/native caches are different measures. Historical vi release 1979
reported small residual differences after purging; not proof of a progressive leak.

## Ordinary 68000 Snow

### Final renderer integration

[Source/measurements](terminal-final-integration/REPORT.md), normal-video Plus 4 MiB,
Monaco 9, 66×24, three repetitions. Original 0c61cd6 versus integrated a74171f;
original records are retained controls, not newly rerun for the integration task.

| Fixture operation | Original median ticks | Integrated median [range]; worst unit |
| --- | ---: | --- |
|Initial 24-line output |24|24 [23–24]; 24|
|Append one line |16|16 [15–16]; 16|
|24 one-line scrolls |134|110 [109–111]; 5|
|100 insert/delete pairs |431|260 [255–260]; 3|
|12 quarter exposures |168|80 [80–81]; 7|
|12 resize/reflow |552|482 [482–482]; 41|
|24 repeated pages |334|331 [331–332]; 14|
|12 dense redraws |193|180 [180–180]; 15|
|100 append, one final paint |30|30 [30–30]; 30|
|100 selection updates |15|18 [17–18]; 1|

466 checks, 12 cross-build viewports, later 305-check font/terminal suite and final 1986
native scroll 24 bursts/20 views/153 scrollbar checks pass. Selection's small quantised
increase is disclosed; no whole-renderer speed score or host-capture timing claim.
TE 32 K 2fb2b27 is comparison research, not imported engine code. TextView/WASTE research
is in [terminal-text-engines](terminal-text-engines/REPORT.md); no copied code claim.

### CLX startup and shell throughput

[Relocation](command-startup-relocation/REPORT.md), original 15f6d41→107c9f2→4120011,
same normal 68000/4 MiB/66×24 fixtures, three ten-command batches:

| Ten-command batch | Original | Path/catalog | Plus relocation |
| --- | ---: | ---: | ---: |
|basename |764|676|673|
|small ls |713|626|624|
|short cat |726|641|638|
|minimal awk |1465|1380|1349|
|basename pipe cat |1475|1296|1289|

Detailed diagnostic warm basename 36→30 ticks for path correction; native API subset
23→18. First checksums remain costly (95→86 basename ticks). Compact ordinary awk
relocation 17→14 ticks; strict whole-command 331→330. Inner-stage gains do not imply
an identical percentage for all commands. [Full accounting](command-startup-deep/REPORT.md).
No new persistent cache/ABI/allocation, same BSS; physical matched startup A/B remains unmeasured.

[Integrated shell 1984](performance-rollup-1984/REPORT.md), 33ef74f→110dc2a,
normal/System 6, same tool bytes. Full verify raw 31205/30258/30257→16207/13587/12084.

| Complete workload | Before median ticks | After |
| --- | ---: | ---: |
|Full 50-tool verify |30258|13587|
|10 pwd /10 basename /10 one-entry ls |109 /435 /443|61 /358 /379|
|100 appends+initial write |8074|2578|
|8 KiB /64 KiB sort |161 /1482|129 /1429|
|8 KiB sed /awk /literal grep |261 /375 /154|223 /339 /122|

Independent shell-only report has 58 pwd, 378 ls and 8073 appends controls; integration
uses 61/379/8074. They are separate recorded runs, not transcription fixes.
After verify free 309512→364030 and largest 304670→313004 include active outer AST;
not a resident-memory win at idle. Simple-command frame+48 B; recursive diagnostic
minimum 13876→13248 (-628), both normal builds hit existing limits/recover with 0
retained ownership. No production 8 KiB emergency guard was shipped.

### Text utilities, HFS and file operations

[Sed 1983](sed-integration-1983/REPORT.md): 16-byte records, three matched normal
trials/cell including loading. Literal 1/8/32/64 KiB medians 237/952/3393/6657→
159/290/730/1331 ticks; capture controls 179/460/1424/2690→180/466/1425/2703.
228 host differential/88 paired guest trials, 12 host cancels. Literal peak 13464→11416 B;
CLX+344 B, loaded+256 B. ASCII-alphanumeric 1..15 byte pattern/line≤256 eligibility;
no universal regex speedup. Smaller later rollup literal 221→226 ticks overlaps.

[NetBSD 1980](concurrent-development/REPORT.md): lexical/numeric 8 KiB 9.66/19.55→
3.71/4.21 guest seconds; 64 KiB OOM→37.81/43.55 s. Three-run matched agent fixtures.
CLX 29824→42368 B, loaded 20864→30080 B; 1 KiB peak 13516→45255 B, 64 KiB~72–74 KiB,
no permanent cache. Grep/awk remain upstream; the 1981 study (Git 4e3ec82,
`campaign1981/REPORT.md`) measured full-verification module costs, not installed
fast-path latency. Do not compare its 194.5 grep/574.5 awk ticks with the shell table
as if fixtures/verification policy were identical. Sed and shell recommendations
from that study are now integrated; other rank suggestions are not new authorisation.

[HFS 1985](hfs-reconciliation-1985/REPORT.md):1000 files, three trials except listing
five-run recheck. First/last/broad Tab 319/317/424→18/145/162 ticks; gre 56→23,
sor 75→39. find 715→564; du-a 1080→563; du-s 418→419. Plain ls 374→372; long 604→618,
with overlapping ranges/no reliable long-listing speed change. Live Finder changes
stay visible. Native probe jumps can still take~109 ticks in an isolated slow call.
Guarded direct-reader 221 warm-ls/42 broad-Tab ticks belong only to experiment d97b093,
not production performance or a physical-SE claim.

[File progress](file-progress/REPORT.md):320 KiB two-fork copy, normal 1882 Core,
first 6.75→6.00 s; repeated 6.86→7.16 s (+4.4%), loader 58→72 ticks. Progress/correctness
benefit, not a throughput gain; no matched current 1986 physical copy result.
Native fonts add dialog-time inventory costs; no discovery in typing/scroll hot
paths. [Font integration](font-integration-1982/REPORT.md) retains actual installed
strikes and 330/305 diagnostic evidence; 40 typing events 32 ticks/worst 1 is diagnostic.

## Instrumented editor and older startup attribution

[Editor response](editor-response/REPORT.md), Snow Plus 4 MiB/68000, ordinary 8 KiB
128-line file, 120 alternating moves, startup excluded. Diagnostic guest event→paint:
vertical 232–233→83–85 ms, horizontal 180→52 ms with Core cursor-only plus vi clean-motion
changes. Vi format/compare 752→61 ticks; isolated cursor benchmark 981→108 ticks is an
inner-path attribution, not the complete editor speedup. Status/output and changed
rows still dominate scrolling. The requested Snow×1.2 SE estimate is **not** a
physical result. Real sustained keyboard repeat on current 1986 remains unqualified.

[Earlier parser/CLX 1961](userland-perf/REPORT.md) records an 8 KiB 128-command script
210.48/209.93→30.95/30.58 guest seconds after removing quadratic unread-byte copies.
Those numbers precede the 1984 shell campaign and use another harness; do not compound
percentages. Host parser CPU 8 KiB 0.651→0.184 ms and 32 KiB 8.469→0.844 ms are host-only.
Portable shell allocation peaks 8472→250 B for a no-op are also host-size measurements,
not Macintosh total RAM. See [elastic-shell evidence](shell-elastic/RESULTS.md).

## Host-only and rejected experiments

Host allocation peaks/ASan/call counts establish correctness/ownership, not 8 MHz
Macintosh speed. The native-realloc experiment a46168d and BusyBox comparison a2a9595
stay isolated. Failed glyph/dispatch/source-extraction harnesses are not passing
production tests; release's stale dispatch helper fixture was corrected.
Serial 1 KiB first unpaced trial failed; 94-byte baseline also froze later. No accepted
speed comparison. User-reported PB 1802.5–2.8 KiB/s is not an SE measurement.

## Five remaining real-SE bottlenecks

1. Multi-minute recovery preparation, verification and update --finish/relaunch.
2. MultiFinder/command-pump gaps, delayed activity/input and helper progress.
3. Large/late HFS enumeration and synchronous File Manager outliers.
4. Changed-text/status work during vi scrolling and sustained keyboard repeat.
5. Long sort/shell workloads still occupy the real SE: 64 KiB numeric sort 66.46 s and
   100 function/printf loop 54.98 s in the 1986 single observations. CLX/native overhead,
   event fairness and tight system heap need attribution rather than a resident
   cache; the detailed startup split is Snow evidence, not a physical phase profile.

Prioritisation/acceptance briefs are in [ROADMAP](ROADMAP.md). Reconcile the renderer
headline provenance first when reporting gains; retain raw older/corrected fixtures.
