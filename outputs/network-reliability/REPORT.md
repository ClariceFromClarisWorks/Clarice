# System 6 network reliability candidate

Isolated branch codex/network-reliability-1981, derived from c5482f6
(product ed425e4, build 2026111981). The 1981 Core and the standard Kermit
binary came from the accepted installer readback. Only the server and client
modules were replaced in the disposable guest. The release catalog and physical
installations were outside this experiment.

## Confirmed fixes

* **Telnetd, medium severity.** A cancelled one-byte session write returned 1
  on the baseline. The server now propagates failure/cancellation observed while
  waiting for queue space or pumping the final fragment. The binary reader
  rechecks state immediately after polling. Tests hold a native send pending
  and cancel both text and binary writes with a nearly full queue. Neither
  appends another byte. Already submitted bytes cannot be recalled.
* **Outbound Telnet, medium severity.** Typing x and Ctrl+] q during the same
  input batch returned success and lost x. The client now resolves a pending
  VT escape prefix, flushes the transmit batch, and propagates a failed final
  send. The local quit sequence stays local. Host tests cover the baseline
  failure, success, final-send failure and pending ESC [.

The negative controls and sanitizer results are in this directory. Both modules
use the existing runtime ABI. Client file/loaded image grew 60/24 bytes.
Server file/loaded image grew 112/64 bytes, relative to the same 1981 source
built with the pinned Retro68 compiler. No additional queue or heap allocation.
The partition remains 768 KiB. The server fix also affects the existing serial
backend's shared write path. Its existing host ownership tests passed.

## Ordinary Snow and injected failures

Macintosh Plus ROM, no FPU, emulated 68000, System 6.0.8, 4 MiB, emulated
DaynaPORT and Snow NAT. Snow reported acceleration around 1.5–1.6×.
The inbound host forward bound only to 127.0.0.1. Outbound peers accepted the
test host's NAT traffic. Measurements below are host-to-guest observations,
including scheduling, NAT and host buffering.

| Six normal listener sessions | Median | Range |
|---|---:|---:|
| Connection through prompt, explicit no-password fixture | 0.290 s | 0.225–0.446 s |
| One character through network echo | 0.170 s | 0.163–0.180 s |
| Command through first ten payload bytes | 0.644 s | 0.636–1.152 s |
| Command through complete 8,100-byte file and prompt | 1.934 s | 1.850–2.512 s |

All six transfers matched all 100 records including NVT line endings. Effective
file bytes per second including command startup were 3.22–4.38 kB/s. Six
in-session samples were identical: application free/largest 316718/315126,
system 43142/43070 bytes, zero retained command allocations. Protected connect
through prompt took 14.71 seconds in a separate sample including TCP and
password derivation. See snow.json and recovery.json.

* Normal protected service passed second-client rejection, raw Ctrl+C and IAC
  IP cancellation, independent local Command-period, disconnect during streamed
  output, subshell exit, logout and reconnect. Stopping a listener locally
  while a client was connected closed that connection. Three disable cycles
  returned system free/largest 63842/63770, with application free
  325704/325702/325704 and largest 324214. System allocation released was
  20700 bytes. Immediate new connections can encounter EOF during teardown or
  startup. A later connection succeeded. This limitation is documented.
* A separately built probe uses the candidate service and real .IPP calls, with
  TCPCreate forced to return -36 for 600 guest ticks after the first session.
  The guest reported retrying, then accepted a new command without a manual
  restart. The ordinary protected service was restored afterwards.
* Outbound Telnet exchanged echo and a 100-line burst with telnetlib3.
  Peer close, buffered xyz followed by local quit, local cancellation and a
  non-listening port returned 0/0/130/1. The peer recorded x, y, z in order.
  The non-listening endpoint gave Mac error -23016 in this NAT setup. A peer
  close occurred before the first status-capture keystrokes were fully accepted.
  Repeating with status capture already on the command line returned 0.
  No claim of typeahead preservation across screen teardown.
* Four successive ordinary clients received malformed, oversized, truncated
  and valid responses. Their statuses were 1/1/1/0. Host tests additionally
  cover fragmented negotiation, doubled IAC, CR-NUL, crossing/refused options,
  ECHO, SGA, terminal type, initial window size, queue saturation, natural EOF,
  reset, deferred native completion, failed cleanup, allocation faults and
  recovery. The MacTCP send API reports completion/error of a write descriptor.
  TCP segment boundaries are transparent to the client.
* Earlier Snow evidence in network-4b through 4e covers authentication failures,
  local editor activity, Preferences, idle waits and native ownership. Refer to
  those results for the original configurations. The new fixes have no measured
  performance speedup. CPU percentage, true peak heap during protected login,
  Finder paint latency and a timing A/B against unmodified 1981 were unmeasured.

## File transfer and future serial reuse

E-Kermit 1.8 already sends and receives through the session wire interface.
Manual send/receive reached independent C-Kermit 9.0.302 over the protected
candidate Telnetd. A 4352-byte MacBinary fixture returned byte-for-byte,
including all byte values, in 31.83 host seconds including login and commands.
See kermit.json for its digest. The host E-Kermit relay also passed checksum
retry, cancellation and a subsequent successful transfer. Ordinary files
transfer the data fork. To preserve resource forks and Finder metadata,
transfer a fork-preserving container intact.

Use negotiated BINARY in **both** directions; libtelnet doubles IAC and strips
Telnet commands before E-Kermit sees bytes. The server's transfer-only input
ring costs 4096 bytes alongside the loaded Kermit command and its buffers.
The outbound interactive client currently has no handoff to E-Kermit.
The existing acquire/read/write/release interface is also the serial reuse
point. Keep serial as raw packets without IAC framing. Manual entry already
works with the reference peer; RFC 2840 would add negotiated server-mode
control. RFC 2839 describes a dedicated Internet Kermit Service. Neither is
required for this manual transfer. No option or IP service was added.
[RFC 2840](https://www.rfc-editor.org/rfc/rfc2840.html) ·
[RFC 2839](https://www.rfc-editor.org/rfc/rfc2839.html)

## Hardware acceptance boundary

On the stock SE, measure connection and password delays independently, slow
peer/backpressure behaviour, idle and active responsiveness, Finder switching,
app/system heaps before and after long sessions, and driver ownership after
cable loss, timeout and shutdown. Check DNS using the real resolver. A driver
which never relinquishes an outstanding request can indefinitely delay cleanup
while Clarice yields. The guest tests cannot establish a teardown bound for
that hardware. Keep Telnet restricted to a trusted peer and network because
passwords and subsequent session contents travel in cleartext.

## Final outbound and shutdown checks

The normal client survived 32 host seconds of ordinary inactivity (status 0
after the peer sent more text and closed). A lone IAC timed out (status 1)
after 19.43 host seconds at the accelerated emulator rate. A subsequent valid
connection succeeded. The abortive-close peer used SO_LINGER with zero time.
Snow NAT logged OS error 54, then closed its guest-side connection. Clarice
reported 0. Native TCPStatus CLOSED/error handling passes the host harness,
but end-to-end reset classification remains **unverified** on real MacTCP.
An unused host port also appeared as a timeout in Snow. Use real refusal, FIN
and reset cases on the SE before accepting physical error discrimination.

Protected connection to password prompt took 0.223 s; password submission to
shell prompt took 14.722 s in the separately timed run. No password echo.
Local Command-Q with this authenticated client connected returned EOF to the
client and returned the guest to Finder. See endings.json and
finder-after-quit.png. Pure CPU occupancy and real Finder responsiveness under
sustained traffic require separate measurements. A native driver that holds
its request indefinitely has no validated completion deadline.

Reproduction details are in tests/network-reliability/README.md. SHA-256
identities and loaded sizes are in binaries.json. No release assets were created.
