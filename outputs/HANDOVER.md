# Clarice engineering handover

**Start here. Latest allocation checkpoint: 30 November 2026.**
Read [CURRENT-STATE](CURRENT-STATE.md) before the earlier handover below. Local main
is a documentation-only child of0b191f0; GitHub remains034c113/v0.6.0. Runtime1986
is unchanged. Isolated shell acceptance is checkpointed at226d2a6; it is not in main.

Latest follow-up: user confirmed **Coprocessor Not Installed** after the blocked
transfer; candidate never launched. Initial recovery status was not connected.
Keep acceptance paused until actual native state is clear. Exact trigger/cause
unknown; isolated report follow-up `31ccbf1` preserves this evidence. No new
transfer, build or hardware stress is justified by reconnecting alone.

Resumed-transfer update: original destination absent and partial retained. One
observer-closed retry was armed, with results in /tmp/stability060-1708/quiet-fetch-2007.log
and new target Macintosh SE:SE-Shell-AB-Quiet.sit.bin. Host connection closed;
checksum is pending, not a success claim. Observer is intentionally closed;
reopen after QUIET-FETCH-DONE, then collect log before expansion. Evidence`edae300`.

Latest overriding gate: observer-closed download verified successfully, but user
confirmed another Coprocessor Not Installed alert after native MacExtract started
expansion. No A/B app had launched. Stop physical work and preserve the dialog;
do not repeat extraction or integrate the shell candidate. e5c0dac preserves the
checksum, screenshots and user-reported fault. Resolve the native/tool crash gate
before the earlier physical plan below. No further investigation started here.

## Next-session top three tasks

1. **Resume the focused shell physical gate.** Inspect SE screen/download state
   before any input; final status was “SE not connected” during wget. No freeze is
   proven. Wake After Dark, verify installed1986/services off and actual full-file
   cksum138260992/1370624bytes before extraction. Use the preserved native A/B kit,
   restore known-good app afterwards. Sources ec4d91c/293432a; evidence9e5fed6;
   reconciled source7dcc61e; report/fixtures at isolated checkpoint226d2a6 in sibling
   Clarice-Everyday-SE-Acceptance. Run only13cases×3samples×2Cores plus correctness,
   both cancellation keys and bounded heap/OOM recovery. Record guest ticks and
   first/repeat ranges; never infer timings from remote capture/transfer time.
2. **Integrate and package only after physical acceptance.** Recheck actual main,
   select only the two shell changes (shell-env.inc/sh.inc), preserve newer work.
   Reuse the801-cell Snow evidence; run focused combined host and ordinary68000
   functional/cancel/heap checks, all50utility/import validation, terminal/HFS
   controls. Assign next build only after reading actual src/update/version.h
   history; produce coherent installer/updater/source/notices and checksums,
   preserve recovery. No push, canonical activation or release is authorised.
3. **Carry native reliability gate into that later build, when resumed.** Existing
   outputs/native-stability-060/REPORT.md contains safe shell/sort/vi results and
   helper-closed heap comparison. This campaign is parked by user instruction.
   When authorised, check comparable native headroom first, then short network/
   reconnect/cancel/long-session batches and heap/largest-block recovery. Reuse
   tests/remote-sessions and tests/telnet lifecycle fault evidence; no scheduler
   branch merge, hardware diagnosis or serial/config change to force acceptance.

Do not repeat the801cell campaign, full repository inventory, v0.6.0 release audit,
or broad renderer investigation. Do not merge qualified candidates without the
required physical gate. Preserve ignored private kits, unique source and all
experimental worktrees. Failed first archive was retained but never handed off;
v2passed independent extraction and is the only staged test download.

## Earlier project handover

**Start here.** Reconciled 30 November 2026. Documentation only: no product change,
merge, push, tag, release, updater activation, hardware operation or new experiment.
The resulting local documentation commit is reported in the completion message;
it is an unpublished child of the verified release main `034c113`.

## Read in this order

1. [Current state](CURRENT-STATE.md): identities, paths and immediate risks.
2. `../AGENTS.md` and `../references/engineering-direction-2026-11-10.md`:
   authoritative scope/performance/ownership principles. Old Task 2 stop markers
   do not erase subsequent authorised work, and history grants no new permission.
3. [Architecture](ARCHITECTURE.md): actual execution and resource ownership.
4. [Workstreams](WORKSTREAM-REGISTER.md): accepted mappings, excluded candidates,
   dirty worktrees and the completed-improvement chronology.
5. [Performance](PERFORMANCE.md), [testing](TESTING.md),
   [deployment/release](RELEASE-PROCESS.md), [prioritised roadmap](ROADMAP.md).

## Baseline, in two minutes

```sh
cd /Users/williamprestwich/Documents/ChatGPT/Clarice-Main-SelfUpdate-Merge
git status --short
git log -3 --oneline
git rev-parse main origin/main 'v0.6.0^{}'
git diff --name-only -- src scripts assets
git worktree list
```

At reconciliation local/remote release main and tag target were
`034c113af70537d780c341f22ce3c11adcbf26ee`. The documentation-only child is now
local main; GitHub and v0.6.0 remain at that release target. Product
`137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832`, build 2026111986, is unchanged.
The standard collection has 50 managed names/35 utility payloads; with Core the
repository has 51 entries/36 payloads. Runtime 1.11; partition 768 KiB.

The `Clarice` working directory named by the app is old branch `c99c622`.
Do not implement there just because it is the default cwd. Main's dirty
`outputs/namespace/build.log` is unrelated and must survive. Inspect every
source diff before editing; never reset/stash/clean another chat's work.

## Artifact trap

Main's ignored build/seal are intentionally **1985 recovery**, not source-main 1986.
Current accepted artifacts are in sibling worktrees `Clarice-Dev-1986` and
`Clarice-Release-060`. The latter's `work/release-0.6.0/assets` contains the exact
public release; `work/github-release-v0.6.0/public-verification.json` records the
unauthenticated downloads and hashes. These ignored host files are recovery and
reproduction dependencies, not redundant throwaways.

Never rebuild in a worktree holding the only accepted seal/recovery outputs.
`scripts/build.sh` moves its prior build and invalidates the current seal.
Use a fresh task worktree and validate its source/build binding. An old incremental
BusyBox entry-object cache misses `src/help-output.h`; prefer a clean build.

## What is already done

Renderer phases 1/2 and resize correction; command path/catalog/relocation reuse;
NetBSD sort; sed literal path; shell lifetimes/throughput; native mono fonts;
File Manager completion/listing; Telnet/auth/lifecycle; native install/update and
recovery all reached release 0.6.0. Named experimental scheduling, direct catalog,
less, TLS and larger serial packets did not. Do not repeat the old investigations
or merge entire branches to recover an already selected change.

The register links exact commits and reports. Historical 1979-stamped renderer/
loader probes are **not** the released 1979 Core. Compare resource hashes/product
commits, not a reused experimental build string.

## First recommended next task

Use [roadmap brief 1](ROADMAP.md#brief-1-native-stability-and-cleanup).
Establish reliable native connection/cleanup and crash evidence on the accepted
build before interpreting long-command stalls as a new renderer regression.
This is a recommendation, not permission to enable services/deploy software.
Keep serial off; preserve known-good Core, preferences/config and recovery packages.
No exhaustive benchmark campaign is required to answer a narrow native-lifecycle question.

The next four briefs cover cooperative scheduling, slow updates, editor keyboard
repeat, and File Manager outliers. Each has a concrete baseline, scope and gate.
The experimental scheduler is not a shortcut around the physical acceptance gate.

## Do not lose these distinctions

- Guest elapsed ticks, host endpoint latency and framebuffer/capture time are
  different. Snow's native API time is not measured SCSI seek time.
- Application free heap, largest contiguous block, system heap, command-owned
  allocations and stack headroom are different. `remaining=0` is not a whole-system
  leak proof. Compare warm repeated states and retain invocation ownership.
- TCP/Serial Manager may still own buffers after an error. Do not unload callback
  code or dispose native buffers until teardown actually succeeds.
- The supplementary remote shell serialises execution and swaps state; it is not
  an OS process, PTY or separate continuously runnable shell.
- Release publishing, a development-main push, staging, updater activation and
  physical installation are separate authorisations.
- Current public release is verified, but this docs commit is local only. No
  future permission should be inferred from the completed publication task.

## Evidence completeness and conflicts

[Snapshot](handover/state.json), [all branch/worktree records](handover/repository-inventory.json),
[main-line build history](handover/build-history.json), and [open-issue query](handover/open-issues.json)
were gathered read-only. No open GitHub issues were returned; the workstream
register is presently the meaningful backlog. Two visible local Clarice chats
were active at inspection; chat activity is not proof of uncommitted new source.
No messages or instructions were sent to other chats.

Physical installation/configuration is **last verified**, not re-interrogated here.
Actual AFP access was not repeated; the SMB-mounted AFP backing files match HTTP.
Historical System 6.0.8/0607, instability, large-directory timing and automation
readiness conflicts remain explicit. The later renderer headline values lack a
located matching raw small-update run; keep the older A/B and directly pinned
resize comparison separate until provenance is reconciled. Historical PORTABILITY and hardware
checklists are labelled as such; use these current documents for decisions.
