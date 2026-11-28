# Physical SE acceptance card

Use an isolated candidate on the stock 8 MHz SE with 4 MB, System 6.0.8,
MacTCP and DaynaPORT. Retain the ordinary binary and matching close diagnostic.
Record Core and CLX hashes, driver version, 768 KiB partition, DNS settings,
peer IP, guest geometry and helper/screensaver state. Use a disposable
password with the peer allowlist enabled. Keep credentials, packet payloads
and keyboard captures out of logs. Record initial app/system free and largest
blocks. Record host monotonic times separately from guest TickCount.

1. **FIN / RST.** On the same trusted LAN peer use close-peer.py twice on
   different ports, first with --mode fin and then --mode reset. Bind to that
   peer's LAN address and restrict --peer to the SE address. Submit each local
   Telnet command followed on the same shell line by capture of its exit status.
   Verify the marker reached the SE, the prompt returned and a following command
   ran. Repeat with the diagnostic to record MacTCP status/error, state and
   unread count. Capture only TCP flags, endpoints and timestamps on the host
   if necessary. Repeat three pairs. A guest FIN after both host endings is
   an ambiguous driver observation, not proof the SE can distinguish a reset.
2. **Refusal / timeout / DNS.** Compare a confirmed closed port on the peer
   with one on which that controlled peer silently drops SYN. Verify the peer
   trace, record open result, elapsed time and status. Restore the peer fixture.
   Repeat a reachable service by numeric address and a local DNS name with a
   known A record; test a deliberately nonexistent name and recover at prompt.
3. **Login.** Run three new protected sessions on baseline and candidate
   under identical settings. Timestamp connect, password prompt, CR/LF and
   authenticated prompt using a secret-free client log. Verify no password
   echo, wrong-password rejection without a shell, and a subsequent valid
   login. If phases diverge, use the matching timestamp-only diagnostic.
4. **Burst and Finder.** Use the existing echo and 100-row burst fixture,
   verify final row and final typed bytes before local quit. During bounded
   bursts switch to Finder and back, record worst observed UI stall, verify
   Command-period/status 130, then run pwd. Repeat connected/disconnected
   heap samples using the same measurement command and shell context.
5. **Loss and teardown.** During a disposable text stream disconnect the
   peer's network link (leave the SE hardware and boot device untouched).
   Time until the guest reports an error or accepts cancellation. Verify
   Finder responsiveness and resource reclamation after reconnection.
   Perform six reconnects, logout and disable with an idle client attached;
   compare largest blocks and retained allocations. Quit with an authenticated
   idle client and verify EOF and Finder. If a driver keeps ownership, record
   it and stop; do not reset the machine to manufacture a successful recovery.

Follow the crash-evidence protocol at the first exception. Preserve the screen,
time, foreground app, action, build, memory, driver and SEControl state before
any recovery. No physical run was performed during the Snow investigation.
