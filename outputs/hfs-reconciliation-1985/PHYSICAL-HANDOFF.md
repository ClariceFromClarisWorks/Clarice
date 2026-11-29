# Focused SE acceptance handoff — build2026111985

Target: stock8MHz Macintosh SE,4MiB,System6.0.8. This is a focused consolidated
build acceptance, not a new benchmark campaign. Serial stays off. No scheduling
or direct-catalog experiments. Do not change System, networking, SEControl,
application partition, disk-cache settings or unrelated software for this test.

## Identity and recovery gate

The hardware candidate's product, seal, Core SHA256 and package checksums are in
REPORT.md, identities.json, verification.json and staging.json beside this plan.
Check these exact identities before starting; retain staged1984 and the active1983
recovery generation. The normal Telnetd sidecar is separate from the50 managed
utilities:42968bytes,SHA256
bbb034f3c4cc7385393ec8f50d4859d8c44a4f627d9a045c14de52492cc55827,
POSIX cksum2011212879. No password/configuration accompanies it.

First reconnect the established SEControl listener. Capture the screen before
input. Record the **actual installed** welcome build, Preferences, geometry,
font/size, scrollback, remote status, free heap and largest block. No installed
build has been inferred from old evidence. Current connectivity is recorded in
physical-handoff-state.json: no SEControl session and a timed-out read-only
Telnet connection. No physical installation was performed in this campaign.

Keep the current known-good application and its recovery copy. Use the existing
updater with an explicit versioned index; the canonical active index is unchanged:

    clarice update --check --source http://192.168.1.112:8089/full/stage-1985/index.txt

After identity/recovery checks, the existing deployment operation is:

    clarice update -y --source http://192.168.1.112:8089/full/stage-1985/index.txt

The complete fork-preserving manual/recovery kit is also available as
http://192.168.1.112:8089/full/stage-1985/Clarice-1985-Installer.sit.bin.
Use wget to download it to the **root of the actual Macintosh boot volume**, as
requested, not inside Clarice Data or a hidden development folder. Determine the
actual volume name with ls /mnt first. Example, only if named Macintosh HD:

    wget -O "/mnt/Macintosh HD/SE-1985.sit.bin" http://192.168.1.112:8089/full/stage-1985/Clarice-1985-Installer.sit.bin

Extract with the existing MacBinary/StuffIt procedure. No disk image is an
installer. Preserve both forks and Finder metadata. Reopen and confirm1985;
verify the50 managed utilities/receipts with existing updater checks. Keep user
Data and independent commands intact. The optional Telnetd is not silently
replaced by this50-utility updater: identify the installed service first. If it
differs, download Telnetd-1985.clx to a disposable temporary alias, cksum it and use
appinstall check. Stop the old service before running that alias; preserve its
configuration and existing service file. Do not change verifier rounds/passwords
merely for this rollup. Existing1000-round configurations retain their cost.

## Matched run

Use identical font, size, terminal geometry and short/medium history. Run at
least three repetitions; retain first and repeat results separately. Measure
complete operations with guest time/ticks, not SEControl round-trip or capture
latency. Record median, range, worst observed responsiveness, free heap and
largest contiguous block. Quiet SEControl heartbeats during timed intervals;
resume them for connectivity checks. No other input during remote mouse actions.

1. Protected Telnetd login/logout and reconnect; rejected login; ETX and IAC-IP
   cancellation of a finite/controlled workload; prompt/status130 recovery.
   Verify no password echo, pre-auth shell or dropped trailing output. Check
   outbound Telnet against the established independent peer: NVT negotiation,
   output, normal close, local escape, refusal and cancellation/status recovery.
2. Small/100/1000-entry directories: terminal ls -P, redirected ls -lah, find and
   du -a; compare output/statuses. Rapid Tab at first/last/no-match prefixes,
   broad common prefix and second-Tab bounded pages. Type/cancel during a scan.
   Create/rename/delete disposable entries in Finder and repeat listing/Tab
   without relaunch. Check quoted spaces, encoded slash/percent/dot names and
   explicit mounted-volume identity. Never alter real user files.
3. Existing64KiB lexical/numeric NetBSD sort fixture and representative shell
   verify/append workload. Check exact output and temp-file cleanup. Cancel both
   a shell loop and long utility through Ctrl+C and Command-period, then run
   pwd/ls/cat and inspect status runtime (remaining=0).
4. While finite foreground work runs, switch Finder/Clarice and check menus,
   window restoration, busy cursor and SEControl reconnect/capture. Confirm
   cursor, selection, wrapping, scrolling, resize and saved geometry/fonts.
   Do not import173bbe5 or describe a delayed control acknowledgement as a crash.
5. Repeat enable/disable, commands and UI transitions. Sample application and
   system heap plus largest block after warm-up; no progressive loss, retained
   command resources or stuck service ownership is acceptable.

## Stop and evidence

On an error or apparent freeze, stop sending input. Preserve the screen, exact
trap/error wording, last submitted/acknowledged action, build/service/config
identities, listener log and timing. Distinguish changing terminal output,
network timeout, menu/modal tracking and a physically frozen mouse. Follow the
existing crash-evidence protocol; do not dismiss/reboot until evidence is saved.
Past SE hardware/PSU instability is a hypothesis, not an established diagnosis.

Pass requires correct output/status, complete repaint, input/prompt recovery,
stable memory and useful responsiveness on the real SE. Snow evidence is not
physical acceptance. Record remaining native File Manager stalls honestly;
bounded enumeration cannot interrupt a synchronous Toolbox call. Stop after
this focused acceptance and report; no new features or automatic release.
