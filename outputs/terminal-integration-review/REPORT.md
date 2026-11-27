# Terminal integration review — 27 November 2026

**Ready for a separately authorised development integration. No blocking runtime
defect or source merge conflict found.** One documentation conflict has a prepared
resolution that preserves the newer local GPLv2 release-clearance notes verbatim.
This review does not merge into main, publish, deploy or reopen performance work.

## Target and candidate

The accepted local development tree is `Clarice-Main-SelfUpdate-Merge`, branch
`main`, at **0c61cd6f1164d7f2db4cc8c48d33c576552ff8c9**. Its only tracked local
changes are `outputs/CURRENT-STATE.md` and `outputs/namespace/build.log`; there are
no newer local runtime changes there. The Dev/Engineering chat's current userland
comparison remains a separate, unqualified study. Older worktrees and their
unpublished changes were inventoried and left in place, not imported wholesale.

The private candidate is **codex/terminal-integration-review-20261127**, in
`Clarice-Terminal-Integration-Review`. It starts at the accepted dev commit and
fast-forwards to **298e6132623377feff253ce27510df1fbbba63a2**, then adds this review
and the documentation reconciliation. Source, tests and scripts remain identical
to that accepted Phase 2 tip.

The required runtime sequence is:

| Commit | Role |
| --- | --- |
| `02fb74f` | Phase 1 clipped exposure, grow-box restoration, wrap/unwrap and activation work |
| `7e75b4e` | Phase 2 visible-row clearing, early staging rejection and existing 68000 row comparison |
| `ad1fb0f` | Medium-exposure repair using the existing stage and committed display model |

The intervening comparison/profiling and final harness/report commits are retained
as reproducible evidence. Six `src` files differ from dev; ordinary runtime changes
are in `app.c`, `direct-view.inc` and `prepared-scroll.inc`. The other source edits
are opt-in instrumentation/build switches. The normal compile has **no diagnostic
defines**. Historical TE32K implementation source/binaries remain external; no
TE32K implementation is incorporated into the runtime. Do not cherry-pick the
exposure fix alone: it depends on the preceding renderer changes.

## Findings and preservation

- **Runtime integration:** no competing source changes at the dev target. Reviewed
  clean versus pending update handling, damage row bounds, native clipping and
  holes, retained-model validity, selection/caret fallbacks, wrap scrolling,
  visible-row initialization and purgeable-buffer lifetimes. No new confirmed
  defect was found within this change review; this is not a whole-program audit.
- **Documentation conflict:** both branches insert status sections at the same
  location. The private candidate keeps all performance sections, the complete
  newer GPLv2 clearance section, and the shared baseline text. A plain three-way
  text merge still flags the common insertion point; use this prepared resolution
  during integration, not an automatic side-selection. [Merge evidence](documentation-merge.json).
- **Newer local work:** the clearance note is preserved verbatim; its original
  report/evidence stays in the development worktree. The unrelated modified build
  log is not imported or overwritten. Main's HEAD, tracked status and both modified
  file hashes are unchanged. [Before](preservation-before.json) ·
  [After](preservation-after.json).
- **Scope:** no main checkout/reset/stash, remote fetch/push, release/package
  publication, physical Macintosh access or changes to the active userland study.
  Existing untracked files and release assets were not modified.

## Checks performed for this review

A fresh ordinary 68000 build passed with the pinned Retro68 image
`ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c`,
`-Os -m68000 -Wall -Wextra -Werror`, and the unchanged 1979 updater resources.
The updater itself was not rebuilt. [Build log](build.txt).

**Every resource and every byte after the MacBinary wrapper header matches the
accepted, Snow-tested ordinary application.** The six differing header bytes are
creation/modification timestamps and their CRC, not application data or code.
Recorded acceptance source hashes also match. [Binary comparison](binary-equivalence.json) ·
[Source/build checks](integration-checks.json).

All ten focused host suites passed: 30,000 before/after model comparisons and
unused-row canaries; 8,505 geometry cases; selection/update correctness; viewport;
selection; 11,844 wrap transitions; input layout; pending-output clipboard behavior;
100,000 cursor-compositor updates; and 160 glyph-path plus 300 complete editor
renderer comparisons. Address/undefined-behavior checks are enabled by the suites
that support them. [Host results](host.txt).

**Snow was not rerun for this review.** Unchanged source and identical ordinary
application bytes justify reusing the completed acceptance: 450 focused exposure
pixel checks, 466 broader pixel checks, 752 event assertions, and ordinary single
Finder/MultiFinder cancellation, command recovery, Finder restoration and memory
checks. The diagnostic builds and their timing boundaries remain identified in
the original evidence. [Exposure acceptance](../terminal-exposure/REPORT.md) ·
[Phase 2 acceptance](../terminal-phase2/REPORT.md) ·
[Phase 1 acceptance](../terminal-responsiveness/REPORT.md).

## Measured costs and remaining limits

| Ordinary application | Current dev baseline | Review candidate | Change |
| --- | ---: | ---: | ---: |
| Stored CODE 1 | 287,695 B | 288,400 B | +705 B |
| Resource fork | 443,610 B | 444,315 B | +705 B |
| MacBinary | 443,776 B | 444,544 B | +768 B |
| BSS | 41,452 B | 41,452 B | 0 |
| Minimum/preferred partition | 768 KiB | 768 KiB | 0 |

The +705 CODE bytes comprise Phase 1 +338, Phase 2 +67 and the exposure follow-up
+300. Existing bitmap/viewport buffers are retained. Phase 1 added 40 temporary
row flags; the exposure follow-up changes its ordinary paint stack frame by
+4 bytes relative to Phase 2. No extra heap cache is required. The user's allowance
for more working RAM is retained, but this review introduces no memory experiment.

Previously measured matched Snow results: the exposure follow-up reduces twelve
quarter-window repairs from **252 to 83 guest ticks**, worst repair **22 to 7**.
Phase 2 improves edit-pair batches **438 to 386** and line-scroll batches **134 to
124**; the final exposure candidate retains those gains. Pages, dense redraw and
batched output keep their accepted behavior. Small overlapping variations remain
in the reports, including resize worst-case 47 to 48 ticks in the matched display
suite; the event suite's worst measured operation remains resize/persistence at
82 ticks. These are existing emulator measurements, not new hardware timings or
host capture latency.

No first-command speed improvement is claimed. System 7 and the physical 8 MHz SE
have not been qualified for this candidate. Physical testing remains deferred by
the user's instruction. No new runtime failure was found in this review.

## Exact private build and integration path

Private artifact: `work/integration-review-normal/Clarice.bin`, embedded build
**2026111979** (unchanged investigation identity; not a newly released package).

- MacBinary SHA-256: `cc5a36c72aaed3e6ccbc69c29fd264efccac4352083c33ba940ac63f5b64d292`.
- Resource-fork SHA-256: `2b62372ca3feef169f80ca72610c0496b872caf4ad7d98b775c6af04f34232b8`.
- CODE 1 SHA-256: `56a9e21f546263d500f6cb71d1b76befba704773cfd3da969efde76f333f8dd7`.

Recommended next step, only when separately authorised: recheck the development
HEAD and local changes, then integrate the reviewed branch with its prepared
status-document resolution. Preserve the local build log and all unrelated work.
Main currently has uncommitted status edits, so a blind fast-forward command will
not suffice; checkpoint those edits and verify the preserved section when
resolving the document. Do not duplicate the section by blindly reapplying it.
If runtime changes land before integration, review that new delta and rerun only
affected acceptance. Release preparation and physical deployment remain separate.

Stop after this integration review.
