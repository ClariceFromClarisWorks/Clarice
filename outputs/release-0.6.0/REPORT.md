# Clarice 0.6.0 release qualification

30 November 2026. Starting authoritative main was
**e1b4ea904a35bf49de32bfe3964f7647a86c21e7**; GitHub main was
**3ec781d1e6eea7c86a153350ab07c7939957768e**. Accepted product is
**137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832**, build **2026111986**.
The release changes documentation, notices and host test/package tooling only.
No product source, runtime binary, application partition or canonical updater
payload is changed. The final release commit is the annotated v0.6.0 target;
Package.json separately records the exact binary product commit.

## Source and scope

Actual ancestry and source were checked, not inferred from prior summaries.
The release source inputs src/scripts/assets match product137a1ff exactly.
The original dirty main outputs/namespace/build.log is excluded and fingerprinted.
The dedicated release worktree is clean apart from this task's explicit changes.
All unrelated worktrees, prototypes and recovery distributions are retained.

| Workstream | Accepted included source |
| --- | --- |
| Terminal | 02fb74f, 7e75b4e, ad1fb0f, ce478aa, 82bace4, c97d6f3, 0f6e2b7 and corrected resize2c2bcad; integrateda74171f |
| CLX | 2a5240a,107c9f2,4120011; integrated04ba1b6 |
| Shell | qualified5f6d6de selected as796e3b2, including ownership/stack acceptance |
| Sort | NetBSD6b921a5, bounded elastic/spilling large-input implementation |
| Sed | ef562ef integrated846c867, conservative literal eligibility and regex fallback |
| HFS | f03ab87/4577a82 reconciled in2660256 (native File Manager only) |
| Fonts | 5a009bb,8bf4248,78859c4, valid-preference preservation and native mono strikes |
| Networking/authentication | 1228965,cbf7659,b712244 integrated33ef74f; lifecycle/cancelc1da829 |

Direct catalogd97b093, scheduler173bbe5 and lessa06aa72 are not ancestors.
No new Kermit-over-Telnet, TLS or other experimental branch is imported. The
already accepted serial/E-Kermit commands and older wire hooks are retained;
this is not a new Kermit interoperability qualification. Telnetd is an optional
sidecar, not one of the50 managed commands or a newly enabled Core service.

## Revalidated binary and hardware identity

Seal **e3e6626f446ed7faf07f6c2f922a4d3d692d6dc6fcdbd4ed331f50da7420b301**;
Core449536B/SHA256 **11f95256fee8421246181d74c0d301241fb69170bac47b368da060f12f7414a7**.
Recomputed every sealed utility's POSIX checksum against the raw physical-SE
checks-report: all50 match. Installed SE build1986, exact installer hash,
Core resource length449388, update completion and preserved backups are recorded
in [physical evidence](../physical-1986/REPORT.md). Serial was off. No physical
installation or benchmark was repeated for this packaging-only release.

The focused hardware results retain their limits:27reconnects without retry,
zero native scroll-pixel mismatches and command ownership0; slow updates, variable
large-directory timing and automation readiness remain. They are not relabelled
unqualified performance equivalence or manual-keyboard endurance.

## Fresh host and ordinary68000 Snow acceptance

All16 final host suites pass: network/Telnet/VT/session mocks, shell48+3cancel,
imports203normal/205profile, release/collection/journal, installer/uninstall,
recovery failure/retry, repository, authentication vectors, actual font helpers,
terminal model, Preferences/menu no-op, command selection, both loader entries
with fault/pressure/receipt checks, and stream safety. Sanitizers are used by the
existing suites. Results and complete logs are in this directory.

A stale dispatch harness omitted the current program_kind_at helper; its source
extraction was corrected and the test passed. A missing fresh-worktree output
directory was created for the menu test. Neither changes production code.
Initial failing results and subsequent successful results remain in host.json.

Fresh combined normal/System6Snow: all50 image/import checks;64KiB NetBSD sort
three exact-output runs; literal/regex sed; quoting/functions, pipelines, appends,
live HFS rename/glob, false1/invalid-option2, retained command allocations0.
12logout+12abrupt reconnects/no retry, auth negatives/cooldown/recovery, outbound
cancel130/no false warning, close0/refusal1, stop0. Native scroll24bursts+20views
has0pixel mismatches and153scrollbar checks have0reference mismatches.
Font/selection/wrapping/Finder/geometry acceptance from the identical accepted
runtime is retained, including the305-check font/terminal integration fixture;
fresh host font/model checks and native scroll run cover this release's unchanged
code. No additional renderer performance claim is made.

Actual v0.5.1 (1979) published Core bytes were compared with the stopped fixture
before boot. Native self-update to1986, helper replacement/relaunch and finish
passed; Core forks/Finder identity and50 tools match the seal, append-only journal
history remains, output/status checks and command ownership0 pass. Current1986
self-update/check is a safe no-op with identical bytes, journal and ownership0.
Three discarded launch attempts selected historical saved applications/folders
because of inherited Finder coordinates; the verified run used the name-sorted
root's actual Clarice row. They are harness failures, not accepted upgrade runs.

The native installer UI separately upgraded an actual1979 installation to1986
and opened Core. All50 binaries, meaningful Core forks/type/creator, profile and
a user sentinel's data/resource forks/Finder identity pass readback. Native app-only
Uninstall removed only Core: all50 tools, catalog, profile, recovery inventory and
sentinel remain byte-identical. Full Data removal is covered by the existing host
sanitizer/fault suite (55uninstall boundaries), not newly executed in the guest.

## Packaging, memory and distributions

Verified ZIP member hashes,52-member update USTAR, source1372files and29notices.
Independent unar extraction of StuffIt/MacBinary matches all three applications'
data/resource forks and Finder identities, Release, utilities and notices.
NetBSD notices and fastpbkdf2's complete CC0 dedication are supplied explicitly.
The matching source includes pinned BusyBox and complete Retro68/Multiversal
archives. It retains the existing comments-only BusyBox preparer overlay and
adds the corrected host/release test harnesses; no compiled input is changed.
Source SHA256 **7c51afaf149f7c19feb0c62203023001cf3202e410fd805fd021b6021cc2bae4**.

Core CODE1293493B/BSS41464; partition min/preferred786432B. Release-time runtime
code/memory delta is0. Relative to released0.5.1: MacBinary+5760B, resource+5778B,
CODE1+5798B; partition unchanged. The accepted Telnetd sidecar is44284B,
loaded31880B, with the previously measured additional20692B native system buffer
while connected; its lifecycle returns that storage on stop. No new resident
cache, service or buffer is added for this release.

HTTP/AFP active index SHA256
**77aa3d7018834f771f0fcd5f127f1c2e4dd4fc7fafccf6065d07b12706cfdacc**;
all51entries/36payloads read back identically through actual HTTP and AFP paths.
Canonical distributions stay on1986 and are not rewritten for GitHub packaging.
Previous release tag targets, public release asset identities and recovery files
are recorded for preservation rechecking. Complete asset sizes and SHA256 values
are in [assets.json](assets.json) and the published SHA256SUMS.txt.

## Publication and limitations

Authorised destination:
https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.0 .
Normal fast-forward main push and annotated v0.6.0 tag only; no history rewrite,
old tag/release mutation, canonical updater reactivation or hardware deployment.
A draft is uploaded and checked before becoming public. Public download checks
must match every locally verified asset and its GitHub SHA256 digest.

Release notes retain MultiFinder cooperation, minutes-long updates, un-attributed
large-directory timing, SEControl readiness, unencrypted Telnet/32-round password
tradeoff, missing PTY/job control, serial/Kermit development and historical physical
instability limitations. System7/later-machine hardware acceptance remains deferred.
No additional feature development is started.
