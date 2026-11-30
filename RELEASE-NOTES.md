# Clarice 0.6.0

Clarice 0.6.0 packages accepted build **2026111986**, product
**137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832**. Core and the 50 managed utilities
are the same sealed binaries used for focused physical Macintosh SE acceptance.
This release changes packaging and documentation, not the accepted runtime.

## Highlights

- Faster terminal character editing, one-line scrolling and partial exposure,
  preserving page scrolling and dense redraw. The final resize correction avoids
  repeated per-character reflow work.
- Faster command startup through same-invocation pathname/catalog reuse and a
  bounded two-pass relocation walk. Shell allocation and statement-lifetime
  improvements reduce repeated-command and script overhead.
- NetBSD sort replaces standard sort, with disk spilling, elastic long records
  and numeric/general/human numeric keys. The sbase alternative remains available.
  Sed accelerates eligible ASCII literal substitutions with its regex fallback intact.
- Native File Manager directory walks and bounded Tab completion avoid redundant
  lookups while retaining live visibility of Finder changes.
- Font Preferences discovers installed monospaced bitmap families and offers only
  native strikes. Valid saved choices persist; invalid/proportional choices migrate
  safely. The tested System 6 fixture offers Monaco 9 and 12, not 11.
- Telnet preserves final output and reports cancellation correctly. Optional
  Telnetd repairs reconnect/listener lifetime and cleanup, with faster password
  verification and legacy verifier compatibility. It remains separately installed
  and disabled by default; no server is added to Core at startup.

## Measured performance

Focused stock 8 MHz SE renderer A/B results against original renderer `0c61cd6`:

| Workload | Original | Accepted renderer |
| --- | ---: | ---: |
| 100 insert/delete pairs | 9.27 s | 5.13 s |
| 24 sparse one-line scrolls | 2.73 s | 2.07 s |
| 24 dense one-line scrolls | 2.63 s | 2.30 s |
| 12 partial exposures | 3.77 s | 1.73 s |

Page scrolling was unchanged and dense redraw was effectively preserved.
A separate matched, instrumented physical comparison reduced twelve-resize
median time from 787 to 707 guest ticks (13.12 to 11.78 s) against the earlier
candidate `0f6e2b7`; this is not a fresh original-renderer comparison.

Matched ordinary 68000 Snow evidence records the full shell verification script
at 30,258 to 13,587 ticks and 100 appends at 8,074 to 2,578 ticks. Earlier CLX
startup work reduced representative ten-command batches by about 11.5-12.2%.
These are emulator results, separate from the physical measurements above;
they are not additive percentages or a claim that every command is faster.

Build 1986's focused physical acceptance verified all 50 installed checksums,
27 sampled Telnet reconnects with no retry, authentication failures/recovery,
local/remote cancellation, exact outputs, zero scroll-pixel mismatches and balanced
service cleanup. No new system error occurred in that session. These are focused acceptance observations, not a guarantee against environmental
or long-session native faults.

## Compatibility and installation

The validated target is a stock Macintosh SE, 8 MHz Motorola 68000, **4 MiB RAM**,
System **6.0.8**. The ordinary 68000 build retains Macintosh Plus and single-Finder
compatibility; System 7 and later-machine hardware acceptance remain deferred.
Core's minimum/preferred application partition remains **768 KiB**.
Networking uses the installed compatible Macintosh stack and is optional for Core.
No ROM, System software, Apple driver or disk image is distributed.

On the Macintosh, expand `Clarice-1986-Installer.sit.bin` with a compatible
StuffIt extractor. Keep the complete folder together, quit the installed Core,
and open **Install Clarice**. Use **Install/Upgrade** to preserve existing Data
and preferences. The maintainer ZIP contains the same apps in MacBinary format.
Repair needs matching-version media. Retain the previous **Recovery Previous**
snapshot and its own **Recover Clarice** helper. See `RELEASE-START.md` and
`INSTALL.md`. The separate update USTAR is a machine-readable package, not an
application to open in Finder or a repository index.

## Known limitations

- MultiFinder cooperation and busy-cursor responsiveness remain under
  investigation. No experimental scheduler, direct HFS catalog reader, BusyBox
  less, new Kermit-over-Telnet prototype or BlueSCSI TLS work is included.
- Updates, recovery preparation and the first completion pass can take several
  minutes on the SE. Keep power stable and retain the same kit for retry.
- Large-directory times depend on workload and storage. Build 1986's quiet
  1,000-entry long-listing median was 1,240 ticks versus a historical 1,085;
  ranges overlap, Core/listing code is unchanged, and no fresh controlled A/B
  attributes that difference. Performance equivalence is not claimed there.
- SEControl automation has a first-character/foreground input-readiness limitation.
  Capture/control delay is not Macintosh rendering time. Manual keyboard endurance
  was not newly qualified in the build 1986 session.
- Telnet is **unencrypted**. Use it only on a trusted local network, with a unique
  password and the allowed-peer restriction. New Telnetd passwords use 32
  PBKDF2-HMAC-SHA256 rounds for this CPU; this deliberately weakens offline guessing
  resistance and is not modern password hardening. Existing 1,000-round files
  retain their cost. Older servers reject 32-round files; retain the old
  configuration for rollback. HFS has no Unix account/permission isolation.
- Telnetd serves one shared authenticated shell at a time. Full Unix PTYs,
  job control, concurrent processes/pipelines and remote Tab completion are not
  supported. Finite shell pipelines use sequential HFS spool files.
- Serial and Kermit interoperability remain under development. Existing
  serial/Kermit tools remain in the collection; no new hardware interoperability
  acceptance is claimed. Serial remained off during the focused network tests.
- Historical physical-SE system errors remain unresolved outside this focused
  session. This release makes no claim to repair hardware or power supplies.

## Attribution and source

Project credit: **Clarice**. Original contributions within the project owner's
authority are GPL-2.0-only. Preserve all third-party notices. Credits
include NetBSD and its per-file authors, BusyBox contributors (including vi authors),
suckless/sbase developers, One True Awk authors, mrsh, musl/TRE, Frank da Cruz and
Columbia University's E-Kermit, libtelnet, Macinclaude, picohttpparser, Joseph
Birr-Pixton's fastpbkdf2, newlib and Retro68/Multiversal contributors. See
`THIRD_PARTY.md`, `TOOLCHAIN-PROVENANCE.md` and the supplied licence tree.
TE32K, Joshua Stein's TextView and Marco Piovanelli's WASTE informed the retained
renderer research; their implementation code was not copied into the renderer.

The matching source companion accompanies the binaries under GPLv2 section 3(a)
and includes the pinned product, build scripts, adaptations, notices and complete
pinned runtime source archives. `Package.json`, `SOURCE-MANIFEST.json` and
`BUILD-SEAL.json` bind source and binaries; `SHA256SUMS.txt` covers release assets.
