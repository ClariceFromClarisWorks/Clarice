# Bounded SHA-256 byte-copy optimisation — 29 November 2026

Isolated networking branch based on 2c3673c; no main merge or publication. Change
is limited to GCC 68000 Telnetd's SHA input unpacking and PBKDF2 digest extraction.
On this big-endian target, existing alignment-safe runtime memcpy replaces
byte-by-byte assembly/disassembly. It copies into the same 64-word W scratch
array and existing output buffers. Portable upstream code, attribution and the
public byte-oriented SHA API remain. Serial and updater do not opt in.

The algorithm, 1000 PBKDF2-HMAC-SHA256 rounds, 16-byte salt, 32-byte verifier,
full verifier comparison, secret wiping, retry policy and 16-round yield cadence
are unchanged. No authentication protection was removed. The change follows the
[data conversion opportunity identified by fast-pbkdf2's author](https://jbp.io/2015/08/11/pbkdf2-performance-matters/),
using the existing native copy implementation instead of introducing assembly,
new buffers or a private copy routine.

## Costs

| | Before | Candidate | Difference |
|---|---:|---:|---:|
| Telnetd file bytes | 43824 | 42688 | −1136 |
| Loaded code/data/BSS bytes | 32032 | 31028 | −1004 |
| Derive stack bound, compiler | 748 | 700 | −48 |
| Compression stack bound, compiler | 336 | 348 | +12 |

The compression local frame remains 300 bytes plus 36 saved-register bytes;
12 outgoing argument bytes account for the new compiler bound. The pinned
runtime memcpy has no local frame or saved-register allocation, only its return
address. The dominant derive/compression call-chain bound therefore falls by
approximately 32 bytes including that return address. These are compiler and
assembly bounds, not a sampled whole-application high-water mark. There is no
new heap allocation, scratch array, resident cache or partition increase.
Existing constant SHA tables are unchanged. Seriald is byte-identical, 31888 B.

## Validation

- Host ASan/UBSan: 34 independent hashlib-answer cases pass. SHA block/padding
  boundaries, PBKDF2 password and salt boundaries, long passwords, odd input and
  output addresses, output guards and existing cancellation polling are covered.
  Portable host execution does not substitute for big-endian testing.
- Actual 68000 Snow Plus, 4 MB, System 6.0.8: the same 34 cases pass using the
  target copy path; zero command allocations retained. Normal Core 2026111981.
- Snow protected service: wrong, empty and overlong passwords rejected; no
  password echo or pipelined pre-auth shell; pre-auth Ctrl+C closes the session
  and a subsequent protected login succeeds. Three ordinary candidate logins
  have status 0, remaining=0 and logout EOF. Host service/session/serial regression
  tests also pass, including injected verifier cancellation.
- Snow candidate in-session free/largest is 314412/313034 bytes in all three
  samples. A matching netheap2 sample after recovery has app free 316686 versus
  settled baseline 315682 (+1004); system free/largest remains 43142/43070.
- Local Command-period during ongoing password derivation was **not** established
  as cancellation: it cleared local input, but the expected authentication-failure
  response was absent. Existing Core cancellation is conditional on busy/editor
  contexts; this patch does not change that path. This remains a separate
  responsiveness limitation. Do not conflate it with the passing pre-auth
  cancellation or injected derivation-cancellation checks.

Snow ran sequentially from cloned disks with the existing NAT loopback forward,
about 1.4–1.5× reported acceleration. Before password-to-prompt seconds:
12.155/12.488/12.081, median 12.155; after 11.254/11.255/11.325, median 11.255
(7.4% reduction). Full connect-to-prompt medians 12.421→11.527 (7.2%). Both
services were already enabled before timing. First and subsequent samples are
retained separately; these are not cold Core-startup or CPU-only measurements.
Baseline Snow wrote password and terminator separately, candidate together;
physical matched measurements use the same host script for both builds.

## Physical SE comparison

Stock 8 MHz SE, 4 MB, System 6.0.8, ordinary installed Core 2026111980.
Both modules ran only from /tmp/shase, same private configuration and host
script. Three logins per enabled service; before then after. SEControl automatic
heartbeats paused during each group. Snow stopped before hardware timing.


| Host seconds | Before raw | Before median | Candidate raw | Candidate median |
|---|---|---:|---|---:|
| Complete TCP connect to shell prompt | 20.425, 21.268, 21.267 | 21.267 | 20.916, 20.592, 21.038 | 20.916 |
| Password submission to shell prompt | 20.126, 20.759, 20.864 | 20.759 | 20.545, 20.132, 20.524 | 20.524 |

Full-login median improves 1.65%; password interval 1.13%. Ranges overlap
substantially. **No convincing physical login-speed benefit is established by
this bounded sample.** The 7% Snow result does not transfer as a robust hardware
speedup. The first sample in each group is the first login after service enable;
subsequent samples are repeats. These are elapsed endpoint timings, not CPU ticks.

All six physical logins passed password non-echo, successful command status,
remaining=0 and logout EOF. No installed Core or utility was replaced.

Before application free/largest samples (bytes): 313748/311640, 313748/311640, 313748/311640.

After application free/largest samples (bytes): 314752/313402, 314752/313402, 314752/313402.

## Decision

Preserve this small, functionally validated candidate for review; do not present
it as a solution to slow login or automatically integrate it. Loaded memory
and stack bounds improve, but physical latency remains approximately 21 seconds.
A next performance investigation should target the SHA compression round loop
and register/schedule costs, with a bounded 68000 implementation comparison and
unchanged cryptographic work. No iteration-count reduction or authentication
policy change is justified by these results. No further optimisation is started
in this task.

## Cleanup and preservation

Both physical modules passed full executable verification (status 0), and guest
POSIX checksums matched the pinned host images: before 3111447753/43824 bytes,
after 2086825125/42688 bytes. Stopped the service and moved /tmp/shase, setup and
cleanup scripts, and temporary Telnet configuration into Macintosh SE:Trash:shase.
Verified /tmp/shase and the configuration absent; Telnet and serial disabled.
Installed Clarice and SEControl Recovery preserved. Peer-restricted HTTP 8104
stopped. Snow stopped; disposable emulator disks/PRAM and host staging/build
copies moved to host Trash. Evidence, test sources, patch and latest candidate
module retained for review. No main changes, merge, tag, push or publication.

Final physical application free/largest returned exactly to the pre-test
347650/344450 bytes, with remaining=0. Host port inspection confirms the
temporary HTTP and Snow-forward listeners are closed.
