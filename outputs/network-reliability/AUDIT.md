# 1981 network reliability audit

Reference c5482f6 includes product ed425e4. The passive listener in
src/commands/remote/telnetd.c owns a MacTCP stream, outstanding parameter
blocks and bounded queues. It checks the configured peer before authentication,
opens one independent Core shell session and yields during writes. Preferences
own enable/disable. Driver-owned storage must survive outstanding I/O.
Outbound telnet.c uses the common NetConnect/NetSend/NetRecv/NetClose active
client path and optional VT100 screen. Both endpoints reuse libtelnet, including
IAC framing and option negotiation. Their stream lifetimes differ.

Review priorities before implementation:

1. A remote command's final write can return its full count after cancellation
   or transport failure. A writer leaving the queue-space wait can also enqueue
   another fragment after a terminal condition. Check text and binary paths.
2. A local outbound quit escape can bypass the normal end-of-batch transmit
   flush. Check ordinary bytes and pending VT arrow-prefix bytes.
3. Retain the existing peer allowlist, verifier, native cleanup retry, bounded
   echo backpressure and session ownership. Remote Tab is whitespace and history
   is limited. Outbound advertises fixed initial window size, no idle timeout,
   and no urgent SYNCH. Telnet carries credentials in cleartext.
4. Existing network-4a through 4e reports cover native ownership, listener
   recovery, remote editing, cooperative waits and Kermit. Distinguish those
   earlier guest binaries from fresh candidate tests.
