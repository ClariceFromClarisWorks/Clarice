# Clarice prioritised roadmap

30 November 2026. This replaces obsolete phase-order status with a current proposed
backlog. **No implementation is authorised by this document.** Original long-term
native-worker/single-Finder direction remains in the revised engineering brief.
[Register](WORKSTREAM-REGISTER.md) owns branch status; [performance](PERFORMANCE.md)
owns measured claims. Preserve accepted renderer/CLX/shell gains and 768 KiB.

## Priorities and dependencies

| Priority / item | Impact, complexity/memory and dependency | Exit gate |
| --- | --- | --- |
|P0 Native instability/cleanup evidence | Historical freezes/traps, driver ownership and tight system heap; medium scope, high hardware risk; accepted 1986 baseline first | Exact action/build/fault evidence, safe teardown/reconnect/stop, no unowned callback memory; physical gate |
|P0 Performance provenance reconciliation | Later renderer headline lacks located matching raw run; low source risk, documentation/evidence only | Tie each value to exact executable/fixture/repetitions or explicitly retract/qualify unsupported claim; no new benchmark by default |
|P0 Stack/low-memory boundaries when changing nesting | Existing extreme multi-file AND chains/recursive depth, inherited finite stack; medium risk, no blanket limit removal | Normal and sampled-guard cases recover, ownership 0, errors/receipts safe; no universal bound claimed |
|P1 MultiFinder cooperation/activity | High daily impact; use 173bbe5 research, medium/high timing risk, no resident buffer requirement | Native peer progress/typing/cancel/Finder plus throughput controls; physical before integration |
|P1 Update/relaunch/recovery latency | Minutes on SE, high usability impact; medium complexity/data-safety risk | Whole invocation and native phases improve, forks/authenticity policy/recovery unchanged |
|P1 Keyboard repeat/vi changed-row/status work | Frequent editing lag; medium implementation risk, no new permanent buffer by default | Real physical sustained keys/queued edits exact; preserve page/redraw/selection/save |
|P1 Live File Manager latency | Large directories/late Tab probes; medium complexity, 0 persistent name-cache goal | Matched small/large/worst-call/cancel results; Finder changes/volume identity preserved |
|P2 Command-Backspace word deletion | Small familiar-shell usability gap; low complexity/memory | Match chosen native modifier semantics, quoted/space/boundary/repeat tests; editor unchanged |
|P2 Telnetd remote-shell usability | Completion/terminal-size/paste/session limitations; bounded improvements need explicit semantics | Real client negotiation/edit/status/cancel tests; no false PTY/job-control claim |
|P2 less upgrade bridge | Qualified a06aa72 needs 1.12/app_screen_read, old 1.11 tools-first updater rejects it | Supported old-Core transition/rollback before adding 51st managed tool |
|P2 Remaining utility work | Reuse 1981 study; cut/per-record/awk/grep and standard operations only after rebaseline | Exact outputs/options/statuses, measured full operation, no unjustified upstream rewrite |
|P2 Reproduction/tool cache hygiene | help-output.h incremental-cache hole, ignored Snow/frontend/source pins | Clean build/source provenance and documented small tooling correction when authorised |
|P2 Repository retirement planning |51 worktrees, many dirty/sole artifact owners; low runtime risk, high evidence-loss risk | Owner/source/artifact/recovery audit; separate deletion authorisation, no cleanup now |
|P3 Guarded direct HFS reader | Large Snow gains but raw-device coherence/invalidation/foreign-volume safety; ~27 KiB code+scratch/array | Qualified fallback, corruption/coherence and physical gate with explicit low-level scope |
|P3 Serial/1 KiB Kermit/inter-Mac | Paused after freezes; TTL lacks RTS/CTS; hardware/driver gate | Proper cable/OS baseline, paced exact bytes/cancel/teardown before throughput claims |
|P3 Kermit over Telnet | Existing hooks/Snow tests; no qualified full production workflow | Mode negotiation, CR/IAC/binary integrity, recovery and native clients; serial remains separate |
|P3 BlueSCSI TLS offload | Proposal only; no identified accepted candidate; hardware/protocol/trust dependency | Research existing interfaces first; proper TLS verification/entropy, no fake security |
|P3 Optional CPU limiter | Proposal only; fairness not equal CPU percentage | Demonstrated need after scheduler profiling; native mechanism, explicit throughput cost |
|P3 Workers/live pipes/SDK/SSH/SFTP | Architectural goals, not current implementation; invocation/stream/ABI and security dependencies | Independently buildable real ports, truthful capabilities and separate reviewed design |

Nano's genuine functional port is retained; ≤3 s submission→responsive empty/8 KiB
physical target remains unmet, first/repeat separate. GPLv3 nano with GPLv2-only
in-process Core needs a resolved distribution/integration decision. Do not quietly
ship it because sources/old working binaries exist. System 7/PB180 compatibility
claims need their own matrix; PB 1807.1/OpenTransport ping crash is unresolved and
not evidence of a working native stack path.

## Top five scoped task briefs

Each starts from the **then-current authoritative main**, using release 034c113 /
product 137a1ff /build 1986 as the unchanged reference. Inspect newer work first.
The five briefs below are recommended implementation tasks; the P0 provenance
reconciliation is a small evidence prerequisite whenever quoting headline gains.

### Brief 1: Native stability and cleanup

**Objective:** identify reproducible driver/session/control failure conditions on
accepted 1986 without a new renderer campaign. References: c1da829, 33ef74f;
`outputs/telnet-lifecycle/REPORT.md`, `outputs/physical-1986/REPORT.md`,
`src/commands/remote/telnetd.c:release_driver`, `src/service.inc:cli_service_stop_slot`,
`src/commands/serial-cleanup.h`, `tests/remote-sessions/service-host.c`.

Keep serial off, known-good build/settings/recovery intact. Separate host peer,
SEControl, OS UI and Telnet service state; record system free/largest as well as
app/owned memory. Review existing failed-abort/release mocks before adding code.
Do not dispose callback buffers/images on error or label a TCP handshake as shell
readiness. Investigate OS/stack/hardware as hypotheses; no firmware/PSU change.

**Acceptance:** focused host native-ownership/faults, normal 68000 Snow, targeted
physical logout/abrupt reconnect, wrong-peer/auth, cancellation 130/recovery and
stop cycles. All expected output survives, no extra shell, no progressive comparable
heap loss, no new trap. If freeze/trap, preserve exact last action/dialog and stop
the affected trial. Report any unresolved physical gate; no automatic release.

### Brief 2: MultiFinder fairness without losing shell throughput

**Objective:** reduce long busy-command and peer gaps, not introduce a process
scheduler. References: isolated 173bbe5 and 7069760, `Clarice-Cooperation` reports
cooperation-separated/cooperation-nesting, current app_yield/sh_source/utility polls.
Shell 5f6d6de is already integrated as 796e3b2: do not merge the whole old branch.

Use the existing independent peer timestamp harness and normal exact verify script.
Trace input→dispatch, parse, synchronous native calls and peer progress; compare
foreground/background with identical utilities/fixtures. EventAvail gave an
opportunity but did not prove a 3–6 tick bound. Never count repeated same-tick peer
returns as context switches or infer a hidden MultiFinder timer. Keep idle wait,
single Finder, cancellation and release-state ownership.

**Acceptance:** three normal matched runs, medians/ranges/worst peer/input gaps,
first activity latency, outputs/statuses/owned 0, normal stack limits/low-memory,
vi/Finder/key repeat and private-LAN client checks. Preserve 13587-tick qualified
shell verify within justified variation; reject material throughput regression.
Actual SE peer/control/Finder acceptance is required before integration. No
unsupported system-state tricks, worker redesign or new permanent cache.

### Brief 3: Update/recovery/finish performance

**Objective:** explain/reduce the physical multi-minute fixed cost, with existing
transactions and corresponding-source/integrity policy intact. References:
28f187f (already accepted redundant hashing reduction), products 137a1ff/f571f7c,
physical 1986 update evidence, repository-client/repository-recovery/verify/helper.

Instrument whole command, snapshot enumeration/fork reads, verification, native
staging, helper launch and --finish separately. Use bounded diagnostics then normal
matched builds. Do not relabel 33942 ticks as snapshot-only time; staging 2949 and
verification 1519 were separately printed. Compare no-op/update/retry/finish from
v0.5.1/current dev, including preserved user metadata and larger managed collections.

**Acceptance:** existing installer/recovery failure/retry matrices and normal Snow
upgrade/helper/relaunch/finish; exact Core+50 utilities/catalog; both forks/Finder/
user files and prior generation survive. Cancel 130/retry, no false-ready prompt or
lost typeahead, ownership/heap stable. Native timing acceptance required for any
hardware claim. Integrity/authentication changes need explicit review, not a speed exemption.

### Brief 4: Physical keyboard repeat and vi response

**Objective:** make sustained ordinary keys/cursor movement responsive without
weakening correct queued edits/status or large redraw performance. References:
ce53aa7 (Core response), c23d913 (vi refresh), 2ad0967 (glyph reuse), d44e891 standard
vi, renderer 2c2bcad; editor-response/vi-response reports and app.handle/key,
editor-screen.inc and BusyBox read_key/refresh.

First reproduce real hardware repeat versus paced/synthetic input with fixed OS
repeat settings and 8 KiB 128-line fixture. Trace event delivery, queue, read_key,
command/status, output and paint separately. Existing 83–85 ms vertical Snow result
is diagnostic, not current physical acceptance. Do not optimise away status,
skip changed text or replace upstream vi. Keep Command-Backspace a separate small
shell task unless explicitly added to this scope.

**Acceptance:** sustained arrows/hjkl/insert/delete, count prefixes/ESC, edits then
motions, wrap/page/horizontal scroll, selection/clipboard, exposure/Finder/resize,
save/cancel/recovery and exact fixture bytes. Compare forced-redraw pixels, normal
page/dense/batched controls, ownership/heap/code size. Physical input-loss/latency
checks required; synthetic frame capture alone does not qualify repeat.

### Brief 5: Bounded File Manager latency

**Objective:** reduce accepted live HFS late-match/listing latency while bounding
input/cancel gaps; no direct reader adoption. References: f03ab87/4577a82 selected
as 77050ea/146d5c6, product 2660256, hfs-reconciliation 1985/report, catalog-prefix.h,
completion.inc/listing.inc/namespace.inc and tests/completion.

Use 10/100/1000 entry fixtures, early/late/absent/broad prefixes, long names and real
Finder rename/visibility. Measure whole first/second Tab, first row, full operation
and worst synchronous PBGetCatInfo call. Current 24-rank skips can hit~109 ticks;
no persistent cached listing may be trusted solely from modification counters.
Do not use d97b093 or change System RAM Cache automatically.

**Acceptance:** actual volume/parent identity, ambiguous/foreign/System 7 fallback,
encoded slash/percent/dot/space names, hidden entries, bounds, low-memory, cancellation
without lost buffered output, live visibility, statuses and remaining 0. Normal
matched Snow plus targeted SE File Manager timing before claiming improvement;
retain plain/long ls controls and disclose variation. Preserve HFS forks/metadata
and 768 KiB; reject large-list gains that make small ordinary paths worse.

## Standard workflow and automation

1. Verify main/build/release/dirty work and accepted overlaps.
2. Authorised isolated implementation; research proportionate established native/
   upstream methods, profile before changing a hotspot.
3. Focused host correctness/fault tests and ordinary 68000 Snow.
4. Matched complete-operation benchmarks and resource/ABI checks.
5. Targeted hardware gate where material; preserve crash evidence/known-good build.
6. Integrate accepted changes sequentially, preserve newer unrelated work.
7. Combined acceptance and coherent build only when runtime bytes change.
8. Verify installer/updater/source/licences/checksums/recovery; stage if authorised.
9. Push development main, activate updater or release only under each task's policy.
10. One concise completion report: exact identities, results, gates and next action.

Automate manifest/source binding, all 50 imports, stopped-image checks, fresh-label
creation, snapshot metadata/hashes and output comparisons using existing tools.
Keep a small state/receipt file per campaign, not another framework/archive. Do not
retry through a failed safety/performance gate or ask repeatedly for routine steps
already authorised. Do not turn this roadmap into an automatic background campaign.
