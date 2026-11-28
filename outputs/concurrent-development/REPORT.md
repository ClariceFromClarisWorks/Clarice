# Combined development acceptance — 2026111980

Product **691d1874b0e7eff95da43cd706cc079a06058e38**, local main. Shared
terminal baseline15f6d418/producta74171f completed before the two agents began.
Sort candidatecdce326 was independently reviewed and integrated as **6b921a5**;
its158 host cases and catalog/package checks passed before font candidate94f2c59
was integrated as **5a009bb**. Build1980 identifies the combined source.

## Accepted

- Genuine NetBSD sort replaces BusyBox sort, retaining documented options and
  explicit unsupported-operation errors. Argument ownership, key/global option
  ordering and long-record check mode corrected. Existing upstream spilling uses
  a32KiB ordinary threshold and1KiB initial merge/scratch records with elastic
  growth; no new input/record ceiling. No runtime API change;50managed commands.
- Native Monospaced/Proportional font categories and bitmap-size dropdown, using
  documented FOND/FONT/NFNT resources and existing fixed-cell rendering. Saved
  scaled sizes remain explicit choices; existing preferences format unchanged.

## Snow performance and costs

Matched agent runs: normal68000,System6.0.8,4MiB,unchanged768KiB application
partition,three repetitions. Guest elapsed seconds include loading and HFS I/O;
not physical-SE measurements or isolated CPU time.

| Sort input | Previous lexical | NetBSD lexical | Previous numeric | NetBSD numeric |
|---|---:|---:|---:|---:|
|1KiB|2.21|2.05|3.40|2.38|
|8KiB|9.66|3.71|19.55|4.21|
|16KiB|18.30|10.68|39.03|11.53|
|64KiB|allocation failure|37.81|allocation failure|43.55|

Sort CLX29,824→42,368B (+12,544), loaded image20,864→30,080B.
Small1KiB tracked peak13,516→45,255B;64KiB candidate~72–74KiB with no retained
allocations. The extra small-workload RAM is invocation-owned and accompanies
slightly lower measured elapsed time. No permanent cache/allocation.

Combined Core CODE1+2,279B,MacBinary+2,304B,data+48B,BSS+8B versus shared baseline.
The added state is menu handles/selections, not a bitmap. Partition remains768KiB.
Combined40typing samples total32ticks,worst1;12fastwrap transitions99ticks,worst9,
24repainted rows. Renderer unchanged; variation is not a claimed renderer speedup.
Dialog OK/Cancel62ticks versus accepted baseline55/52; zero layouts/saves/writes.
First enumeration/dialog increased native app heap usage488B and system usage8168B;
subsequent eight cycles stable. Resource Manager retained capacity was not proven
immediately purgeable. No font discovery at ordinary startup.

## Combined validation

- Fresh complete Retro68 build/seal and native installer build;50commands,
  unchanged runtime1.11. Ten packaging tests,24bundle corruption/truncation cases,
  60,000viewport comparisons, font sanitizer/failure tests and Preferences
  no-op/error tests pass after integration.
- Diagnostic305assertions/143pixel checks pass, including both themes, fixed and
  proportional cells, wrap/cursor, selection, clipped updates, editor restoration,
  cancellation, no-op/Cancel, geometry and failed-save paths.
- Exact normal Core validated all50sealed tools. Three repeated small sorts,
  64KiB lexical/numeric byte checks and order checks, sealed cat/tr pipeline pass.
  Combined64KiB acceptance times39.81/44.65s are single runs, not new matched medians.
  Six runtime reports showremaining=0; native system free heap84,760B unchanged;
  no sort spools remain. Normal Preferences and command/prompt recovery pass.
- Existing scaled Monaco11 pixel failures reproduce identically on the shared
  baseline and candidate. Not introduced or fixed here. Native9/12 recommended.
- HFS packaging roundtrip preserves all3application forks/Finder identities and
  all50tools. Independent StuffIt extraction verifies native applications,
  checksums and source companion;51catalog entries/36unique payloads verified.
  This is packaging roundtrip, not a new fresh-installer execution test.

## Deferred independently

BusyBox less is qualified in isolated commit **a06aa72355d5e0dfa14d994d834d7780f7df52dc**
on codex/userland-production-20261129. Normal keyboard, redirected/pipeline input,
18pixel checks, cancellation130, repeated cleanup passed. It is **not integrated**:
its runtime1.12/app_screen_read import is rejected by existing1.11 Core during
utility-first update (`repository-client.inc:136`, `command-install.inc:140`,
`module.inc:130`), before Core replacement. A compatible upgrade bridge requires
separate approval; no updater workaround or runtime change was introduced here.

## Prepared, not published

Local distribution: work/concurrent-development/distribution. Native System6 kit:
`native-kit/Clarice-1980-Installer.sit.bin` (1,539,072B). Matching source companion,
maintainer ZIP and immutable repository are alongside it. Existing updater USTAR
is work/distribution/Clarice-release.tar. Verification is in verification.json.
No HTTP/AFP activation, push, tag, release or physical access. All364recorded
unrelated files,579protected distribution/recovery assets and tags unchanged.

Physical acceptance remains: normal install/update on disposable/recoverable
hardware installation; sort correctness/cancellation/64KiB memory under actual
SE load; native font menu responsiveness, desired font collection, scrolling,
editor/prompt restoration and restart. System7/PowerBook fonts remain untested.
Stop here; no next task or updater bridge automatically authorised.
