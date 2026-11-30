# v0.6.0 native stability — initial physical gate

30 November 2026, Australia/Adelaide. **Network/large-stress investigation paused at the native-memory
safety gate; bounded unattended application checks continued. Long-session acceptance
is not established.** No product fix or
performance change was made. Serial configuration was not modified.

## Identities and environment

Host local main c0a1459, release/remote main 034c113, accepted product 137a1ff,
release build 2026111986. Remote main and tag target were re-read with ls-remote.
The SE's launch banner directly confirms build 2026111986, Macintosh SE, 68000,
no FPU, 4 MB, reported System 6.0.8. This session did not independently rehash
installed Core or confirm the current TCP driver revision; earlier release
acceptance remains the binary/partition reference, not a fresh checksum result.

SEControl's former Unix socket refused connections: its host process was absent.
Started the existing paired listener on unchanged port5972 using a new host socket
`work/native-stability-060/control.sock`; SE connected from192.168.1.252. No pairing
or Macintosh network configuration changed. Its own free_heap is the SEControl
application's heap, **not** Clarice or the system heap.

## Physical matrix completed

| Check | Observation |
| --- | --- |
| SEControl connection and capture | Connected, acknowledged input, intact captures after waking screensaver |
| Finder launch of installed Clarice | Normal prompt and build1986 banner |
| `remote status` | Telnet disabled, serial disabled |
| Existing `/tmp/accept1986/heap` fixture | Two native heap observations below |
| `status runtime` after first probe | remaining=0, owned-peak=0; not a whole-system leak proof |
| Command-Q / Finder / relaunch | One completed quit/relaunch cycle, no observed alert or trap |
| Second probe command | Successful after waking After Dark and resubmitting Return |
| Extended sessions, utility mix, large sort, vi | Not run; stopped at memory gate |
| Telnetd/outbound/cancellation/coexistence | Not run; both services remain disabled |
| Sustained-command MultiFinder latency | Not measured |

## Native memory observations

| Existing probe / phase | App free | App largest | System free | System largest |
| --- | ---: | ---: | ---: | ---: |
| First launch |347914|346832|8454|6138|
| After one quit/relaunch |372978|371160|8452|2772|

These are direct FreeMem/MaxBlock fixture results, not purged system-heap capacity,
reserved space or stack measurements. Samples are differently warmed: the first
line included remote/status commands; the second only the heap probe. No sustained
allocation cycle or cumulative leak is established. Earlier1986 service-off
acceptance reported system51156/largest23932: that is a different session, not a
matched regression. Present system free is about8.3KiB and the second largest block
about2.7KiB. Native networking previously required about20.7KiB extra connected
storage. Purging/growing may alter availability, but was not measured or forced.
It is not safe to infer adequate networking headroom from application free memory.

## Screensaver and input readiness — environmental, not a Clarice fault

The post-Quit white/blank capture was followed by a patterned capture initially
mistaken for corruption. The user identified After Dark. A mouse movement restored
normal Finder. Later the first Return while the saver was active did not submit
the already verified heap command; waking the desktop then submitting it worked.
**Neither image is evidence of memory corruption or a crash.** For future steps,
wake with mouse movement before inspecting the desktop and before typing/submitting;
verify the actual prompt/result. Do not disable/reconfigure the saver silently.
Capture delays are not guest rendering timings. No host-duration performance claim
is made in this session.

Historical coprocessor alerts, unexplained exits and networking disconnections
were not reproduced. PSU/OS/MoofTCP/After Dark causes for those historical faults
remain unproven. After Dark explains these images and consumed input; it does not
establish the cause of the low system heap or any historical trap.

## Preservation and next gate

Known-good Core/recoveries, System/network configuration and serial settings were
not changed. No Telnet enable, package deployment, updater activation, source
change, Snow build, push, tag or release. Images and observations.json retain the
actual bounded evidence. No runtime fix is justified yet.

Next: establish a comparable native environment with sufficient system-heap
headroom, recording active apps/extensions/screensaver and native driver identity.
A user-coordinated clean start may be useful; no restart or extension removal was
performed. Repeat three small launch/probe/quit cycles first, then short shell/CLX
batches; only then progress to vi/sorts/Telnet and long sessions. Preserve settings
and stop on reproducible degradation. This gate remains ahead of scheduling work.

## Clean-start follow-up

The user restarted the SE. SEControl reconnected; after waking the desktop and
launching the actual Clarice row in Finder, build1986 and both disabled services
were rechecked. The heap probe reported app372608/largest371160 and system8450/
largest6904. Low system headroom therefore recurs after a restart; this is not
proof of accumulated Clarice command leakage. Current helper source allocates a
16KiB system-heap TCP receive buffer (`tools/se-control/vendor/nettcp.c`), but the
installed helper's exact build and its contribution have not been verified.
A user-run heap probe with SEControl fully closed is pending to isolate observer
cost. No further workloads or native networking allocations were attempted.

## Additional unattended checks and final observer-isolation step

The user requested all safe unattended work before manual intervention. No further
manual typing or restart was requested. Small application-heap workloads continued;
network allocations and large/long stress remained behind the system-memory gate.

- Initial five `pwd` and five external `basename` calls produced expected output.
- Three more batches, each five `pwd` and five `basename` calls with redirected
  output, completed. App free343676/343684/343674, largest343540/343518/343540;
  system8450/largest6904 in all three. No progressive loss demonstrated.
- Disposable pipeline produced A/b/c. Numeric8KiB sort completed in4.70 guest
  seconds, status0; cmp against the retained previously verified output returned0.
- vi image passed appinstall check. The first attempted command was actually `i`
  after loss of the leading v in SEControl typing; the operator initially missed
  this in the screenshot. This is not a missing vi installation. Verified absolute
  `/bin/vi` launched, edited a new disposable file, saved exact text “native stability”,
  returned0, and recovered prompt. No source fix is justified by that input incident.
- Post-vi probe: app346048/largest344726, system8452/largest6904. Runtime remaining0
  refers to the last probe command; it is not per-command instrumentation of vi/sort.
- Existing host remote-sessions, telnet and network-4b suites were run with logs
  retained here. They report10/15/30 PASS lines respectively, with overlapping
  coverage: allocation faults, delayed detach/ownership, auth, reconnect/cancel and
  upstream protocol cases. These are host mocks/protocol tests, not native MacTCP
  or physical serial acceptance. Serial settings were never changed on the SE.
- No alert, trap or unexpected exit observed in these bounded workloads. SEControl
  coexisted and responded between batches. Worst native scheduling stalls and
  busy-cursor latency were not instrumented; idle elapsed session time is not
  sustained-workload acceptance. No new Snow build was warranted without a fix.

Finally queued `echo ISOLATION-ARMED; sleep 30; /tmp/accept1986/heap
>/tmp/stability060-1708/no-control-heap; echo ISOLATION-DONE` (one actual shell line).
Capture confirms ISOLATION-ARMED. The established helper then acknowledged normal
QUIT with BYE within the delayed interval. The saved result has **not** been read;
no helper-closed heap value or teardown success beyond acknowledgement is claimed.
Host listener remains ready. Reopening SEControl is the only pending manual step
for collecting this probe; do that when the user is available, then compare native
headroom before deciding whether Telnet/long-session tests are safe.

## Collected observer-isolation result

After the user reopened SEControl, Clarice was still running and showed
ISOLATION-DONE; Finder activation of its existing application returned to that
session. The saved probe was read without enabling either service:

| Probe | App free / largest | System free / largest |
| --- | ---: | ---: |
| Saved, helper closed |347220 /344740|27378 /18918|
| Live, helper reopened |347768 /345040|8416 /6904|

System free differs by18962bytes (about18.5KiB). This supports an observer-related
system-memory cost, consistent with the helper source's16KiB receive allocation
plus other native overhead; it is not a precise attribution of every byte or proof
of the installed helper's source identity. Largest block also recovered while the
helper was closed. App free stayed comparable; no progressive Clarice leak is
shown. Both Telnet and serial still report disabled.

The observer-closed27.4KB baseline is still below the earlier51KB service-off
session. Environment/layout/other system allocations have not been isolated.
Neither a hardware fault nor a Clarice regression is established. Do not repair
this by shrinking buffers, removing safeguards, changing extensions or rebuilding
the released application without a separately justified change. Existing native
network buffers need substantial system storage; simultaneous networking/control
stress remains behind the current memory-safety gate. No new native-network
acceptance, trap diagnosis, worst-stall bound or long-session qualification is
claimed. Physical services/settings/recovery material remain unchanged.

Next: establish a comparable native environment and adequate system-heap headroom
for the observer plus networking, or agree an independently observable network
fixture with the helper closed. The remaining adverse-connect/reconnect/cancel,
large-sort and long-session matrix follows that gate. No further user action was
requested during the unattended batch. Host listener remains ready, Clarice is at
its normal prompt, and After Dark remains enabled.
