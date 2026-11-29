# Bounded 68000 SHA byte-copy optimisation

Run `sh tests/sha-bounded/run-host.sh`, `sh scripts/build-telnetd.sh` and
`sh tests/sha-bounded/build-vectors.sh`. The generated answers use Python hashlib
independently; `vectors.c` tests SHA message boundaries, PBKDF2 salt/password
boundaries, odd input/output addresses, guard bytes and cancellation polling.
Run the vector CLX on real big-endian 68000 Snow before hardware deployment;
host sanitizers alone exercise the portable byte path, not the opt-in copy path.

The production change is opt-in to GCC 68000 Telnet only. Native byte order makes
`memcpy` into the existing W array and from the state words equivalent to byte
packing. The native runtime copy handles arbitrary alignment; no aliasing cast,
extra scratch buffer, allocation, resident cache or authentication-policy change.
Upstream SHA and fast-pbkdf2 attribution remains intact. This implements the
byte-conversion opportunity identified in the upstream author's discussion:
https://jbp.io/2015/08/11/pbkdf2-performance-matters/

Use the existing isolated Snow/MacTCP fixture and separate before/after service
aliases with the same protected configuration. `logins.py` accepts host, port,
private password file and output path; it records three full logins, application
memory, status/remaining allocations and logout EOF. Never put passwords in
command arguments or reports. Also exercise wrong/empty/overlong rejection,
pre-auth pipelining and cancellation/recovery. A private physical SE run uses
only /tmp aliases and an absent-original temporary configuration, cleaned up at
the end. Do not replace installed Core or /bin for this comparison.
