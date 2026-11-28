# Monospaced font integration — development 2026111982

29 November 2026. Product **555ffd4**, accepted candidate **78859c4**, starting
main **c5482f6 / 2026111981**. Candidate is a direct child of starting main:
fast-forward integration preserves earlier Monaco fallback **8bf4248** without
replay or duplication. Only the build identifier changed afterward. Source diff
from 1981 is limited to App.r, app.c, font-preferences.inc and update/version.h.
No networking, Kermit, utility or TLS experiment was integrated. All 50 rebuilt
managed utility payloads are byte-identical to 1981; runtime1.11/imports unchanged.

Physical-SE acceptance was explicitly waived by the user. No physical Macintosh
was accessed. This task stops at verified local integration and versioned package
staging: no GitHub push, active updater-index switch, release or tag change.

## Included behavior

Category control removed. Installed families and plain bitmap strikes are
selected using bounded FOND/FONT/NFNT inventory, RealFont and equal positive
printable-character widths, independent of family names or misleading fixed-width
flags. Available sizes refresh with family changes. Valid saved preferences remain
valid; absent/proportional families fall back to Monaco9 where installed, and
unsupported Monaco11 resolves to native12. Empty inventories fail safely.
Existing6–24 point range, fixed-cell renderer, glyph optimisations, geometry and
safe Preferences saves are retained. No discovery enters input/scroll hot paths.

The actual Snow fixture contains Chicago/Geneva/Monaco. Candidate offers Monaco9
and12, excludes Chicago/Geneva/Monaco11. Courier/Times and actual third-party
fonts are absent. Third-party discovery, contradictory flags, per-strike width
changes, zero metrics and missing resources are covered by host fixtures.

## Combined acceptance

- Full existing coherent build, seal and package pipeline passes. All50 managed
  records validate against the production loader/imports, with35 distinct utility
  images plus the bundled updater checked during sealing. Guest appinstall checks
  all50 sealed command payloads successfully under the normal1982 Core.
- Combined host: actual font helpers under sanitizers, bounded FOND parsing,
  Preferences format/no-op/save failures, menu damage/no-op,60,000 terminal model
  comparisons,48 shell comparisons/3 cancellations, import/dispatch checks, both
  loader entries'92 fault cases and low-memory/receipt recovery pass.
- Fresh opt-in68000 Snow font/terminal suite: **305 checks, zero failures**.
  Includes pixel comparisons, cursor, wrapping, selection, editor restoration,
  resize, exposure and cancellation. Same Monaco9/12 rendering as the accepted
  candidate, in both themes. Ordinary1982 saved Geneva12 migrates to Monaco9,
  saves via real Preferences OK and survives Quit/relaunch. Other saved-font
  cases retain accepted78859c4 evidence; normal CODE differs only in build number.
- Normal Core validates all50 new packages; three repeated small sorts and64KiB
  lexical/numeric sorts match bytes, check mode and pipelines pass, six runtime
  readings show remaining=0, sort temporary files absent afterward. App free heap
  349820→349708, largest349712→349578; system free80760 at both ends.
- Three ordinary native scrolling/pixel checks each exercise21 bursts plus20
  views with zero pixel mismatches. Final check:144 scrollbar-stage comparisons,
  zero mismatches. These are complete operations, not host capture timings.

Guest: pinned Snow Mac Plus ROM/4MiB, normal68000/noFPU for ordinary tests; fixture
reports System0607. These are emulator results, not physical SE/System6.0.8 claims.

## Performance and memory

| Matched workload, guest ticks at60Hz | 1981 baseline | Integrated1982 |
|---|---:|---:|
| Native scroll/pixel full operations, three runs |2026 /1996 /1996|2028 /1997 /1997|
|40 diagnostic typing events, total /worst |29 /1|31 /1|
|12 fast wrapped-scroll transitions, total /worst |101 /9|101 /9|
| Fast-wrap pixels rasterised /moved |104544 /1149984|104544 /1149984|
| Warm Preferences dialog |62|62–63|

No material rendering regression established: native median differs by one tick
in about2000; the worst typing event and wrap work remain equal. Font discovery
cost stays outside these paths. Ordinary post-scroll heap/largest improves from
325330/324110 to325526/324294 bytes; remaining=0. Repeated diagnostic dialogs settle
at335020/331416 with system75064, stable across repeats. No new persistent owner
or buffer. Native Font Manager tables may populate during configuration.

Normal BSS **41464 B**, partition **768 KiB**, both unchanged. Core MacBinary
**448384→448256 B (−128)**, CODE1 **292314→292139 B (−175)**, resource fork
**448225→448034 B (−191)**. Compared with accepted candidate, integrated CODE is
the same length and differs at exactly one byte in the1981→1982 build-number
immediate; only CODE1 and CLUP resources differ. See build-identities.json.

## Package identities and staging

Core SHA-256: `a6e8e0bc545d6b8c2f3ae489c32b4cd538f0178c848156d55991524150861f24`.
Seal identity: `dafcb19de116e56a643874ce8c8df914f4ac8ca425a2cb3884977081f30fd424`.
Native kit SHA-256: `bf4627a58b9fb08ef3b3242599acdd00a6e061cddb83d8acea09a6c5bebe8580`.

Native HFS roundtrip preserves both forks and Finder identity for Clarice,
Install Clarice and Recover Clarice, plus Release and all50 tools. Independent
unar extraction of the finished sit.bin validates native forks/Finder metadata.
ZIP/source archive/USTAR/StuffIt manifests and payloads are cross-checked;28 notice
files and matching upstream/adaptation source remain included. No installer was
executed against a physical installation.

Staging locations (separate from the active updater index):

- HTTP: `http://192.168.1.112:8089/full/stage-1982/`
- AFP: `/Volumes/Private/Macintosh Exchange/Clarice/stage-1982/`
- Native System6 kit: [Clarice-1982-Installer.sit.bin](http://192.168.1.112:8089/full/stage-1982/Clarice-1982-Installer.sit.bin)
- Matching source: [Source-1982.tar.gz](http://192.168.1.112:8089/full/stage-1982/Source-1982.tar.gz)

Each staged manifest,51 repository entries,36 distinct payloads and all offline
archives are compared byte-for-byte across local/HTTP/AFP copies with HTTP readback.
The root active index remains1981. Previous development/recovery packages and
release tags are checked against preservation.json; existing unrelated dirty
namespace log is restored. Exact stage hashes are in staging.json; package checks
are in verification.json. The first AFP source copy failed checksum verification;
a fresh64KiB-chunk temporary copy was verified before and after replacement,
then the complete staged comparison was repeated (afp-source-retry.json). The
240MB source companion includes the required pinned Retro68 runtime source.
No published v0.5.0/v0.5.1 assets or tags are modified.

## Remaining limits

Real System7 and installed Courier/Times/third-party font checks remain outside
this fixture; printable ASCII is the metric classification range. The inherited
unqualified66-column scrollbench failure is documented in native-mono/REPORT.md;
it is excluded, while the focused native80-column acceptance passes. There is no
new physical acceptance requirement for this integration because it was waived.
Next step, only if separately requested: activate the staged development updater
or deploy to hardware. No additional renderer/utility development begins here.
