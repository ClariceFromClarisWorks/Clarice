# Final native File Manager reconciliation

Baseline704e328/build1984; selected commitsf03ab87 and4577a82. See
outputs/hfs-reconciliation-1985/REPORT.md for qualified labels/results and the
physical handoff. All ordinary builds use the pinned68000 toolchain; diagnostic
builds are separately labelled. No physical device is contacted by these Snow
scripts. network.py uses only a disposable NAT guest/loopback forward and the
established local independent Telnet peer. Its generated password/verifier are
private ignored work files, not report contents.

Build scripts/build.sh, build-installer.sh and build-telnetd.sh. The exact commands
and sequential cases are in run-snow.py and the report. catalog.py reuses the
stopped catalog fixture's data, then replaces Core and the tested utility images
with exact revision payloads. It uses a partitioned secondary disk from the
managed fixture; a raw HFS floppy image is not a mounted SCSI volume in System6.
Diagnostic baseline source is git archive704e328 src plus the same tracked
completion probes on both versions; flags CLARICE_COMPLETION_DIAGNOSTICS and
CLARICE_CATALOG_TIMINGS. Distribution binaries have neither flag.

Use unique labels/fresh ignored fixture directories for reruns. Never mount a
running guest disk. request-frame/request-input files permit inspection/recovery
of the private headless guest; do not use these as performance measurements.
First-run native heap changes are retained in reports, compared against baseline;
only warmed steady-state scans are required to retain no memory. Guest time
prints hundredths derived from TickCount; nearest-tick reconstruction has at
most0.3tick display quantisation. Host waits/captures are never guest timings.

listing-recheck.py is the same matched normal fixture reduced to listing and
five repetitions after variance appeared in the mixed traversal workload.
Combined utilities/kit/verification/staging reuse the accepted rollup1984 tools;
staging uses versioned paths and does not switch the active updater. Large AFP
files use the previously established64KiB temporary-copy/readback workaround.
The optional ordinary Telnetd sidecar is distinct from the managed50 tools.

Product source inputs stay sealed throughout. Package creation uses the accepted
product commit in work/hfs-reconciliation-1985/product.txt; source, updater tar,
MacBinary/StuffIt independent extraction and every managed payload are verified.
Previous recovery files, indexes, release tags and excluded experiment refs are
checked against the initial preservation snapshot. Do not push/tag/publish or
run physical installation merely by running a test helper.
