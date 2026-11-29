# Private-LAN password cost

Explicitly authorised policy change: new Telnet passwords use 32 PBKDF2-HMAC-
SHA256 rounds. Existing 1000-round verifiers retain their original cost until
password re-entry in Preferences or telnetd --preferences. Changing peer/port
without entering a password preserves the cost. Only 32 and 1000 are admitted;
zero, other weak values and excessive costs are rejected. Old Telnetd binaries
reject 32-round files; rollback needs the original configuration or resetting
the password with the old build. Clients and the runtime ABI do not change.

Peer checking, the 300-tick failed-login cooldown, salt/verifier lengths, full
comparison, password wiping, no pre-auth shell and disabled-by-default operation
are retained. Seriald stays at 1000 rounds. This deliberately lowers resistance
to offline guessing in exchange for usable private-LAN latency; it does not
add wire encryption or claim equivalent password-storage strength.

Run tests/remote-sessions/run-host.sh for independent 32/1000-round answers,
configuration save/reload and password re-entry migration, rejected costs,
peer rejection, cooldown and cancellation. Use tests/sha-bounded/logins.py for
three ordinary full-login measurements or add --profile with the existing
prepare-traces.py diagnostic build to record guest derive ticks. Keep diagnostic
and ordinary timings separate. negative.py takes explicit host, port, private
password-file and output; it checks wrong/empty/overlong rejection, immediate
retry denial, pre-auth cancellation and protected recovery without saving secrets.

Use an isolated Snow disk before the physical SE. Test the new binary against
an unchanged 1000-round file first, then the 32-round fixture. Test a mismatched
peer, restore the original peer, and compare free/largest blocks and retained
allocations. On the SE use temporary aliases and configuration only; stop the
service, restore the original config state and trash staging files afterwards.
