# Clarice testing and reproduction

30 November 2026. This is a runbook; no builds, benchmarks, guest runs or hardware
operations were performed for the documentation task. Existing results are linked
in [PERFORMANCE](PERFORMANCE.md) and [release qualification](release-0.6.0/REPORT.md).
Use fresh labels/disposable images and never overwrite accepted evidence.

## Environment and working directories

- Main: `/Users/williamprestwich/Documents/ChatGPT/Clarice-Main-SelfUpdate-Merge`.
- Exact 1986 build/packages: sibling `Clarice-Dev-1986` and `Clarice-Release-060`.
  Main's ignored build/seal are 1985 recovery. A source checkout is not a build.
- Host tools: Python 3, C compiler/clang, sanitizers, git, Docker/linux-amd64,
  hfsutils in the pinned container, sips/unar for image/archive inspection.
- Compiler image:
  `ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c`.
- Host archive verifier: `clarice-local-archive-verifier:1981` (independent unar).
- Existing networking peer Python:
  `../Clarice-Network/work/research/venv/bin/python`; check it/dependencies first.
  Private password/config fixtures belong in ignored work, never a public report.

## Focused host correctness (repository root, isolated task checkout)

Choose affected suites; do not run every historical test for a one-line doc edit.
The release combined set was:

```sh
mkdir -p work/terminal-closure work/command-startup-deep
sh scripts/test-shell.sh
sh tests/network-4b/run-host.sh
sh tests/remote-sessions/run-host.sh
sh tests/telnet/run-host.sh
sh tests/sha-bounded/run-host.sh
python3 tests/commands/imports.py
python3 tests/commands/dispatch-host.py
python3 tests/command-startup-deep/host.py
python3 tests/command-startup-deep/selected-host.py
python3 tests/font-preferences/host.py
python3 tests/terminal-phase2/host.py
python3 tests/terminal/preferences-noop.py
python3 tests/terminal/menu-noop.py
sh tests/utility-correctness/run-host.sh
sh tests/release/run-host.sh
sh tests/installer-c/run-host.sh
sh tests/recovery/run-host.sh
sh tests/repository/run-host.sh
```

Expect 48 shell cases+3 cancels, 203 normal/205 profile bindings, no sanitizer faults,
correct statuses/bytes, balanced ownership and the suite's PASS lines. Host mocks
exercise actual adapters but cannot establish MacTCP/Serial Manager driver timing.
Some scripts write historical output paths; select a fresh checkout or redirect
logs rather than overwrite canonical evidence. Missing work directories/stubs are
harness failures, not necessarily product failures. The v0.6 dispatch test includes
`program_kind_at`; older harness copies that omit it fail compilation.

Loader fault/low-memory/receipt cases use production module code in
`tests/commands/update-host.c` and selected-loader wrappers. Filesystem error/
cancel/fork tests are in `tests/filesystem-confidence`, `tests/recovery` and
`tests/ports/safe-save-host.c`; the established wrappers retain required stubs.
Use recorded commands in each report, not an invented standalone compile command.

## Ordinary 68000 build (future implementation task only)

Create an authorised isolated task checkout from current main. Never run a full
build in the only accepted-artifact worktree. From its repository root:

```sh
sh scripts/build.sh
sh scripts/build-installer.sh
python3 scripts/release.py check
python3 tests/commands/imports.py
```

The full build includes 50 managed utilities, bundled updater and helper, then seals
source inputs and payloads. Native installer is separate. Inspect CLUP build,
normal 68000 flags, imports and SIZE 768 KiB; compilation is not execution acceptance.
Build.sh moves prior work/build and removes its old seal. Fresh builds avoid the
old BusyBox entry cache's missing help-output.h dependency. Network downloads need
pinned source hashes; container build uses the existing offline/pinned setup.

## Snow: do not lose machine-local prerequisites

Existing network-capable headless binary:
main `work/managed-1983/net`, SHA256
`42b0f1b2bfe35cec8c7012f14ae43fed6faad03f1f78241bb072cd0a92468ca7`;
source `work/managed-1983/net.rs`, SHA256
`2e51d05280eb6c9bebe094b1242b52e337c480eef7783a1a59112c75bb4bff19`.
Preserve both; the wrapper is not a substitute for a pinned/rebuilt Snow core.
The separate input-fix build is reproducible with
`sh scripts/build-emulator-input.sh`, upstreama 921 b 108 plus
`patches/snow-plus-input.patch`, Rust 1.95/Cargo.lock. It does not install or launch
Snow and is not automatically the same executable/NAT configuration as net.

Private Plus ROM:
`/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM`,
SHA256 `dd908e2b65772a6b1f0c859c24e9a0d3dcde17b1c6a24f4abd8955846d7895e7`.
Never distribute ROM/System/Finder images. Seed identity, controls and renderer
pins are in [provenance](terminal-layout-share/provenance.json).

Stopped seeds include main `work/managed-1983/base.hda` (installed 1982),
`newB.hda` (Perf volume), `work/hfs-1985-network/system.hda`/`other.hda`, and the
actual 1979 `work/vi-standard-1979/fresh-installed.hda`. Dev 1986's
`work/development-1986/update-snow/system.hda` is now updated 1986, **not** its old seed.
Check lsof before mounting; `tests/terminal-phase2/media.py:hfs` enforces this.
APFS `cp -c` clones are test preparation only. HDA files are never user installers.

### Current update and package checks

In **Clarice-Release-060**, with its matching accepted support artifacts:

```sh
python3 scripts/release.py check
python3 tests/release/verify-060.py
python3 tests/release/update-060.py v051 --label my-v051-01
python3 tests/release/update-060.py dev1986 --label my-current-01
```

Choose fresh lower-case/digit/hyphen labels; the example names must not already exist. The runner
rejects existing directories, verifies the actual old Core against the published
v0.5.1 ZIP, stages an unchanged mounted repository in a private image, then checks
helper/relaunch/finish, 50 exact payloads, Core forks/Finder identity, preserved
append-only journal, statuses/output and remaining 0. Current 1986 is a safe no-op.
Wrong inherited Finder coordinates once opened Saved Clarice 1974: use the retained
name-sorted selection and inspect captured launch identity. An old banner/build
means an invalid trial, not a valid update comparison.

Native installer GUI upgrade and app-only uninstall evidence is in
[installer records](release-0.6.0/installer/installed.json) and
[uninstall records](release-0.6.0/installer/uninstalled.json). Full-Data native
removal has earlier Installer C Snow evidence; release 1986 reran app-only, not full
Data deletion. Host 55 fault boundaries remain separate from hardware guarantees.

### Combined networking, utilities and pixels

`tests/development-1986/prepare.py` and `snow.py --label integration` are the retained
combined runners, tied to machine-local seeds/support objects and fresh directories.
Read them before invocation: prepare validates the exact qualified Telnet pair,
installs only into clones and refuses an existing work directory. Release reruns
used private copies with a new label/output prefix, retained under release work.
Do not rerun hardcoded labels over their accepted files.

Expected: 50 CHECK statuses 0; exact 64 KiB sorts/regex/literal/pipeline/quoted/appended/
live-HFS outputs; false 1, invalid 2; 12 logout+12 abrupt reconnects/no retry; auth
negatives/cooldown/recovery; outboundcancel 130/no false warning, close 0, refusal 1,
stop 0; remaining 0; native scroll 24 bursts+20 views and 153 scrollbar comparisons,
all pixel mismatches 0. Loopback NAT 23896 for guest 2323; independent peer 23897.
See [lifecycle reproduction](../tests/telnet-lifecycle/README.md).

For renderer/font changes use the existing opt-in suites, not a newly invented
pixel oracle: [terminal integration](../tests/terminal-final-integration/README.md),
[font integration](../tests/font-integration-1982/README.md),
`tests/font-preferences/snow.py`, `tests/native-mono/ordinary.py`.
Main benchmark builds use CLARICE_TE32K_BENCH; event/profile flags are documented in
those runners. Save normal-build checks separately from 305/466 diagnostic assertions.
Normal and profiling images need matching patches/builds; never install a probe
that requires a private profiling Core into the accepted system.

### Matched performance

Use ordinary before/after 68000 builds with identical tools, font/grid/history,
receipt policy, fixtures, OS/cache/foreground state and emulator pacing. Three
repetitions minimum; record raw ticks, median/range/worst, first/warm and owners.
`tests/command-startup-deep/run.py LABEL BUILD normal` and its README define the
startup fixture; full `time` pipelines require enclosing-shell scope, not just
first-stage timing. `tests/performance-rollup-1984/README.md` defines short and
retained-AST suites. Keep their numbers separate. Report instrumentation accounting,
Native API subsets and output-first versus framebuffer-first distinctly.

Snow native callbacks/NAT, acceleration, disk caches and scheduling differ from
real MacTCP/SCSI/MultiFinder. An emulated partial wildcard listener passed where
physical MacTCP refused it. Host login/capture delays are not guest rendering.
Use actual hardware only for a separately authorised targeted gate.

## Physical SE: observation and recovery protocol

Last target 192.168.1.252; laptop 192.168.1.112. Do not infer current connectivity,
stack revision or configuration from the last session. **Leave serial off.**
From main, a local control-status check uses:

```sh
python3 tools/se-control/control.py --socket work/activation-1986/control.sock status
```

Read status before any input. Capture/inspect fresh screen and foreground app;
verify every typed command before Return. Legacy 5968/stale physical.sock and the
recovery-token file are not the configured 5972 pair. Do not expose/reset the real
pairing token. A heartbeat or TCP handshake is not readiness for keyboard input.
No fast typing, overlapping commands or repeated blind clicks to “unstick” Finder.

When hardware testing is authorised: retain known-good Core, both recovery versions,
Preferences and original service config; deploy exact checksummed kit via wget to
volume root, verify guest cksum/appinstall before launch. Warm and cold samples
must be labelled. Measure app free/largest and system free/largest separately,
plus remaining command allocations after repeated comparable operations.
Cancellation requires status 130, subsequent prompt/command success and unchanged
fixtures. No stress unplug, power cut, forced crash or disk mutation is implicit.

On trap/freeze/disconnect: stop new input; record exact dialog wording, last
acknowledged action, front application, build/hash, timestamp, transport and logs.
Capture only if responsive. Distinguish host peer, SEControl, OS mouse movement
and changing terminal output. Silence during a long benchmark is not proof of a
freeze. Do not reset/reboot until evidence is preserved and recovery is explicitly
needed/authorised; no diagnosis of PSU or TCP stack from an error label alone.
Normal close/reopen is preferred when responsive; failed callback detach can
legitimately block Quit. If hardware is inaccessible, complete host/Snow work and
report the exact physical gate rather than claiming acceptance.

## Documentation validation

For this handover only: verify local links/anchors, JSON inventories, referenced
source/functions and commit identities; check diff excludes product inputs;
preserve pre-existing dirty files and refs. Do not compile/run product tests for
these documentation-only edits. Historical output containing CRLF/prompt spaces
is evidence, not product whitespace to rewrite.
