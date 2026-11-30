# Coherent shell-performance development build2026111987

**Qualified locally and packaged. Physical gate explicitly waived by the user; manual retrospective SE testing is pending.** No physical performance pass or hardware diagnosis is asserted.

## Identities and scope

- Starting local main:3511f4d00a54eecc3d215dde56df44d00ad43948; published/source baseline product137a1ff/build1986.
- Original implementation:ec4d91c and293432a, evidence9e5fed6. Selected as84b3b79 and5f3d6c1.
- Product/build commit:**9dbfc47b1545e784f97fc892e3c3e3b179622f17**, generation**2026111987**.
- Source changes:equal-length variable allocation reuse, direct literal assignment copy, and build identifier only. No networking, scheduler, HFS reader, serial/Kermit/TLS or other experiment integrated.
- Core SHA256:076d08c0ccc925989fcf1b2244e324392e2e7c7724c57db372faa0707feb2147. Binary seal:3adfe23dc894d67bf382a24328f421cf5084413a1364cec8a85237b588f954ad.
- Main integration is a normal local fast-forward after all gates below; final documentation tip is reported at completion. GitHub main and v0.6.0 remain034c113.

## Focused matched ordinary68000Snow results

System6 Plus/4MiB fixture, normal builds, same tools/geometry/cases, three repetitions. Full script open/parse/execute/cleanup; redirected output. These are guest ticks, not measured stock8MHzSE times. No host capture latency is used.

| Workload | Baseline raw ticks | Final raw ticks | Median before→after | Reduction |
| --- | --- | --- | --- | --- |
|equal-50|[326, 295, 294]|[290, 277, 276]|295→277|6.1%|
|different-50|[301, 299, 300]|[290, 290, 290]|300→290|3.3%|
|builtin-50|[92, 92, 93]|[74, 74, 74]|92→74|19.6%|
|expand-50|[134, 134, 134]|[118, 119, 119]|134→119|11.2%|
|external-5|[186, 186, 186]|[186, 186, 187]|186→186|0.0%|

These30cells are a narrow post-integration check. Unrolled assignment scripts differ from the earlier repeated-loop fixture; do not substitute their percentages for the original52.4% assignment-loop /21.9% builtin-loop study. The earlier801cells remain reusable: CODE1 is byte-identical to its qualified candidate except the sole build constant. External launch control is unchanged; no material regression is demonstrated here.

## Correctness and memory

- Host shell48cases/3cancel, reuse/alias/export/ordering, literal/scoped comparisons, POSIX, elastic allocation faults and compound/scope recovery pass under sanitizers. Loader/import203normal and205profile bindings, selected-path failures, terminal/font, stream and fork/recovery tests pass.
- NormalSnow checks all50managed names against the production loader, exact literal/regex/pipeline/HFS output, data/resource/finder preservation, natural exhaustion status2, both configured control-cancel and Command-period status130 with prompt recovery and runtime remaining0.
- Both normal builds pass native and cached pixel checks:23bursts+20views each,0pixel mismatches;150scrollbar staging checks each,0mismatches. Monaco9Preferences remain valid. These do not establish physical input latency or peer fairness.
- Three warmed baseline heap readings357874/357872/357874, largest337816 each; final357632/357626/357626, largest337606 each. Final variation6bytes, no progressive loss. The210-byte largest-block reduction is consistent with code/layout overhead; no new persistent buffer.
- Actual BSS41464 unchanged, min/preferred SIZE786432bytes unchanged. CODE1 293493→293663(+170); resource449388→449558; padded MacBinary449536→449792. Additional register saving/stack caveat remains as in original report, not a universal stack-bound proof.
- All50utilities remain byte-identical to accepted1986. No CLX ABI change; runtime1.11 remains.

## Installer/updater/source acceptance

- Clean pinned68000 build, source/input/payload seal and all actual CLX imports verified. No stale incremental BusyBox entry cache reused.
- Native HFS roundtrip verifies Core/Install/Recover APPL identities and both forks, Release and50utility bytes.
- Disposable Snow native upgrade starts from independently verified1986, uses private mounted repository, completes updater/helper/relaunch, then verifies1987Core forks,50tools, latest complete catalogue records, retained journal history, post-check0, shell output and command ownership0.
- Independent ZIP/USTAR/source manifest and unar native archive validation pass;1396source files and complete pinned BusyBox/Retro68/Multiversal source/notices retained. Existing notices/project attribution convention unchanged.
- Fresh-worktree harness prerequisites and an uppercase keyboard-path typo were corrected. The initial incomplete run is excluded. A pixel-check string expectation was corrected to the actual “staging/reference” report field, then the retained completed run was fully verified without another benchmark. No product guard was weakened.
- Packaging uses numeric0.6.0 plus monotonic build1987 and internal-development wording; this creates no new public release.

## Staging and artifacts

Versioned HTTP stage:http://192.168.1.112:8089/full/stage-1987/. All45files downloaded/read back and hashed. An exact offline AFP mirror is retained at/Users/williamprestwich/Documents/ChatGPT/Clarice-Dev-1987/work/development-1987/afp-staging. **Live AFP staging is pending**, because the share is unavailable; no authentication/configuration change was attempted in this integration pass.

| Artifact | Bytes | SHA256 |
| --- | ---: | --- |
|Clarice-1987-Installer.sit.bin|1545088|c91c0b97ffb3c92ad6eff310b82da09c728dfd7f9003093bb01c824d0b7f6980|
|Clarice-1987-Installer.zip|1138942|63eac27b51f3f8d32ccc2889aaff13b56285514e478bdcf79c468254db026f86|
|Clarice-1987.tar|1679360|0c6805f93e48173a6364949c93b3e179de42d477e79738ba176c9387a376fb64|
|Source-1987.tar.gz|240354337|0d2831a65fc352babec14df9b9192cbf7738c9a65c37d437459d1141bdac73d2|

Full manifest/checksums:work/development-1987/distribution/Manifest-1987.json and SHA256SUMS-1987.txt; full verifier outputs are tracked alongside this report. Source package and seal bind exact product9dbfc47. All package/recovery owners and prior versions remain; main’s old ignored1985build/seal are deliberately untouched.

## Physical status and stop

Two native “Coprocessor Not Installed” alerts preceded candidate launch (download and later MacExtract). Observer-closed download subsequently passed checksum and restored identical system heap. No new physical A/B timings were obtained. MiniPerformer/FPU/PRAM explanation remains unconfirmed. User explicitly waived the remaining gate for integration and will test retrospectively; this is not a measured hardware pass.

Installed physical Core remains1986; no updater or installer was run there. Partial extraction/test media are preserved, not re-executed. Serial stays off. Canonical HTTP/AFP activation remains1986 (active index SHA77aa3d7018834f771f0fcd5f127f1c2e4dd4fc7fafccf6065d07b12706cfdacc); no GitHub push, tag or release. Ready for a separately authorised development-main push under the recorded physical waiver. Stop after local integration/packaging; no further feature development.
