# Private 1981 Snow checks

Build with scripts/build-telnet.sh and scripts/build-telnetd.sh. Clone the stopped
network-4c System 6 disk, second disk and PRAM. Install the accepted 1981 Core,
managed tools and these two CLX files into that clone with hfsutils. Point all
workspace disk/PRAM paths at the copies. Use SnowRemote with its existing
loopback-only forward, for example SNOW_TELNET_FORWARD=23781,10.0.0.2:2323.
The guest accepts only peer 10.0.0.1. Use a disposable image and credentials.

For the six-cycle no-password timing fixture, create the input once in Clarice:

    awk 'BEGIN {for(i=0;i<100;i++){for(j=0;j<8;j++)printf "0123456789";print ""}}' > /tmp/net-payload
    wc -c /tmp/net-payload

Expect 8100. Run the following from the checkout on the host, allowing the
listener to rearm between clients:

    /usr/bin/python3 tests/network-reliability/snow.py --port 23781 --output work/timing.json

The script verifies 8200 cooked NVT output bytes per cycle and records external
elapsed seconds. For protected login use the existing disposable verifier and
tests/remote-sessions/lifecycle.py at its configured loopback port. Run
tests/remote-sessions/kermit-guest.py with --transport telnet, --port,
--peer and --output. Supply CLARICE_TEST_PASSWORD privately.

For outbound interoperability run tests/telnet/server.py with its peer allowlist.
From the local guest terminal submit the client and status capture as one line:

    telnet HOST PORT; echo $? > /tmp/client-result

Send echo HELLO and burst. Terminate separately using the peer's close command,
Ctrl+] q after xyz, and local Command-period. Expect 0, 0 and 130. Repeat against
an unused port for status 1. tests/telnet/fault-server.py accepts four successive
connections for malformed, oversized, truncated and subsequent valid responses.
Use --dumb for these four cases. Check each status and the recovered prompt.

To inject the finite listener failure, compile tests/network-4c/listener-guest.c
in place of telnetd.c using the ordinary build-telnetd.sh options, link the same
telnet-engine.o and pack with runtime 1.9. Run the private probe in the guest
with --no-password --peer 10.0.0.1 after remote off. Connect, disconnect,
capture remote status while retrying, and reconnect after 600 guest ticks.
Stop the probe and restart the normal protected listener. Sample netheap2 and
status runtime across enable/disable cycles. Never install the probe elsewhere.

Host checks: sh tests/network-4b/run-host.sh, sh tests/network-4c/run-host.sh,
sh tests/network-4d/run-host.sh, sh scripts/build-kermit-host.sh followed by
python3 tests/kermit/host.py. The MacTCP fixture simulates deferred completions
and allocation failures. It does not model physical interrupt timing.

For the final four connection endings, use a peer that (1) sends a greeting,
waits 32 seconds, sends a second line and closes, (2) sends IAC alone and
waits for client close, (3) sends a line and uses abortive SO_LINGER close,
and (4) sends a line and closes normally. Collect the shell status after each
command in the guest. Compare the reset against Snow NAT's host-side error
log. Test local Command-Q while an authenticated client waits at its prompt;
confirm EOF and visually verify Finder.

For the 41294ba follow-up, generate diagnostic-only C copies on each revision:

    python3 tests/network-reliability/prepare-traces.py work/login-traces

Compile login.c in place of telnetd.c with -iquote src/commands/remote and
the same compiler, flags, telnet-engine.o, linker and runtime 1.9 as the ordinary
service. Compile the generated nettcp.c with -iquote src/commands/vendor/mactcp
in place of nettcp.o in the existing build-telnet.sh link, runtime 1.1.
Install under separate aliases in a private clone. Start the diagnostic service
with the same saved protected configuration. Its first post-login command emits
absolute guest ticks, the number of verifier yields and total ticks in those
yields. It records no password bytes. Use a fresh empty generation directory
for each revision. On 41294ba, run the tracked generator from the follow-up
checkout, using the 41294ba worktree as the working directory.

    /usr/bin/python3 tests/network-reliability/login-timing.py --port 23791 --profile --output work/profile.json

Supply the disposable CLARICE_TEST_PASSWORD through the environment. Omit
--profile for ordinary builds. The host parser timestamps option callbacks
when it consumes the stream; options and the prompt may share a single read.
First-input and CR/LF may likewise share one guest receive batch. All timestamps
are endpoint observations. They cannot be added across clocks.

For reset discrimination run two instances of close-peer.py on distinct ports,
one per mode. Direct the local diagnostic client's stderr to separate guest
files, then collect both files and both exit statuses. Preserve the Snow NAT
error log and each peer's acceptance log to distinguish which endpoint closed.
