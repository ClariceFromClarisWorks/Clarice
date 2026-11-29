# Physical SE acceptance — development build 2026111986

29–30 November 2026. Stock Macintosh SE, 8 MHz 68000, 4 MiB, System 6.0.8,
MultiFinder, 512×342 monochrome. Focused utility, protocol and pixel checks passed.
Full input/performance acceptance remains conditional on the caveats below; a new
controlled performance-equivalence claim is **not** established.

## Identities and deployment

Started from local main **47d6a4a** and the verified staged product
**137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832**. Activated HTTP and AFP build
**2026111986**, preserving the archived1983index and every previous recovery file.
Both canonical indexes and all51entries/36distinctpayloads read back identically.
See [activation evidence](../activation-1986/verification.json).

The actual SE was initially build1985. Preserved its native application as
`Macintosh SE:Clarice pre-1986`; retained `Clarice pre-1985` and the previous kits.
Downloaded the complete native installer with wget to the boot-volume root:
`Macintosh SE:SE-1986.sit.bin`,1539072bytes, POSIXcksum2138193815; matching SHA256
2f540c923ce2efdc2b47ec1d1ddfbcbb5c0eb32043184332395d64c2e61db3e8.
Used the existing standard updater with services off and the explicit canonical
HTTP index. Automatic replacement/relaunch and startup `update --finish` completed;
the physical welcome and installed catalogue report1986. Core MacBinary449536bytes,
SHA25611f95256fee8421246181d74c0d301241fb69170bac47b368da060f12f7414a7,
CRC325695dc79; native resource fork449388bytes, APPL/CLRC. The768KiB partition is
unchanged. All50 installed utility checksums match the sealed payloads.

The optional server was absent from `/bin`; the50-utility updater deliberately
excludes it. After qualification through the temporary alias, installed the exact
accepted sidecar with the existing `appinstall install` command, then verified
its checksum and loader and ran3more authenticated reconnects from that path.
Installed `/bin/telnetd`:44284bytes, POSIXcksum856735251, SHA256
49eee5469b5581524ad446dc84aecbeabf1c2b7cea09de3078aea775fff7b288.
Managed `/bin/telnet`:26700bytes, POSIXcksum3412817398, SHA256
ab3866ae7bd9bc4e9157f69efe99a257b90f17481556650661de079c4d57afca.
The earlier temporary server/client aliases remain available. No old independent
server was overwritten; none was installed at the standard path beforehand.

## Correctness and reliability

- 50actual image/import validations and50installed payload checksums match the seal.
- Literal/regex sed, NetBSD sort, shell quoting/functions/pipelines, word/line counting,
 append output and current wc/tr help layout passed independent output checks.
- Live HFS create/rename/glob/delete, names containing spaces, encoded slash/percent,
1000exact plain filenames and1002long rows including dot entries passed.
- Local Tab: last entry in1000-entry fixture, escaped completion of a spaced name,
 and an absent prefix behaved correctly; executing the spaced completion read the
 expected bytes. These were local completion checks, not remote Telnet completion.
- 12logout and12abrupt disconnect cycles with0retries;3further installed-server
 logout cycles with0retries. Logout's final output arrived before EOF.
- Wrong/empty/overlong password rejection, cooldown, pre-auth cancellation and recovery
 passed. Simultaneous extra client received no second shell/password prompt.
- 512expected output lines arrived. Remote ETX and IAC-IP both returned130 with
 prompt recovery and remaining allocations0.
- Managed outbound client reached an independent peer; echo text and Telnet IP were
 observed by that peer.3local cancellations returned130 without the false cleanup
 warning; peer close0, deliberately refused port1(Mac error-23016).
- Native pixel reference:23scroll bursts+20views,0pixel mismatches;150scrollbar
 staging checks,0mismatches. Full fixture time46.58guest seconds is not per-frame
 rendering latency. Used temporary80columns, then restored the exact original
 Preferences bytes and geometry:Monaco9,69×26,128history,width439,height296,x3,y41.
- Finder activation and return to Clarice repainted cleanly after closing an
 overlapping Finder window. Native grow tracking restored the original geometry.
 No new system-error dialog, physical freeze or reboot was observed.

Recorded results are in managed-verification.json, output-verification.json,
final-data-verification.json, cancellation-output.json, outbound-verification.json,
reconnect-*.json, installed-reconnect.json, auth-negative.json and pixel.json.

## Timings and remaining performance questions

Full-operation `time` uses guest TickCount. First/repeat observations are retained;
ticks are reconstructed from displayed hundredths with sub-tick display quantisation.
Host input, capture and authentication durations are not Macintosh rendering time.
Serial and Telnet were off in local timings. The initial matrix had occasional
background SEControl captures; a separate listing recheck had no capture/input in
its timed runs and repeated the historical plain-then-long ordering.

|Workload|Guest ticks(samples)|Median|Range/worst|
|---|---|---:|---|
|10-entry redirected `ls -lah`|107,56,65|65|56–107;worst107|
|1000-entry plain listing, quiet recheck|726,554,563|563|554–726;worst726|
|1000-entry long listing, quiet recheck|1188,1263,1240|1240|1188–1263;worst1263|
|8KiB numeric sort|518,381,287|381|287–518;worst518|
|20appends|796,703,733|733|703–796;worst796|
|100function/printf shell loop|3299|single sample|3299|
|64KiB numeric sort|3988|single sample|3988|

All14initial operations returned0 and remaining allocations0; final8/64KiB sorted
outputs,100shell rows,21append lines and1000filenames were independently checked.
The later6quiet listing operations also returned0 with allocation recovery.

Historical1985long-listing samples were1085/1231/1055ticks, median1085(18.08s).
The new quiet median1240(20.66s displayed) is about14.3%higher; ranges overlap.
This remains an unresolved timing difference, not an accepted speedup or a proven
code-caused regression. No fresh same-session1985/1986A/B was run. The Core CODE1
is byte-identical after substituting the build-number constant, and the listing
utility bytes are identical to the sealed1985image. OS/filesystem/cache/background
conditions were not held constant across the historical runs; no specific cause
is claimed. The single64KiB sort3988ticks is close to historical1985median3985;
the shell sample is lower, but no new shell speedup is attributed to this build.

The updater exposed a separate large fixed cost. An initial standard update was
cancelled during recovery preparation after33942guest ticks(565.7s total external
invocation); it returned130, prompt and allocations0. The retained partial snapshot
was inspected and the standard update resumed successfully without bypassing any
fork/integrity checks. That retry also spent several minutes in recovery preparation.
Native Core staging reported2949ticks(49.15s), staged verification1519ticks(25.32s).
Post-relaunch completion also took minutes before the prompt. These are updater/
reconciliation costs, not normal typing or renderer timings. Profiling their native
File Manager, hashing/copying and cooperative waits is a recommended separate task.

## Memory, costs and final state

All measured command owners returned to0. In the local timing matrix, system free
was61344bytes at every off-service sample. The later installed-server toggle series
had baseline51156bytes/largest23932; all3stops returned exactly51156/largest23932,
idle30456/largest23592. No cumulative native system loss was observed. Different
phases' snapshots are not directly attributable to a leak because OS caches and
other native allocations were not fixed. App free during the3stops varied by10bytes
while the parent shell loop was live; no progressive loss. See memory-cycles.json.

The accepted server still costs+680loaded bytes/+20BSS versus its old version and
an additional20692-byte native storage object plus allocator overhead while a peer
is connected. Idle retains one listener; stopped retains none. This is tight system
heap headroom on4MiB, not process isolation or a guarantee against all driver faults.
Core size/BSS/768KiB partition are unchanged; this task added no production code.

Final capture confirms PREFS-RESTORED:0,CONFIG-RESTORED:0,Telnet disabled,serial
disabled,remaining=0 and ACCEPTANCE-FINISHED. The original absent password-config
state was restored after comparing the owned fixture; its temporary guest copy was
removed. `/bin/telnetd` remains installed but disabled for later Preferences setup.
Last command reported free316212/largest316204bytes. Private test HTTP8116 and
Telnet8128 peers stopped; canonical development HTTP8089 and SEControl remain.
SEControl uses `work/activation-1986/control.sock`, port5972 and the original saved
pairing token. System/network configuration, serial hardware and unrelated software
were not changed. No GitHub push, public release or tag. Prior HTTP/AFP recovery
files, tags, origin/main and the pre-existing dirty build log remain unchanged.

## Harness limits and recommendation

A prematurely overlapping client probe was reset while the reconnect series owned
the single shell; it ran no commands and was excluded from acceptance. The intended
single-client series and separate simultaneous-client test passed. One fast
SEControl-injected local line lost its first character during remote/local handoff;
the measure script's own remote-off guard still ran. Focus/leading-space and screenshot
checks were used afterwards. The cause of that injection/readiness issue was not
established; manual physical-keyboard fidelity is not claimed. Wrong-foreground
queued text was never submitted. The initial pixel attempt correctly refused the
69-column precondition; the80-column run passed. Grid resizing snaps pixel padding,
so native grow tracking was used and raw Preferences comparison confirmed exact
restoration. These corrections are not hidden as product passes.

Accept the demonstrated functional/reliability results for this development build.
Keep the listing timing difference and slow update workflow open before claiming
performance equivalence or general endurance. Do not infer PSU health from this run.
No further source optimisation, release or push is authorised by completion.

## Telnet compared with Linux

Clarice is not feature-equivalent to GNU Inetutils. Its server is a single shared
supplementary shell with limited history, no remote Tab completion, no Unix PTY/
independent login process, and GUI-only editors/settings remain local. Its outbound
client is a fixed-size monochrome VT100 subset: no colour/UTF-8/full rendition set,
no full telnet command console/.telnetrc/LINEMODE/urgent SYNCH or TLS. Ordinary Telnet
is plaintext; Linux feature availability also depends on the chosen client/build.
The new results prove sampled reliability, not missing features or Unix job control.

GNU documents the richer client command/configuration interface and server PTY/login
integration in its [client manual](https://manpages.debian.org/unstable/inetutils-telnet/inetutils-telnet.1.en.html)
and [server manual](https://www.gnu.org/s/inetutils/manual/inetutils.pdf).
Practical future candidates include remote completion/history and live size handling;
PTY/session isolation would require broader runtime work, not just Telnet options.
