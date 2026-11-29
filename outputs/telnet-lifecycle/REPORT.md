# Telnet reconnect and cancellation qualification

29 November 2026. Product commit **c1da829b0c02cfb92be7cf152c93c61283d41dc8**,
branch `codex/telnet-lifecycle-1985`, based on main **3ec781d**. Focused fixes and
acceptance only; no renderer development, main merge, push, tag or publication.

## Exact builds and deployment

Physical target: stock 8 MHz 68000 Macintosh SE, 4 MiB, System 6.0.8. Core remains
**2026111985**, product2660256. Its resource fork remains449388bytes; the preserved
`Macintosh SE:Clarice pre-1985` remains447703bytes, both APPL/CLRC. The updater's
recovery generation and root `SE-1985.sit.bin` are untouched. Installed managed
commands and receipts were not replaced. The two fixes ran through separately
named temporary CLX files using existing wget/checksum/appinstall-check deployment.

| Image | Before | Candidate | Candidate SHA256 |
|---|---:|---:|---|
| Telnetd package |42968 B|44284 B|49eee5469b5581524ad446dc84aecbeabf1c2b7cea09de3078aea775fff7b288|
| Telnet client package |26700 B|26700 B|ab3866ae7bd9bc4e9157f69efe99a257b90f17481556650661de079c4d57afca|

Native final aliases: `/tmp/telnet-life/telnetd-reconnect` and
`/tmp/telnet-life/telnet-fixed`. Earlier graceful-only `telnetd-fixed` is superseded.
They are test candidates, not an activated coherent updater generation. Exact
baseline identities, POSIX checksums and image sizes are in identities.json.

Serial stayed disabled throughout; no serial device was opened. The existing
TCP stack, SEControl, System files, application partition and networking settings
were preserved. No System error, physical freeze or reboot occurred.

## Causes and correction

The old optional server used one native stream for listening, the connection and
its final close. There was no listening stream while that connection was active
or closing. An immediate new SYN could therefore be refused before cooperative
cleanup rearmed the passive open. Eight original physical cycles reproduced
11 refused attempts across all seven post-logout reconnects.

A first private variant prepared the replacement before graceful close. All12
physical logout cycles passed, but four post-disconnect reconnects still needed
retry. The final implementation keeps one native passive-open stream while an
approved peer is connected, then promotes it after old-session cleanup. It returns
to one buffer while idle. The existing single authenticated shell is preserved:
a genuinely simultaneous extra connection is closed before negotiation/login.
An approved incoming handshake gets a two-guest-tick allowance for an earlier FIN
to reach TCPStatus; this is not a promised maximum network response time.
Unapproved peers remain rejected before greeting, authentication or session work.

A spare allocation failure retains the original single-stream path and retries
at most once per second. Pending native operations retain their storage until
Abort/Release complete. Stop releases the spare first so a failed release cannot
strand the main logical session without its native stream. No OS patches,
interrupt callbacks, worker model or new Core ABI were introduced.

The client's warning was a separate classification error. A user cancellation
remains latched when NetClose calls the cooperative wait; it returns
userCanceledErr even though release completes. The client now classifies that as
cancellation rather than printing a second generic cleanup failure. Native
ownership/release handling is unchanged. Genuine close errors still print the
warning and preserve failure/cancellation statuses, verified by fault injection.

The native-stream ownership model is documented in Apple's
[MacTCP Programmer's Guide](https://bitsavers.org/pdf/apple/mac/developer/Networking/MacTCP_Programmers_Guide_1989.pdf).
No implementation code was copied. Existing Bart Decrem/Macinclaude adapter and
upstream libtelnet attribution/licences remain intact; see the focused test README.

## Physical SE results

| Check | Result |
|---|---|
| Original logout cycles |8 connections;7/7 subsequent reconnects needed retry;11 refused attempts|
| Final logout cycles |12 connections;0 refused attempts or retries;final output before EOF correct|
| Final abrupt-disconnect cycles |12 connections;0 refused attempts or retries|
| Local outbound cancellation |3/3 status130;no false cleanup warning;prompt/display restored|
| Outbound peer close / Ctrl+]q / refused port |0 / 0 / 1;refusal Mac error-23016|
| Remote ETX and IAC-IP cancellation |130;prompt recovery and remaining=0|
| Complete remote output |512 expected lines, none lost|
| Password rejection |wrong/empty/overlong rejected;cooldown/pre-auth cancellation/recovery passed|
| Simultaneous client |no second shell or password prompt|
| Nested outbound HTTP |8192 exact bytes;cksum4259086513;status0;memory returned|
| Local stop with authenticated client |client reset as expected for operator abort;both transports off|
| Enable/disable |3 cycles;identical system free/largest after every stop;remaining=0|

Each12-connection series contains11 immediate transitions within its loop. These
are sampled lifecycle results, not a guarantee against every network fault or
resource shortage. The original and intermediate variant results are kept separate.

Host-observed login endpoints (including TCP, negotiation, authentication and
scheduling): original median2.029s, range1.762–2.318; final logout series median
2.353s, range2.248–3.741; final disconnect series median2.453s, range2.135–3.021.
First logins were1.762/2.248/2.311s respectively. These runs were not isolated from
all background Mac activity, so the increased endpoint latency is disclosed but
not assigned entirely to a particular stage. This is a reliability improvement,
not a claimed startup speedup. No SEControl capture/input latency is presented as
Macintosh rendering time, and no native-only login tick profile is claimed.

## Memory and compatibility costs

Telnetd loaded image31200→31880bytes (**+680**), including **+20 B BSS**. Its package
grows1316bytes including relocation metadata. Client loaded image stays19628bytes
and package size is unchanged. Seriald's compiled image is byte-identical to the
baseline (SHA256a2f174a55831203050bc0124e5ab0beeb36116558c8a621f8a122862e1c321fc).
Core and the **768 KiB** application partition are unchanged.

The additional DriverStorage is **20692bytes** in the system heap while an approved
connection is active, plus native allocator overhead. There is no extra idle
receive buffer. Host tests cap the server at two streams and verify every delayed
PB remains owned. Physical idle enable/disable measurements were:

| Cycle | System free off |System free idle|System free after stop|Largest after stop|
|---|---:|---:|---:|---:|
|1|61674|40974|61674|37844|
|2|61674|40974|61674|37844|
|3|61674|40974|61674|37844|

Repeated identical connected queries gave app292560/largest282866 and system22534/
largest18326bytes three times. The nested HTTP test began with system19944/largest
15686 and ended at19944/largest17144: the native allocator made room for its extra
16 KiB foreground ring and returned it. This is tight system-heap headroom and a
real integration cost; application free heap alone does not capture it. System
snapshots include other OS allocations and should not be treated as exact buffer
attribution across unrelated phases. The matched toggle cycles show no cumulative
loss. Final bare app free/largest328410/328220;system61674/37844bytes.

## Host and ordinary Snow acceptance

`tests/network-4b/run-host.sh` passed the actual asynchronous transport's20cycles,
failed-submit/timeout/cancel/abort/release cases, FTP/HTTP consumers, client protocol
and VT100 checks, upstream libtelnet cases, session ownership, optional server and
serial mocks. Expanded server tests hold two separately addressed streams, queue
a reconnect before close completion, reject extra/unapproved clients before any
login work, throttle low-memory retries, retain buffers on delayed abort and failed
release, and recover with zero retained allocations. Client tests preserve genuine
cleanup diagnostics while omitting the cancellation-only warning. ASan/UBSan pass.
Import checks pass203normal/205profiling bindings. Normal m68000 builds pass.

The exact final service/client pair also passed a private ordinary68000/System6
Snow fixture:12logout and12abrupt-disconnect cycles with `--require-no-retry`,
authentication negatives/recovery, both CLX checks, cancellation130/no false
warning, normal close0, refusal1, remote-off0 and ownership0. See snow-qualified.
Snow supplements, rather than replaces, the physical results above.

## Final state and limitations

Original Preferences are byte-identical (Monaco9,69×26,128-line history,
width439,height296,x3,y41). The managed catalog is unchanged. The temporary
password configuration was removed after comparison with the owned fixture,
restoring its originally absent state. Final capture shows Telnet disabled,
serial disabled, configuration-restored:0 and the normal prompt. Task HTTP8116
and Telnet8128 peers are stopped; original SEControl and development HTTP8089 remain.

Test-harness corrections are documented separately: an initially lost first input
character, a signed-integer checksum comparison, an output-directory extraction
path, and expected operator-stop reset versus EOF. Partial old-service trials
were excluded from candidate acceptance. No physical candidate crash is inferred.

Recommendation: **ready for integration review**, with the approximately20.2 KiB
connected system-heap cost and observed login latency explicitly considered.
Low memory/native driver failures may still require retry; the fallback remains
safe and truthful. No long-duration soak or physical forced-allocation-failure
campaign is claimed. Existing hardware/PSU concerns are not diagnosed by this run.

The installed known-good commands and Core remain in place; the fixed aliases
were tested separately. No main merge, push, published package, updater activation
or release was performed. Stop after this focused qualification.
