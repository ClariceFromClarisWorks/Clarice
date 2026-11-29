# Telnet lifecycle qualification

Focused follow-up to physical build2026111985. These tests do not publish,
replace a Core, enable serial or change authentication policy.

The optional server keeps a second native passive-open buffer only while an
approved peer is connected. It becomes the next connection after old-session
cleanup. A simultaneous extra client is closed before negotiation/authentication;
a two-guest-tick allowance lets an earlier peer FIN reach TCPStatus first.
Idle listening retains one buffer. A missing spare allocation falls back to
single-stream rearm and retries at most once per second. Ownership stays with
the registered service until every native PB and stream has detached.

This is a native MacTCP lifecycle correction, not a new shell concurrency model.
Apple's MacTCP Programmer's Guide describes one connection per stream and native
passive-open/close/release ownership:
https://bitsavers.org/pdf/apple/mac/developer/Networking/MacTCP_Programmers_Guide_1989.pdf
No upstream implementation code was copied. The existing adapter remains credited
to Bart Decrem/Macinclaude in src/commands/vendor/mactcp/README.md and LICENSE;
Telnet protocol remains the separately licensed upstream libtelnet.

Host checks:

    sh tests/remote-sessions/run-host.sh
    sh tests/telnet/run-host.sh
    sh tests/network-4b/run-host.sh
    python3 tests/commands/imports.py

The service mock holds two independently addressed native streams, deferred close,
failed abort/release, rejected peers and allocation exhaustion. It checks that a
new shell cannot start before the old one closes, that final output survives,
and that no driver-owned storage is freed. Client tests distinguish cancellation
from actual cleanup failures; the latter retain diagnostics and failure status.

Normal68000 builds:

    sh scripts/build-telnet.sh
    sh scripts/build-telnetd.sh

Snow: use the established private stopped System6 network fixture. Copy its two
HFS disks, profile, disposable verifier and private secret into
work/telnet-lifecycle/snow-LABEL. Install only the two freshly built CLX files
into the clone with tests/terminal-phase2/media.py's hfs helper. Keep the ordinary
build1985 Core. Never mount a live disk. The harness uses the existing private
Snow network driver from Clarice-Main-SelfUpdate-Merge/work/managed-1983/net and
the existing independent Python Telnet fixture environment.

    python3 tests/telnet-lifecycle/snow.py --label qualified

It runs12logout and12abrupt-disconnect cycles with zero retries required, protected
negative authentication, CLX checks, outbound normal close/refusal/cancellation,
status130 and absence of the false cleanup warning, then remote-off/ownership0.
Guest diagnostics/status files are extracted only after Snow exits. Host endpoint
latencies include transport and authentication; they are not guest rendering time.

Physical endpoint checks require explicit host/password-file/output arguments.
Use the existing SEControl/wget/appinstall-check deployment to separate temporary
aliases; never silently overwrite installed commands. Preserve the original
configuration before using a private generated verifier and restore it afterward.

    python3 tests/telnet-lifecycle/reconnect.py --host SE_IP --password-file PRIVATE_FILE --output RESULT --cycles 12 --ending logout --require-no-retry
    python3 tests/telnet-lifecycle/reconnect.py --host SE_IP --password-file PRIVATE_FILE --output RESULT --cycles 12 --ending disconnect --require-no-retry
    python3 tests/telnet-lifecycle/physical-check.py --password-file PRIVATE_FILE --output RESULT

physical-check.py intentionally targets the established192.168.1.252 SE and
/tmp/telnet-life fixtures. Run only after the candidate-ready marker. Native
outbound tests use SEControl separately, with stderr/status capture and an
independent peer. Never treat a control timeout as proof of a frozen Macintosh.
