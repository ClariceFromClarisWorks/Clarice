# Protected login and TCP termination on System 6

The isolated 1981 candidate starts at 41294ba and includes the final-write
fix 1228965. Product change cbf7659 applies a GCC speed setting to one function
in the optional 68000 Telnetd module. Core, the client, Seriald, Kermit, the
verifier format, salt, round count, yield interval and the 768 KiB partition
retain their previous behaviour.

## Protected login

Private clone of the prior 4 MiB System 6.0.8 Snow Macintosh Plus, no FPU,
emulated DaynaPORT, same password verifier, loopback forward and independent
connections. Each set contains three sessions. Host values run from submission
of the password terminator to receipt of the complete authenticated prompt.
The diagnostic sampled Macintosh TickCount in the server. Snow ran accelerated,
so host seconds and guest ticks measure different clocks.

| Case | Raw observations | Median |
|---|---|---:|
| Ordinary baseline, host seconds | 14.175, 14.379, 14.267 | 14.267 |
| Ordinary candidate, host seconds | 11.799, 11.798, 11.769 | 11.798 |
| Diagnostic baseline, verifier guest ticks | 1325, 1324, 1325 | 1325 |
| Diagnostic candidate, verifier guest ticks | 1089, 1089, 1088 | 1089 |

The earlier 14.722-second observation is reproducible in scale. Median ordinary
login improved by 2.469 host seconds (17.3%). Verification saved 236 guest
ticks (17.8%, approximately 3.93 guest seconds at 60 Hz).

| Phase on the baseline | Observed interval |
|---|---|
| Host loopback TCP connect | Under 3 ms (ordinary builds); this ends at the forward |
| Connect through option replies and password prompt | 0.202–0.252 host seconds (ordinary) |
| Guest accept to queuing password prompt | 11–12 ticks (diagnostic) |
| Queuing prompt to last observed option reply at guest | 7–10 ticks; overlaps prompt delivery |
| First password byte through line terminator | 0–1 guest ticks with scripted entry |
| Line termination to verifier dispatch | 0–1 guest ticks |
| PBKDF2-HMAC-SHA-256 | 1324–1325 guest ticks, including 32–34 ticks in 62 cooperative yields |
| End of derivation through creating and binding session | 0–1 guest ticks |
| Session ready through final prompt send submission | 14–15 guest ticks |
| Submission through observed MacTCP send completion | 7 guest ticks |

Network data and options may arrive together. Client callback times include
when the script reads the stream. The automated password was written separately
from CR/LF; no human typing time or credential contents were recorded.
The dominant cost was the 1,000-round password verifier. The candidate builds
the same SHA-256 compression function with O3 and loop unrolling for this one
translation unit/function. There is no new authentication code path, allocation
or cache. All 62 yield points remain. Significant verification time remains
on a 68000 by design.

Optional file 42744 → 43824 bytes; loaded image 30976 → 32032 bytes. Three
ordinary samples on each side had identical heaps within each set. Baseline
app free/largest 316704/314924; candidate 315648/313868; system 43142/43070
bytes throughout. The 1056-byte app-heap difference matches the loaded code
growth. Each sample reported zero remaining command allocations. Candidate
module SHA-256: 75a3077c9acd794f6d5634cc298e6e7d1c5c2efe3516d8d687a00d65666a8b29.

## Termination semantics

The client drains unread bytes. A successful TCPStatus with no unread data
and state 14 (CLOSE-WAIT) produces connectionClosing; with complete Telnet/VT
state this returns shell status 0. Other non-established terminal states
produce connectionTerminated. A native status error propagates directly.
TCPActiveOpen errors survive cleanup. Local escape flushes pending bytes;
Command-period and native userCanceledErr return 130. Native I/O completion
and error propagation are independently covered by tests/network/tcp-host.c.

Snow's NAT host-read path calls the same smoltcp socket.close() on host EOF
and on host read error, allowing queued bytes to drain before a guest FIN.
The peer fixtures run on separate ports to establish which closure occurred.
The tagged payloads, host reset warning and guest TCPStatus traces establish
where the distinction disappears. No client-side rule could recover the
missing information without misclassifying legitimate FINs.

| Condition | Observation |
|---|---|
| Orderly FIN | TCPStatus 0, state 14, unread 0, shell 0 |
| Abortive host close using zero linger | NAT logged ECONNRESET, guest reported TCPStatus 0, state 14, unread 0, shell 0 |
| Empty host port | Mac error -23016, shell 1. NAT itself logged a five-second connect timeout. An actual refused SYN was not observed, so this is evidence for timeout only |
| Open error versus stalled open at native boundary | Host shim separately returns openFailed or commandTimeout and releases ownership in both cases |
| Local quit after xyz | Peer receives all three bytes, shell 0 |
| Command-period | Shell 130 with terminal restored |

The diagnostics add no production logging. There are no MacTCP completion
callbacks to retain in these paths. Polling uses stable parameter blocks,
and an outstanding request retains its buffers until driver detachment.
Real driver behaviour under prolonged link loss remains open.

## Regression and limitations

Two ordinary outbound sessions exercised peer echo and 100-row bursts.
The peer received xyz before local quit; separate Command-period cancellation
returned 130. Capture cancellation status at the next prompt: cancellation
also skips later commands on that same input line. Three malformed, oversized
and truncated replies returned 1, then a valid reply returned 0. This run
checked peer interaction, recovery and final bytes; it did not pixel-compare
all burst rows. The host suite checked the final logout marker byte for byte,
full queues, cancelled terminal and binary writes, and delayed native ownership.

The ordinary protected candidate accepted another client after disconnect
during streamed output, returned EOF on disable, rejected an incorrect
password without echo and recovered for the next protected login. A separate
matching probe injected TCPCreate error -36 for 600 guest ticks on rearm.
The guest reported retrying and then accepted a session automatically.
See regression.json for individual statuses, heap observations and runtime
ownership. The native harness passed twenty repeated allocation/release
cycles, timeout, cancellation, failed abort and failed release with no
retained driver-owned storage. No physical measurements, long-duration
heap claims or Kermit changes are part of this result.

The physical procedure is in PHYSICAL-SE.md. Exact binaries are in identity.json.
For reproducibility see tests/network-reliability/README.md and the four raw
login files (base, final, profile and experiment). The diagnostic compiled
separately from the ordinary candidate.

Quitting Clarice with the final authenticated client connected delivered EOF
and returned System 6 to Finder (finder-after-quit.png).
