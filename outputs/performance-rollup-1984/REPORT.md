# Consolidated performance rollup — development 2026111984

**Recommendation: accept this verified local development rollup.** Keep physical
SE performance acceptance separate and do not activate or deploy automatically.

Starting authoritative main was **33ef74f3a2430f376e5a703039fe603829d38838**,
newer than reported build1983 product **846c867**. Final source product is
**110dc2ab27ff69dbe1e90e11519f4fc7d5af3aee**, build **2026111984**. Qualification
checkpoint c62eb9b precedes the build-stamp commit. Main contains the accepted
shell change as796e3b2 (selected from5f6d6de); no history rewrite or push.

## Workstream reconciliation

| Workstream | Disposition |
|---|---|
| Terminal rendering | Already integrated; a74171f ancestor, renderer source unchanged by rollup |
| CLX path/metadata and relocation | Already integrated107c9f2 /4120011; unchanged |
| NetBSD sort | Already integrated6b921a5; rebuilt payload unchanged |
| Native bitmap/font restriction | Already integrated8bf4248 /78859c4; unchanged |
| Sed ef562ef | Already selected by846c867; adapter/preparation source byte-identical; no duplicate cherry-pick |
| Shell5f6d6de | Applied cleanly to current main as796e3b2 after independent stack/ownership qualification |
| MultiFinder173bbe5, HFS readerd97b093, lessa06aa72 | Not ancestors; archived refs unchanged; not imported |
| Other unfinished utilities/TLS/unaccepted networking | No source imported |

Starting main already included reviewed Telnet prerequisites/private-LAN auth via
33ef74f. Those baseline files are preserved unchanged. Against the *published*
1983 package,49 utility payloads including sed/sort/vi remain byte-identical;
the sole changed managed utility is the Telnet client from the reviewed starting
main. This is not a new networking integration. No Telnetd experiment was selected.
The production diff versus actual starting main is exactly sh.inc, mrsh ast.c,
parser/word.c and the build identifier. ABI/import contract remains1.11.

## Shell stack gate

See [qualification](QUALIFICATION.md), compiler frames and raw stack transcripts.
Simple-command frame3456→3504 bytes (**+48**); dispatch2796 and source44 unchanged.
The invocation-local8-pointer vector and descriptor explain the cumulative cost.
A private source-copy diagnostic with an8KiB emergency guard let recursive calls
reach the existing production execution limit: both returned2 with **zero guard
trips**, minimum sampled headroom **13876→13248 bytes (−628)**. Both ordinary,
uninstrumented builds also returned2 at function/source limits, recovered to pwd,
reused copied functions37 times including a pipeline and retained no command RAM.

One63-AND script succeeds in both. More extreme multi-file AND chains hit the
private guard in both. These are inherited limits, not newly qualified nesting
capabilities. Production still uses its existing parser/source/execution limits;
no diagnostic guard, watermark, event loop or scheduler change is shipped.
Samples are not a universal stack bound for arbitrary utilities/Toolbox callbacks.
**No new practical failure was observed in the matched qualification cases.**

## Matched normal68000 performance

Same pinned System6 MultiFinder/4MiB fixture and managed1983 utility payloads,
three repetitions each, guest TickCount at60Hz; no host capture latency. Current
main33ef74f Core versus shell-only Core. Final sealed1984 CODE is byte-identical
to that qualified Core after replacing only its embedded build number.

| Complete operation, median guest ticks | Before | After | Less time |
|---|---:|---:|---:|
| Full50-tool verify script |30258|13587|55.1%|
| Ten pwd, short harness |109|61|44.0%|
| Ten basename, short harness |435|358|17.7%|
| Ten one-entry ls, short harness |443|379|14.4%|
|100 appends plus initial write |8074|2578|68.1%|
|8KiB NetBSD sort |161|129|19.9%|
|64KiB NetBSD sort |1482|1429|3.6%|
|8KiB literal sed, larger harness |261|223|14.6%|
|8KiB awk field selection |375|339|9.6%|
|8KiB literal grep |154|122|20.8%|

Full verify raw before31205/30258/30257, after16207/13587/12084. First runs use
fresh images; subsequent runs are warm. Separate larger-context ten-command
medians are277→27 pwd,805→342 basename and762→406 ls. Do not mix them with the
short-harness figures: retaining/releasing outer AST changes native allocation
cost substantially. Raw samples and ranges are in benchmarks.json.

For the already-integrated qualified sed in a separate smaller fixture, literal
samples are381/221/216 before and376/227/217 after (final1984:376/226/217); capturing
regex835/830/834→806/799/799 (final806/800/800). Thus isolated literal median moves
221→226 ticks (+2.3%) with overlapping ranges; this is not a universal speedup.
Literal and regex output bytes/status match, all invocations remaining=0. Both
Cores use the exact66992-byte qualified sed image,47232-byte loaded image. Its
conservative ASCII eligibility, regex fallback and cancellation remain unchanged.

Fresh ordinary native scroll/pixel operations at Monaco9/80 columns: baseline
2028/1997/1997, final2022/2031/1997 ticks. Median **1997→2022 (+1.25%)**, overlapping
ranges; not a meaningful speedup claim or a universal no-slowdown bound. No new
drawing work exists in the source diff. All pixel/staging comparisons pass.
Fast wrapped scrolling remains101ticks/worst9, with identical104544 rasterised
and1149984 moved pixels. Final40-event typing total33/worst1 tick.

## Combined correctness and memory

- Host sanitizers:48 shell comparisons,3 cancellation cases,11 compound ownership/
  control checks,196 adapter allocation failures,18 compound allocation positions,
  constructor and compact-literal OOM, argument growth, quoting/expansion, copied
  functions, late syntax error,64/65 AND boundary and here-doc cleanup pass.
- Sed differential228 cases and12 deterministic cancellations pass. Fresh sealed
  normal1984 performs literal/capturing-regex tests with exact bytes, success
  statuses and zero retained command allocations.
- Ctrl+C and Command-period both return130 and recover. BusyBox vi opens, scrolls,
  quits and returns to a working prompt without changing input. The tested vi
  bytes are identical to the final sealed utility (vi-identity.txt).
- Coherent seal validates all50 managed records/imports. Normal1984 guest checks
  all50 packages; repeated small sorts,64KiB lexical/numeric exact sorts, check
  mode, nested scripts, redirection and pipelines pass. Six runtime samples have
  remaining=0 and no retained sort temporary files. Ordinary Single Finder also
  passes source/function limits,37 copied-function calls and pipeline recovery.
-305 terminal/font checks pass: wrapping, cursor, selection, scrolling, exposures,
  resize and editor restoration. Saved Geneva migrates to native Monaco9, persists
  via the real dialog and survives Quit/relaunch. Existing native glyph paths and
  renderer are unchanged. Actual installed options remain Monaco9/12.

In the active outer ordinary harness, free/largest block309512/304670 becomes
364030/313004 bytes; these are **script-context** gains, not permanent idle RAM
savings. Final combined utility checks free/largest352368/352234→352232/352124,
system80760 at both ends, owned remaining=0. Post-native-scroll free/largest
325526/324294→325748/324578. Repeated diagnostic dialogs settle at334712/331416,
system75064; no progressive command-owned retention observed.

Core MacBinary448256→448512 (**+256 B**), CODE1 292139→292407 (**+268 B**).
ELF text+272, initialized data−16, BSS unchanged **41464 B**. Application partition
remains **768KiB**, no new persistent buffer/cache. Stack cost is reported above.
Snow fixtures report System0607 on a Macintosh Plus ROM/68000; the controlled
ordinary tests use normal noFPU builds. These are not physical SE measurements.

## Distribution and preservation

Core SHA-256: `a3fd3170be4e44ef5773469284bd21e9710cd07b31edafaedcc3c8ceea779852`.
Seal: `919701a4619712794ba016ab915658c47d60d786d9c521dd97d3c4a17c3cacce`.
Native kit: `0e6b3230a4de5703490986009e414cddfef697b258bf90dd1471b763dc0f6c2b`.

Installer ZIP, updater USTAR, native StuffIt/MacBinary and corresponding source
are cross-verified. HFS roundtrip and independent unar extraction preserve both
application forks and Finder identity for Clarice, Install Clarice and Recover
Clarice. All50 utility payloads,28 notices and1348 source members match manifests.
The240MB source includes the pinned runtime source and matching adaptations.

[Native System6 kit](http://192.168.1.112:8089/full/stage-1984/Clarice-1984-Installer.sit.bin)
· [Matching source](http://192.168.1.112:8089/full/stage-1984/Source-1984.tar.gz).

HTTP `/full/stage-1984/` and AFP `Macintosh Exchange/Clarice/stage-1984/` contain
byte-identical manifests,51 repository entries/36 distinct payloads, source and
offline archives, all fetched back through HTTP. Large AFP files use the already
established bounded verified temporary copy procedure. Details: staging.json,
verification.json, packages.json and build-identities.json. All747 recorded prior
root files retain size/mtime; active index hashes, tags and archived experiment
refs match pre-rollup records. No recovery package was deleted or replaced.

**Active updater remains1983.** No hardware access, GitHub push, public release,
tag, force-push or history rewrite occurred. Existing unrelated dirty log remains.

## Focused physical-SE acceptance plan

Only after separate authorisation: retain known-good1983 and its recovery kit,
pin stock8MHz SE/4MiB/System6.0.8, identical Monaco9 geometry/history and networking
configuration. Download the native kit with wget to Macintosh HD's root per the
established procedure; preserve user Data and independent applications.

Start with three matched short pwd/basename/ls and append runs, then first/warm
full verify if stable. Measure literal and capture sed, pipelines, interruptions
and prompt recovery; record guest ticks, free heap and largest block. Check vi
open/edit/navigation/quit, font persistence and terminal cursor/selection/scroll
pixels. Exercise ordinary semantic source/function limits and recovery; do not
claim the known extreme AND-chain stress is safe. Preserve crash evidence on any
fault. Keep serial investigations and new networking work out of this acceptance.

Accept the staged **local development** rollup on the evidence above. Physical
SE responsiveness, SCSI behavior and stack conditions remain unmeasured here;
perform that focused A/B before hardware deployment/performance claims. Stop now.
