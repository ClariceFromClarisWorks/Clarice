# Clarice current state

Verified **30 November 2026, Australia/Adelaide**. Start with [HANDOVER](HANDOVER.md).
This is the operational snapshot, not an implementation authorisation.
[Recorded observations](handover/state.json) distinguish live checks from retained
physical evidence. The documentation-only local commit is a child of the release
baseline below; obtain its own identity with `git rev-parse main`.

## Identities and publication state

| State | Verified identity |
| --- | --- |
| Main at reconciliation / GitHub main | `034c113af70537d780c341f22ce3c11adcbf26ee` |
| Accepted product / coherent build | `137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832` / **2026111986** |
| Public release | [v0.6.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.0), published, not draft/prerelease |
| Annotated tag object | `537771ccb1660f6dda8e45a0557659c4afac43a4` |
| Tag target | `034c113af70537d780c341f22ce3c11adcbf26ee` |
| Active HTTP/AFP updater | **2026111986**, 51 entries / 36 distinct payloads |
| Physical SE | **1986 banner rechecked**, [native stability gate](native-stability-060/REPORT.md); earlier [full acceptance](physical-1986/REPORT.md) remains the checksum reference |
| SE final recorded state | Optional `/bin/telnetd` installed; Telnet/serial **off**; original Preferences restored; original absent Telnet configuration restored |

The public API and checksum asset were checked again. Publication time is
`2026-11-29T16:04:33Z` (30 November locally). All nine public assets were downloaded
and SHA-256 verified during release acceptance. This handover changes no release,
updater generation or physical installation. The local documentation commit is
not pushed; remote main and v0.6.0 remain at the release target above.

## Working directories and accepted artifacts

Authoritative main:
`/Users/williamprestwich/Documents/ChatGPT/Clarice-Main-SelfUpdate-Merge`.
The default `Clarice` directory is old branch `c99c622`, **not main**.

- `../Clarice-Dev-1986/work/release/sealed.json`: accepted 1986 development seal.
- `../Clarice-Release-060/work/release/sealed.json`: identical 1986 seal;
  its `work/release-0.6.0/assets` contains the final public packages.
- Main's **`work/build` and `work/release/sealed.json` remain 1985 recovery**.
  A newer checkout does not update those artifacts. Do not package them as 1986.
- Main's pre-existing tracked modification is `outputs/namespace/build.log`, SHA256
  `d0d6fb7efe682c5c51fc796a462f6c071692d3bcb64143d511541e329539b50d`.
  Preserve it and untracked evidence. The release worktree was clean.

Binary seal: `e3e6626f446ed7faf07f6c2f922a4d3d692d6dc6fcdbd4ed331f50da7420b301`.
Core SHA256: `11f95256fee8421246181d74c0d301241fb69170bac47b368da060f12f7414a7`.
Core 449536 B; resource 449388 B; CODE1 293493 B; BSS 41464 B; minimum/preferred partition
**786432 B (768 KiB)**. CLX runtime **1.11**. Standard collection 50 names/35 utility
images, plus Core =51 repository entries/36 payloads. Telnetd is optional, outside 50.

## Operational locations

- HTTP: `http://192.168.1.112:8089/full/index.txt`.
- Host canonical directory: main `work/publication/http/full`.
- Exchange backing directory: `/Volumes/Private/Macintosh Exchange/Clarice`;
  Macintosh mounted source `/mnt/Macintosh Exchange/Clarice/index.txt`.
- Versioned native kit: HTTP `full/stage-1986/Clarice-1986-Installer.sit.bin`;
  exchange `stage-1986/Clarice-1986-Installer.sit.bin`.
- Active index SHA256:
  `77aa3d7018834f771f0fcd5f127f1c2e4dd4fc7fafccf6065d07b12706cfdacc`.
- The actual HTTP listener currently permits peers 112/132/252. Do not rely on
  INSTALL.md's former unrestricted-listener description.
- SEControl host listener: main `work/activation-1986/control.sock`, port 5972;
  existing paired token file in original `Clarice/work/se-control/token`.
  Never publish its contents. Listener existence is not proof of SE connectivity.

The HTTP index and both mounted payload sets were re-read. The MacBook's exchange
mount is SMB backing the AFP location: this verifies file parity, **not** a fresh
AFP-protocol session. See [release process](RELEASE-PROCESS.md).

## Accepted work and remaining gates

Renderer phases 1/2/resize, CLX path/metadata/relocation, shell throughput, NetBSD
sort, sed literal substitution, native mono fonts, File Manager completion/listing,
Telnet lifecycle/outbound/auth and native install/update/recovery are integrated.
Do not cherry-pick the old candidates again. [Release qualification](release-0.6.0/REPORT.md).

**Excluded:** scheduler 173bbe5, direct HFS reader d97b093, less a06aa72, dirty 1 KiB
serial prototype, native-realloc/diff experiments and TLS proposals.
[Workstream register](WORKSTREAM-REGISTER.md) covers 64 branches/51 worktrees and dirty
source. An unmerged tip does not imply an unmerged feature: sed ef562ef,
shell 5f6d6de, HFS 4577a82 and older font candidates were selected under other commits.

Next priorities: native stability/cleanup, MultiFinder fairness, update/relaunch
latency, physical keyboard-repeat/vi responsiveness and bounded File Manager
latency. [Roadmap with five task briefs](ROADMAP.md). These are recommendations,
not permission to begin implementation. Keep serial off for the next network task.

## Native stability follow-up — 30 November 2026

[Initial physical gate](native-stability-060/REPORT.md): installed banner confirms
1986; services both disabled. One quit/relaunch completed without an alert.
System heap was 8454/8452 bytes free, largest block 6138/2772, so long workloads
and networking were deferred pending a comparable environment with adequate
headroom. No cumulative leak or product fault is established. After Dark explains
the patterned/blank captures and consumed wake-up Return; wake via mouse movement
before interpreting captures or submitting input. Physical long-session acceptance
remains pending. No source, installation, updater or publication changes.

## Limits and unresolved contradictions

Later published renderer headline figures still need matching raw-run provenance;
see PERFORMANCE rather than substituting the older physical candidate.
Historical freezes/traps remain unexplained; PSU, OS deployment and MoofTCP/MoofPort
are hypotheses. Updates/recovery/finish take minutes. Quiet 1000-entry long listing
median 1240 ticks versus historical 1085 has no fresh controlled attribution.
SEControl can lose first-character/foreground readiness. New Telnet 32-round
password verifiers deliberately weaken offline resistance; old 1000-round configs
must survive rollback. No Unix PTY/job control/live pipelines or worker processes.
Nano has functional research evidence, but is not a released optional binary;
its physical three-second target and licensing/integration gates remain.
System 6.0.8 is the declared target/media; diagnostics sometimes report 0607.

See [performance](PERFORMANCE.md), [architecture](ARCHITECTURE.md) and
[testing/crash protocol](TESTING.md). The complete earlier dated journal remains
in [release history](https://github.com/ClariceFromClarisWorks/Clarice/blob/034c113af70537d780c341f22ce3c11adcbf26ee/outputs/CURRENT-STATE.md);
old entries describe their date, not today's integration state.

Native stability clean-start follow-up: user restart reproduced system free 8450,
largest 6904, with both services disabled. SEControl-closed heap isolation is
pending; no leak or hardware cause is established. See the linked stability report.

Unattended follow-up passed small repeated shell/CLX batches,8KiB sort/output
comparison and disposable vi edit/save/quit; comparable three-batch app-free range
343674–343684, system8450/largest 6904 unchanged. Host lifecycle/protocol suites
passed their recorded checks. Delayed helper-closed heap probe was armed and
SEControl acknowledged QUIT; saved result awaits reopening SEControl. Network and
long-session acceptance remain gated, no source fix/integration or publication.

Observer isolation result collected: with SEControl closed, system free 27378 /
largest 18918; after reopening, free 8416 /largest 6904 (about 19 KB difference).
App heap stayed comparable; both Clarice services disabled. This identifies
observer-related system-memory pressure, not a confirmed Clarice leak. The native
network/long-stress gate remains: even observer-closed headroom is below the earlier
service-off environment. See [collected result](native-stability-060/REPORT.md#collected-observer-isolation-result).
