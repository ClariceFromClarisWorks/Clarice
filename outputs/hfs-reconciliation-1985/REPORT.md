# Native File Manager reconciliation — 29 November2026

## Product and disposition

Starting authoritative main704e328e4ba4467d61d34b3d5d35e04694306818,
build2026111984/product110dc2a. Qualified hardware candidate:
**build2026111985, product26602564cf1590bafbbb68b7adbf2755f74b3038**.
Its shipping inputs are identical to build revision3a6b866; the product commit
also includes this campaign's test helpers and a legacy-CLX test correction.
The sealed identity is
3b060962d695598925a023abf796a90a97f97d8ccf564344b17c68bdad64b58f;
Core MacBinary SHA256
b781a238244174456d9f438f6b0f6458fcf9ce4b93fdbc9214abcbae9f1ffbe5.

f03ab87 descends from4fce0cf, an ancestor of starting main;4577a82 follows it.
Selected cleanly as77050ea and146d5c6. Main's newer shell ownership/throughput
changes were preserved by the three-way merge. No duplicate loader, renderer,
sed, sort, Telnetd or font integration. Shipping delta is limited to catalog
prefix/completion, namespace lookup reuse, native globbing, listing, inspect and
the build stamp. No module/runtime/loader ABI, networking, font or renderer source
change. d97b093,173bbe5 and a06aa72 are not ancestors; their refs and older dirty
worktrees remain intact. No prototype source was copied into the product.

Recommend accepting this consolidated development candidate for the focused
physical handoff below. No new optimisation work is authorised by this report.

## Review

All enumeration remains native PBGetCatInfoSync/PBHGetVInfoSync/File Manager;
there is no sector reader, catalog parser, retained directory snapshot or cache.
A proven resolved pathname/metadata result is reused only within one operation.
Explicit volume and parent IDs are restored before each catalog call. Native
System6 HFS is checked before using conservative ASCII ordering; System7 and
foreign/unsupported volumes retain enumeration fallback. Non-ASCII and encoded
name cases do not supply an ASCII ordering proof.

First Tab computes the common prefix; second Tab displays bounded16-entry pages.
Non-display large-directory scans may probe ahead by at most24 entries, polling
between bounded work. Command completion still checks executable headers, links
and PATH shadowing. Catalog indexes, pathname lengths and31-byte native names
are bounded; errors and cancellation recover without modifying partial input.
No completion allocator or idle directory cache was added. Finder-side changes
remain live: the earlier accepted Finder rename proof is retained; this campaign
replayed native rename, listing/glob visibility and explicit mounted-volume
identities without relaunch. A new Finder-UI rename was not claimed here.

Short terminal listings use8-cell column stops and time/count-bounded polling.
Redirected find/du-a use an optional4096-byte invocation buffer, drained on
completion/error/cancellation and freed before retrying a required frame under
allocation pressure. du-s retains direct output. No HFS save/replacement or fork
metadata policy changes; file-operation payloads remain byte-identical.

## Matched normal68000 Snow evidence

System6.0.8,4MiB Macintosh Plus/68000, pinned normal toolchain; no FPU, overclock or
experimental scheduling. Guest ticks below are not host capture/connection time.
Native diagnostic completion uses the same tracked probes on each source revision;
normal utility operations use guest time, with nearest-tick reconstruction from
its hundredths display (at most0.3tick quantisation). Three repetitions unless
noted. Raw values are in completion-comparison.json, normal-comparison.json and
listing-recheck.json.

| Workload | Baseline median ticks | Candidate median ticks |
|---|---:|---:|
| Command Tab gre |56|23|
| Ambiguous command Tab sor |75|39|
|1000-entry broad common-prefix Tab |424|162|
| First file,1000-entry directory |319|18|
| Early absent prefix |315|17|
| Last file |317|145|
| Late absent prefix |346|145|
| Redirected find,1000 entries |715|564|
| Redirected du-a,1000 entries |1080|563|
| Redirected du-s,1000 entries |418|419|
| Plain redirected ls,1000 entries,5-run isolated recheck |374|372|
| Long redirected ls-lah,1000 entries,5-run isolated recheck |604|618|
| Small plain ls,5-run recheck |59|59|
| Small long ls,5-run recheck |70|75|

The initial mixed traversal run showed large ls medians375→438 and613→674.
This triggered the focused listing-only recheck, retaining both data sets.
Its plain ranges were362–392→361–377; long ranges583–675→576–646. First long runs
were583→576; subsequent-run medians637.5→621.5. Thus no reliable material listing
slowdown was isolated; **no long-listing speedup is claimed**. Small long-listing
ranges overlap, and the mixed fixture gave54→54. Physical SCSI/cache behaviour
remains pending. Direct time/glob rows time ls after expansion and are excluded
from any expansion-speed claim; earlier wrapped glob evidence is retained.

The native bitmap scrolling fixture passed21 bursts/20 views and144 scrollbar
staging checks with zero pixel mismatches. Guest ticks2022/2031/1997 at1984 versus
2020/2030/1996 at1985: effectively preserved. The305-check font/terminal diagnostic
suite passed; normal Preferences save/relaunch passed. Selection, cursor, wrapping,
geometry, exposure/Finder restoration, cancellation and heap checks are included
in the existing terminal suites. No compositor change was made.

Injected typing/cancellation/low-memory completion probes all returned correct=1:
3–4ticks to processing and4–10ticks to visible response in those cases. These are
**not worst-case guarantees**. Existing qualified evidence includes a109-tick
File Manager call; current stride probes reached107ticks. A synchronous Toolbox
call cannot be interrupted by Clarice. Bounded polling is not smooth MultiFinder
scheduling, and no173bbe5 scheduling code was imported.

## Correctness, memory and compatibility

Host sanitizer checks passed: completion paging/quotes/case/links/shadowing/
volumes/error recovery;121 native filesystem faults,20 cancellation points,
three allocation failures and zero surviving test resources;576 listing byte/
status/error/fallback cases; wildcard slash/percent/dot and511/512-byte boundaries;
8505 geometry combinations; wrapped/control input; shell ownership, quoting,
late syntax failures, packed literals and low-memory recovery. CLX import tests
cover203 normal/205 diagnostic bindings,92 loader/installer fault scenarios and
39 actual image/import validations. The old pack test incorrectly compared
legacy CLX1 with the current runtime1.10 header; it now validates both layouts.
Sixteen portable-runtime failure/cancellation trials and recovery passed.

Eleven sequential Snow jobs passed, plus matched completion and listing rechecks.
All50 sealed managed utilities passed native image/import checks in the ordinary
Core; representative utilities were executed, not falsely described as50 full
functional campaigns.42 aliases are byte-identical to1984 and reuse their earlier
qualification. Changed aliases are ls/df/cat/benchls/benchscan (one shared image)
and find/du/file (one shared image).64KiB lexical/numeric NetBSD sort output and
checks are exact; no sort temp files remain. Literal/regex sed, pipelines,
redirection, ordinary source/function limits under MultiFinder and single Finder,
Ctrl+C/Command-period status130/prompt recovery and vi navigation/quit passed.

The ordinary Telnetd sidecar is byte-identical to accepted
bbb034f3c4cc7385393ec8f50d4859d8c44a4f627d9a045c14de52492cc55827.
Combined Core/service/client Snow checks passed three protected logins, no password
echo, wrong/empty/overlong rejection, cooldown, pre-auth cancellation, shell/HFS/
pipeline operations, ETX130 recovery, reconnect, outbound independent Telnet NVT,
normal close0, refused connection1 and remote off0. Network endpoint seconds are
recorded only as host observations, never physical-SE or rendering timings.
First three login free/largest samples were313158/311952,313198/311952 and
313198/311952. No new Telnet product source or authentication policy was changed.

Core CODE1 grows292407→293493bytes (+1086); MacBinary448512→449536 (+1024).
BSS remains41464bytes; SIZE remains exactly768KiB. Shared listing image grows
10056→10108 loaded bytes (+52); inspect10320→10776 (+456), with optional4KiB
working memory only for the described redirected traversals. No persistent
catalog buffer or typing/scrolling discovery was added.

Normal post-scroll free/largest325748/324578→324670/323500 reflects1078bytes more
resident code. Completion's first pass shows the same one-time24328-byte heap
change on both revisions; subsequent scans retain zero and all three injected
input probes recover exact free heap. It is not hidden or called HFS-owned memory.
Thirty-one traversal/listing runtime samples and six combined utility samples
report remaining=0. Combined cold-suite app heap351310→351190 (-120), largest
351066 unchanged, system80760/80532 unchanged; the previous1984 cold suite also
had a small app-heap delta (-136). No progressive command-allocation retention was
observed; this is not a claim that every cold application allocation disappears.

## Packages, preservation and handoff

Package/source checksums and exact HTTP/AFP paths are generated in verification.json
and staging.json. The internal complete kit contains three fork-preserving
applications (Clarice, installer, recovery),50 tools and28 notice files; source
includes the pinned runtime/upstream source and build seal. The managed repository
has51 entries (Core+50),36 distinct payloads. The optional normal Telnetd sidecar
is separate; no password, serial service or experimental binary is staged with it.

ZIP, USTAR, source manifest and independently extracted StuffIt/MacBinary forks,
Finder type/creator and every utility are checked. HTTP and AFP are staged under
stage-1985, with byte-for-byte readback, not activated over the canonical updater.
Previous recovery files and active1983 indexes are preserved, including staged1984.
v0.5.0/v0.5.1 tags/assets are untouched. No public release or tag is created.

See PHYSICAL-HANDOFF.md for the exact versioned updater, visible boot-root wget
kit, recovery gate and focused SE run. The actual installed SE build is **unknown**:
SEControl has not connected to the established listener and a read-only Telnet
probe timed out. No physical installation or physical acceptance was performed.
The missing step is a live SEControl/Telnet connection followed by installed-build
identity capture. Do not substitute old physical evidence or emulator timings.
Stop after verified integration, normal GitHub main push and this handoff.

## Verified package identities

HTTP: http://192.168.1.112:8089/full/stage-1985/
AFP: /Volumes/Private/Macintosh Exchange/Clarice/stage-1985

Manifest SHA256: 64ec91bc6acee339376e2ccf3c3a4e28d5ec0fffac64bbad78bf5112c4596236

- Clarice-0.5.1-2026111985-Installer.zip: 1133954bytes; SHA256 7a0469e563a2a69f9d4fa3905e97e904b17baa98ba90cf2b176effd8a1db19b2
- Clarice-0.5.1-2026111985-Source.tar.gz: 240321662bytes; SHA256 cd6a1ea3ab1eb0903f0dae8f75a48355ea43143ea079bca09c543749e9a6be32
- Clarice-1985-Installer.sit.bin: 1539200bytes; SHA256 3b627a74ee5c168347e62c17a9aceb2c188c4a3976d0df49b71d7da511385bf1
- Clarice-release.tar: 1679360bytes; SHA256 7f1418dea002ebf43459bbb45ce5818a84d0941862d773fc7ebf3874991f023f

All1366 corresponding-source entries are verified.1016 prior files retain size/mtime,
active indexes retain their initial hashes, and both release tags/excluded refs
retain their commits. Every staged file, including source and optional Telnetd,
was fetched through HTTP and compared with AFP/local bytes. The active updater
remains1983; use the explicit stage-1985 source for the focused hardware run.
