# Coherent local development build 2026111986

Prepared from authoritative local main **f86fdb4d03364295d846f61491e29d86dafaeddd**.
Product **137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832** changes only the build stamp.
It retains accepted Telnet lifecycle productc1da829/evidenceba3f189 and all earlier
qualified renderer, CLX, shell, sed, sort, native-font and native File Manager work.
No new networking algorithm, ABI, renderer or utility implementation is introduced.

## Build and compatibility

Complete normal68000 build using the existing pinned Retro68 image; source inputs
sealed before packaging. All50 managed CLX images and the embedded updater pass the
production loader/import validator. Repository has51 entries/36distinct payloads.
Optional Telnetd remains a separate sidecar, byte-identical to the physical-SE
qualified candidate; serial service and private configuration are not distributed.

Core is449536bytes; resource fork449388; CODE1 293493; BSS41464. Core CODE1 equals
build1985 after replacing its build-number constant. SIZE resource and786432-byte
minimum/preferred partition are unchanged. No new runtime allocations from this
build stamp. Accepted optional-server cost remains +680loaded bytes/+20BSS and
20692system bytes while connected; no additional idle buffer. This cost and the
previous physical system-heap limits remain material for future hardware runs.

### Clean-build difference

Three managed names differ from sealed1985: Telnet (the accepted cancellation fix),
wc and tr. The latter two are272/224bytes smaller. Their upstream applet objects and
all shared objects equal the earlier build; entry execution code is identical.
Only compiled help_format differs. Freshly compiling entry-wc/entry-tr reproduces
the new objects exactly. The historical optional build cache does not key
src/help-output.h; the older working directory retained different help code despite
matching cached keys. This clean worktree build avoids that stale-cache dependency.
No build-cache redesign was added. Future incremental builds must invalidate those
entry objects when that header changes, or use a fresh worktree as done here.

## Validation

Fresh host checks: networking/VT/Telnet/serial mocks under ASan/UBSan;48/48shell
cases plus3/3cancellations;203normal/205profile import bindings; repository
publication/mirror/recovery negatives. Installer/release/recovery tests pass:
10packaging cases, collection42errors/42interruptions, manifest corruption,
journal, no-write confirmation,55uninstall failure boundaries and existing
snapshot/restore failure/retry suites. These are host results, not hardware tests.

Fresh ordinary68000/System6 Snow on disposable clones:50managed image checks;
64KiB sort three runs with exact output; literal/regex sed; quoting/nested shell,
pipeline, append, live HFS rename/glob, false1/invalid-option2;12logout and12abrupt
reconnects without retry;authentication negatives;outbound cancellation130 without
false cleanup warning;normalclose0/refusal1/serverstop0. Native scroll24bursts/
20views has0pixel mismatches;153scrollbar staging checks have0mismatches.
Command-owned allocations return to0. No new performance optimisation is claimed;
renderer executable code is unchanged except the stamp. The three sort samples
were51.88/51.33/51.71guest seconds in this fixture; they are acceptance observations,
not a matched before/after speedup measurement. Host control/capture latency is not
used as rendering time.

### Native updater execution

Mounted-repository upgrade from the1982installed fixture to1986 completed in
ordinary System6 Snow, with the native helper closing/replacing/relaunching Clarice.
The post-relaunch check returns0; Core's meaningful forks/Finder identity and all50
installed utility bytes match the new seal. Latest catalogue records match all51
repository entries; prior1982journal records remain. The initial harness incorrectly
assumed a replacement catalogue, then was corrected against the production contract
(append-only, last complete record wins); rechecking the saved guest readback passes.
No product change or extra guest run was needed for that assertion correction.
wc/tr help, word/line counting and sed output pass after the update. Command owners
return to0; final free heap328512B/largest327376B, purged352840B/largest351712B.
These are one post-update sample, not a new sustained heap/performance campaign.

## Packages and recovery

Private artifacts live in the isolated Clarice-Dev-1986 worktree under
work/development-1986/distribution. verification.json gives exact bytes/SHA256;
package-manifest.json inventories the local handoff. Verified ZIP/USTAR/source
manifest1370files,50payloads,28licence/notice files and independent StuffIt/MacBinary
extraction. All3native apps have exact data/resource forks and expected Finder
codes after HFS roundtrip. Source is tied to product137a1ff and the binary seal.
Native installer/recovery applications were packaged and fork-tested; the installer
UI itself was not executed in this packaging task. Host fault tests cover its
unchanged implementation.

Preservation checks cover762local files by bytes/mtime/SHA256 and566AFP file metadata
records. Existing recovery distributions, active updater index, old seal, release
tags and the pre-existing dirty main build.log remain unchanged. No HTTP/AFP staging,
activation, push, tag, public release or physical access is authorised or performed.

## Remaining gate

Exact build1986 has not been installed on the SE. Its optional Telnet pair equals
the earlier physically accepted binaries, but consolidated installation/hardware
acceptance must be reported separately when authorised. Serial remains out of scope.
Stop after local qualification and integration; no automatic publication.

## Local integration and next step

The qualified build-number commit and this acceptance record are integrated into
local main sequentially, preserving its pre-existing dirty build.log. Private
sealed build/package outputs remain in Clarice-Dev-1986; main's older work/build,
seal and recovery packages are intentionally retained. They are not represented as
the new build. Use the explicit1986artifact directory and its seal for any later
staging. Recommended next step is separately authorised development staging and
focused consolidated physical acceptance. Neither is performed here.
