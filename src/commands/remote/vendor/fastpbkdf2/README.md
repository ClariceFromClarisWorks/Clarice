# fastpbkdf2

Joseph Birr-Pixton's CC0 implementation:
https://github.com/ctz/fastpbkdf2 (CC0 dedication retained in LICENSE).

../../pbkdf2.inc retains the upstream generic HMAC/PBKDF2 implementation with a
thin adapter to Clarice's existing public-domain libutil SHA256. SHA1/SHA512 and
OpenSSL dependencies are omitted. Byte stores avoid unaligned 68000 accesses.
The iteration loop yields every 16 rounds for native UI/cancellation.

The standard `telnetd` and `seriald` services both use this code. Serial uses
1,000 rounds. On a private LAN, Telnet uses 32 rounds for newly set passwords
and continues to accept existing 1,000-round verifiers until the password is
set again. These work factors are deliberate legacy CPU compromises with
limited resistance to offline password guessing. Use a unique strong password.
Telnet carries it without transport encryption. A five-second reconnect
cooldown limits online guesses. Telnet retains the allowed-peer filter.
Salt is unique time/tick/previous-salt derived data, not a claim of
cryptographically random key generation. No Unix file permissions are implied
on HFS: anyone able to read this volume can read the verifier.
