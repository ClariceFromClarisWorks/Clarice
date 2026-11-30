# Testing Clarice

Host tests exercise source-level contracts and native API shims. They do not
establish real Macintosh timing, driver behaviour or hardware acceptance.
Use a C compiler, Python 3 and a POSIX shell. Run from the repository root:

```sh
sh scripts/test-shell.sh
python3 tests/shell/posix-focused.py
python3 tests/commands/imports.py
python3 tests/word-navigation/host.py
python3 tests/font-preferences/host.py
python3 tests/terminal/control-input.py
python3 tests/terminal/cursor-compositor.py
sh tests/release/run-host.sh
sh tests/repository/run-host.sh
sh tests/recovery/run-host.sh
sh tests/installer-c/run-host.sh
python3 tests/public-tree/host.py
```

Tests use temporary directories or ignored `work/`; some require an earlier
host build or command fixtures. Inspect the wrapper before running a specialist
test. Never use valuable files for fault injection, cancellation or deletion.
See [test fixture layout](../tests/README.md).

## Ordinary 68000 execution

Build with the pinned toolchain in [SOURCE-BUILD.md](../SOURCE-BUILD.md).
Use a legally obtained System 6 installation and compatible ROM in Snow; the
repository does not distribute Apple media. Retain a clean disk copy and use
identical terminal geometry, font, scrollback and fixtures for comparisons.
Diagnostic/profiling builds supplement ordinary builds, not replace them.

Verify all 50 utility imports and output/status, shell quoting and pipelines,
HFS forks/Finder metadata, cancellation and prompt recovery. Terminal checks
cover wrapping, cursor/selection, scrolling, partial exposure, Finder transitions
and resize persistence. Compare pixel results against matched fixtures. Measure
free heap and largest contiguous block across repeated runs and check zero
retained command allocations. Keep the 768 KiB partition unchanged.

Measure guest ticks for complete operations, reporting first/repeat runs,
medians, ranges and worst cases. Host screenshot/input latency is separate.
Reuse verified evidence when runtime bytes are unchanged. Physical SE tests
are required for materially hardware-dependent changes, particularly networking,
cooperation, devices and significant memory-management changes. Stop on unexplained
native faults or cumulative resource loss; a remote-control timeout alone is not
proof of a Clarice freeze.

## Publication boundary

Run `python3 scripts/check-public-tree.py` for the working index/commit tree.
Use `--base BASE --tip HEAD` to check every newly published commit as well.
Enable `.githooks`; CI repeats the check. Store engineering reports and captures
outside the checkout. No host test authorises publishing a release or deploying
to a Macintosh.
