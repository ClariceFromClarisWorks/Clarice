# Clarice development distribution and release process

Operational reconciliation 30 November 2026. Documentation only: the commands below
are a future runbook, not current permission to build/publish/deploy. Distinguish
local integration, push, stage, activate, hardware install and public release.
Read [CURRENT-STATE](CURRENT-STATE.md) before selecting any artifact.

## Current identities and paths

| Role | Location / identity |
| --- | --- |
| Main checkout | `/Users/williamprestwich/Documents/ChatGPT/Clarice-Main-SelfUpdate-Merge` |
| Current product |137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832 /2026111986|
| Exact development artifacts | sibling `Clarice-Dev-1986/work/development-1986/distribution` |
| Exact public artifacts | sibling `Clarice-Release-060/work/release-0.6.0/assets` |
| HTTP canonical | main `work/publication/http/full` |
| HTTP active index | `http://192.168.1.112:8089/full/index.txt` |
| Exchange backing root | `/Volumes/Private/Macintosh Exchange/Clarice` |
| Macintosh source | `/mnt/Macintosh Exchange/Clarice/index.txt` |
| Versioned stage | `stage-1986` under both canonical roots |
| Current release | [v0.6.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.0), target 034c113 |

Main's ignored build/seal remain 1985 recovery. Use the accepted sibling 1986 seal or a
new isolated build. Do not invalidate a known-good seal merely to update prose.
The exchange is SMB-mounted from 192.168.1.100/Private on this MacBook, with AFP
exports using the same backing files. File parity is not AFP protocol acceptance.

Actual running HTTP command at inspection (PID 4155 is not a durable identity):

```text
python -u work/publication/dev-http.py --bind 192.168.1.112 --port 8089
  --peer 192.168.1.112 --peer 192.168.1.132 --peer 192.168.1.252
  --directory work/publication/http
```

Inspect `lsof -nP -iTCP:8089 -sTCP:LISTEN` and that process before changing a
listener. The checked-in `scripts/dev-http.py` is reusable tooling; do not assume
it is the exact running copy or start a competing server. Retain existing consumers.

## Generation and build rules

`src/update/version.h:CLARICE_UPDATE_BUILD` is the monotonic decimal generation.
Its date-looking digits are not a reliable calendar build date or semantic version.
1986 is allocated/active/released; a future 1987 must be reserved only after checking
actual main, worktrees and publication history. Changed runtime bytes require a
new generation. A packaging/docs-only 0.6.0 refresh reused the unchanged 1986 binaries;
never republish different payload bytes under the same generation/name.

For an authorised implementation: use an isolated task checkout, inspect overlap,
run focused host and ordinary 68000 Snow checks, physical gate if hardware-dependent,
then sequentially integrate accepted changes without losing unrelated source.
A fresh `scripts/build.sh` builds 50 tools, Core/embedded updater/helper and seals
`src/scripts/assets` plus payload hashes. It moves the previous work/build and
invalidates the old seal. `scripts/build-installer.sh` builds native Install Clarice.
Do not reuse the stale incremental BusyBox entry cache after help-output.h changes.

`python3 scripts/release.py check` verifies the source/build/input seal binding;
`release.py bundle` emits the approved USTAR. A check failure is a gate, not a reason
to manually edit the seal. All 50 managed names/imports must validate through the
production loader. Partition remains 768 KiB. Keep optional Telnetd separate.

## Package construction and source obligations

From a matching sealed-build checkout, use the established helpers:

```sh
python3 tools/release-kit.py --product EXACT_PRODUCT_COMMIT \
  --offline-readback PATH_TO_ACCEPTED_HFS_READBACK \
  --updater-tar work/distribution/Clarice-release.tar \
  --output work/NEW_UNIQUE_KIT --version NEW_VERSION --final
python3 tools/classic-installer.py PATH_TO_INSTALLER_ZIP work/NEW_NATIVE_KIT \
  --sit work/sit-packager/sit --final
```

Replace placeholders deliberately; preserve existing output directories. The first
helper checks product source/seal, all 50 tools, 3 MacBinary apps, Release and USTAR.
The second decodes native apps with both forks/Finder APPL identities and wraps
upstream StuffIt output in MacBinary. Independently unar-extract and compare every
file/fork/Finder identity. Use an actual stopped HFS roundtrip, not merely ZIP CRC.

Source companion includes exact product/adapters/build scripts, GPL notices,
pinned BusyBox and complete Retro68/Multiversal source archives. Preserve the
recorded comments-only BusyBox preparer overlay and its manifest. v0.6 includes
NetBSD's per-file notices and fastpbkdf2's complete CC0 dedication. No new personal
project author attribution; original project credit is **Clarice**, upstream
attribution stays intact. See root THIRD_PARTY/LICENSING-DECISIONS/SOURCE-BUILD/
TOOLCHAIN-PROVENANCE. Nano's GPLv3 versus GPLv2-only in-process Core is not cleared by
the standard-kit grant; no nano binary is a release asset.

Package.json, SOURCE-MANIFEST.json and BUILD-SEAL.json bind product/build/seal and
source SHA256. Update USTAR has 52 regular members: Core, Release, 50 utilities. It is
machine-readable input, **not** an updater repository index or Finder application.
Publish exact corresponding source at the same location as binaries; do not offer
only GitHub's auto-generated source ZIP as the complete pinned-runtime companion.

## Stage versus activate

From the verified build checkout, a **new private stage** can be built with:

```sh
python3 scripts/repository.py PATH_TO_NEW_STAGE
```

This creates immutable content-named payloads (24 hex SHA prefix, classic HFS-safe
leaves), LF index and length/CRC32 fields from the seal. Host verifies full SHA256;
guest CRC32 detects corruption, not publisher authenticity. No trusted-LAN
assumption supplies cryptographic authenticity. Existing content/version mutations
are refused. Stage source/installer/notices/seal/checksums beside the index.

Copy/read back a versioned stage at HTTP `full/stage-N` and exchange `stage-N`.
**Staging does not change either root index.** Only when activation is authorised:

```sh
python3 scripts/repository.py PATH_TO_HTTP_CANONICAL --mirror-from PATH_TO_STAGE
python3 scripts/repository.py PATH_TO_EXCHANGE_CANONICAL --mirror-from PATH_TO_HTTP_CANONICAL
```

The helper verifies payloads, retains immutable/versioned old indexes, writes short
same-directory temporaries, fsyncs and replaces index last. Each root activation
is atomic individually; HTTP+AFP are not one cross-server transaction. If the
second mirror fails, report divergence and retry from the exact canonical source.
Never rebuild/repack independently on AFP or delete old payloads to make room.

Read-only parity check from main (valid for its repository tooling, not its old seal):

```sh
python3 - <<'PY'
from pathlib import Path
import sys, urllib.request, hashlib
sys.path.insert(0, 'scripts')
import repository
http = Path('work/publication/http/full')
afp = Path('/Volumes/Private/Macintosh Exchange/Clarice')
a, rows = repository.verified_repository(http)
b, other = repository.verified_repository(afp)
assert a == b and rows == other
with urllib.request.urlopen('http://192.168.1.112:8089/full/index.txt', timeout=30) as f:
    assert f.read() == a
for leaf in sorted({leaf for _, leaf, _ in rows}):
    with urllib.request.urlopen('http://192.168.1.112:8089/full/' + leaf, timeout=30) as f:
        assert f.read() == (http / leaf).read_bytes() == (afp / leaf).read_bytes()
print(len(rows), 'entries; index SHA256', hashlib.sha256(a).hexdigest())
PY
```

A missing share/failed download is pending parity, not a pass. Keep old 1983 index
`idx-b6b88f61bc632ecbfb0a.txt` and 1984/1985/1986 versioned recovery material.
Current full index SHA256 is recorded in CURRENT-STATE/state.json.

## Physical handoff and recovery

Physical deployment needs separate authorisation. Use existing wget/SEControl/
appinstall, serial off. Download a complete `.sit.bin` onto the **actual startup
volume root**, leaving an obvious filename; last volume was `Macintosh SE`.
The current private URL is
`http://192.168.1.112:8089/full/stage-1986/Clarice-1986-Installer.sit.bin`.
Its earlier private docs/package wrapper differ from public 0.6.0, but sealed runtime
is identical. Do not substitute one archive's checksum for the other.
No HDA handoff, SD-card removal or modern extraction is required.

Record current installed stamp/settings/checksums, preserve known-good Core and
recovery, verify the downloaded guest cksum, expand on the Macintosh and keep the
whole folder together. Quit Core and open Install Clarice; Install/Upgrade preserves
Data/preferences. Matching-version media is required for Repair. Standard managed
update uses `clarice update --check --source URL_OR_MOUNTED_INDEX`, then authorised
`clarice update -y --source ...`. It snapshots recovery, updates tools, verifies Core,
closes only Clarice, launches its independent helper and relaunches/finishes.
Allow minutes; a drawn prompt/window before finish is not input readiness.

If interrupted, retain the same kit/index and partial recovery; normal retry resumes
owned completed work. A changed-index error is not permission to remove the marker
or invent a catalog. Use that snapshot's own Recover Clarice in
`Clarice Data:etc:clarice:Recovery Previous`, with all its files. Do not mix helpers
from unrelated versions. Unknown `.old`/`.new` copies and native failures need
inspection, not deletion to force progress. Original settings and independent newer
tools are user-owned. Never power-cut test the physical system without explicit scope.

Native app-only Uninstall keeps Data/settings/recovery. Full Data deletion needs
separate unchecked option, warning and Remove click; it cannot undo earlier deletions
on cancellation. Back up user content independently before any such authorised task.

## GitHub development push and public release

Push, tag and public release are separate permissions. A local merge is not a
push; an annotated tag is not a published release; a draft with assets is not public.
No force push/history rewrite. Check actual remote main/refs, candidate ancestry,
source/seal/package identity, release notes, licences, all 50 tools, compatibility,
update routes from latest public/current dev, recoveries and required hardware gate.

For an authorised new release, use normal fast-forward push, create an annotated
**new** version tag at the exact reviewed release commit, push that tag, stage a
GitHub draft with notes and all assets, verify uploaded sizes/SHA256, then publish.
Keep previous tag objects/releases/assets unchanged. If a critical gate fails,
leave publication stopped and report the blocker. Existing private reference tools:
`../Clarice-Release-060/work/github-release-v0.6.0/publish.py` and
`verify-public.py`, with draft-id/resume and credential-safe git-helper use.
They are pinned to 0.6.0; **do not rerun them for a new release unchanged**. No gh
binary was available in the release session. Do not print tokens or embed them
in command lines/reports.

Verify public API main/tag target, release not draft/prerelease, exact notes,
asset count/names/sizes/digests and **unauthenticated full downloads**. Check SHA256
and source/binary binding after publication. Hash/retain old release asset identities
before/after. Existing 0.6.0 public receipt lives in the release worktree's
`work/github-release-v0.6.0/public-verification.json`; prior releases were preserved.
Stop after the authorised publication/deployment scope, not another feature cycle.
