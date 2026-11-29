# Private-LAN Telnet password cost — 29 November 2026

Explicitly authorised security-policy change: new Telnet passwords use **32**
PBKDF2-HMAC-SHA256 rounds instead of 1000. Existing 1000-round configuration files
still authenticate at their original cost. Re-entering a password through the
existing Preferences dialog creates a 32-round verifier. Changing only peer/port
or saving without a password preserves the old cost. Supported values are exactly
32 and 1000; malformed/unsupported values are rejected, not silently downgraded.
Older Telnetd binaries reject 32-round files, so rollback requires the saved old
configuration or password reset using the old build. No automatic password
migration or plaintext/derived-secret cache was introduced.

This deliberately reduces resistance to offline guessing for private-LAN use;
it does not claim equivalent password-storage strength or add wire encryption.
The peer restriction, 300-tick failed-login cooldown, 16-byte salt, 32-byte full
verifier comparison, secret wiping, pre-auth shell exclusion and default-disabled
service are retained. Seriald remains at 1000 rounds and is byte-identical.
No renderer, Core/runtime ABI or client-protocol changes.

## Implementation and costs

Built on the preceding unmerged networking/SHA candidate. Changes are confined
to authentication cost selection/configuration compatibility and Telnet help.
The existing config format already records the round count; no new format or
migration framework is required. One unsigned round-count field (4 bytes on
this target) is retained with the optional service. No new heap allocations,
buffers, caches or application partition increase.

Ordinary Telnetd: file 42688→42968 bytes (+280); loaded image 31028→31200 (+172),
including compatibility logic, state and the help explanation. Compared with the
pre-byte-copy 1000-round image (32032 loaded bytes), this remains 832 bytes smaller.
The diagnostic image is separate and is not the ordinary candidate.

## Host and Snow acceptance

Host sanitizer service/session/serial tests pass. Added independent 32-round
known answer alongside the 1000-round answer, old-cost load/save preservation,
password re-entry and verifier roundtrip, unsupported costs, unchanged cooldown,
peer exclusion, cancellation and cleanup. The configuration test models stopping
an old service separately from the fresh settings invocation's globals.

Actual Snow Plus/68000, 4 MB, System 6.0.8, ordinary Core 2026111981, isolated cloned
disks and loopback NAT. Candidate first successfully logged in using the unchanged
1000-round fixture (12.239 host seconds), then used the 32-round fixture. Three
ordinary complete logins took 0.941/0.973/0.921 seconds; password-to-prompt took
0.699/0.691/0.676. No password echo, status 0, zero retained command allocations
and logout EOF in all three. Wrong/empty/overlong inputs and pipelined pre-auth
commands were rejected; immediate retry was denied, later protected login worked.
Pre-auth Ctrl+C closed without a shell. A mismatched peer was closed before any
password prompt. Restoring the allowed peer restored access.

A separate stage profiler recorded derivation 38/38/40 guest ticks (0.633/0.633/
0.667 nominal seconds), including 0/0/2 ticks in one existing cooperative yield.
Snow ran accelerated around 1.5×, so its host seconds are not physical timings.
Mid-derivation local Command-period remains the previously documented limitation;
this policy change does not alter that Core input path.

## Physical SE acceptance

Stock 8 MHz SE, 4 MB, System 6.0.8, installed Core 2026111980. Temporary aliases
and a disposable 32-round verifier restricted to the laptop; ordinary installed
Core and utilities untouched. SEControl heartbeats suppressed during timing.


| Measurement | Raw samples | Median |
|---|---|---:|
| Full ordinary login, seconds | 1.714, 1.530, 1.612 | 1.612 |
| Password to prompt, seconds | 1.270, 1.185, 1.310 | 1.270 |
| Diagnostic verification, guest ticks | 40, 37, 37 | 37 |

**Verification is under one second:** 37–40 ticks, approximately 0.617–0.667
seconds. This includes the existing yield (0–1 tick in each sample). The
post-derivation prompt/send path adds 30–35 ticks in the diagnostic observations.
Full ordinary login median is 1.612 seconds; it is not under one second. The
preceding 1000-round ordinary candidate measured 20.916 seconds median on this
SE in the same session programme. These are separate sequential groups, not
interleaved pairs; the improvement is large relative to observed variability.

All ordinary and diagnostic logins passed no password echo, command status 0,
remaining=0 and logout EOF. Wrong/empty/overlong inputs and pre-auth pipelining
were rejected; immediate retry received no password prompt, and later login
succeeded. Pre-auth Ctrl+C closed via native TCP reset; the host test now accepts
reset as well as EOF for this cancellation path, then checks protected recovery.
No production change was needed for that transport difference.

Ordinary in-session application free/largest: 314558/307608, 314558/307608, 314558/307608 bytes. Stable across all three; no whole-system peak-memory claim.

## Decision

Integration review passed under the explicitly approved private-LAN policy.
Verification latency meets the target; complete login still includes roughly
half a second of prompt delivery plus connection/negotiation. No main merge,
push, tag or publication performed. Existing installed production modules have
not been replaced. After integration, re-enter the password to replace a legacy
1000-round verifier; changing its numeric field alone cannot convert the hash.

## Final cleanup

Physical candidate checksums matched the host images. Both temporary modules,
setup/cleanup scripts and disposable configuration were moved to the SE Trash
(`lanse`). `/etc/clarice/telnet.conf` and `/tmp/lanse` are absent again; remote
services are disabled. Installed Clarice, System 6 and SEControl Recovery remain
untouched. Final application free memory is 347650 bytes, largest free block
344450 bytes, with zero retained command allocations (see final-memory capture).

Snow and the temporary HTTP server are stopped; ports 23794 and 8105 have no
listeners. Snow disks and host physical-test staging were moved to host Trash.
The latest candidate, test sources, raw measurements and report evidence are
retained. No integration or publication was performed.

## Integration review — 29 November 2026

Reviewed candidate b712244 and its four prerequisite networking commits against
main 4fce0cf. Accepted the existing SHA compression tuning, bounded byte copies,
Telnet final-output flush and interrupted text/binary write propagation together
with the 32-round policy, preserving the tested candidate. No blocking findings.
The only merge conflict was appended CURRENT-STATE documentation; both entries
were retained. Assembly evidence whitespace was normalised without code changes.

On the merged tree, ASan/UBSan SHA/PBKDF2 (34 vectors), session/authentication/
serial ownership, Telnet/VT including 200000 fuzz bytes and all 11 upstream
libtelnet fixtures passed. The normal 68000 service build passed. Telnetd SHA-256
`bbb034f3c4cc7385393ec8f50d4859d8c44a4f627d9a045c14de52492cc55827`
exactly matches the 42968-byte physical/Snow candidate. Seriald also exactly
matches its recorded 31888-byte candidate. Logs and identities are retained in
`evidence/integration-*`. No new guest performance claim: prior physical timings
apply to this identical Telnetd binary; current main Core was not re-deployed.

Merged locally into main following these checks. No push, tag, release, HTTP/AFP
publication, installer refresh or physical deployment. Existing unrelated local
files remain untouched. Next step is a separately authorised coherent build and
deployment; password re-entry is required to adopt 32 rounds on an old config.
Prior hardware teardown/error-classification and mid-derive cancellation limits
remain as recorded; this focused review does not claim a whole-network audit.
