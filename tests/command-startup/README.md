# Isolated small-command investigation

Base main15f6d41; report `outputs/command-startup/REPORT.md`.
Use accepted pinned Retro68/Snow paths in terminal-layout-share/provenance.json.
Private media only. No networking or physical control required.

Build with tests/terminal-phase2/build.sh LABEL, optionally
-DCLARICE_COMMAND_PROFILE=ON. Supply unchanged existing updater resources in
work/update-command. The diagnostic uses `selftest startup`; it is absent from
ordinary builds. For matched pre-change profiling, revert only the native-name
reuse in module_load_source while retaining identical diagnostic hooks.

`python3 tests/command-startup/run.py UNIQUE-LABEL BUILD [normal]` creates a new
private disk (refuses overwrite), copies the exact accepted basename/ls/cat
payloads, runs normal-video Snow, stops it before extraction. The normal mode
checks exact basename/cat pipeline outputs, error statuses, guest keyboard
cancellation and recovery. Original baseline2 predates the added keyboard check;
only candidate normal run claims this additional check.

`python3 tests/command-startup/analyze.py` checks the accepted labels and stores
phase ranges and normal first/three repeated ten-command batch timings. Normal
`time` is guest ticks formatted to hundredths, reversibly decoded to ticks.
Batch measurements include sh setup/parser/loop and output; they are not pure
inner-loop loader times. First output/framebuffer interval is a bound, not a
new framebuffer instrumentation point. Sub-tick runtime subphases remain bounded
by entry-to-return; do not treat them as individually resolved.

Focused host checks: compile tests/commands/update-host.c with ASan/UBSan and run;
run tests/commands/dispatch-host.py and imports.py. Build tests/shell/host.c with
vendor/mrsh AST/array/buffer/arithmetic/parser sources to work/sh-host and run
48 compare.py cases plus three cancellations. See host-focused.txt.
