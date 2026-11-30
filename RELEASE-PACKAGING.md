# Release packaging

Packaging is separate from source integration, updater activation and public
release authorisation. Preserve previous recovery generations. Do not stage an
emulator disk image as an installer or distribute Apple system/driver media.

## Inputs

Use an accepted product commit, its matching binary seal, offline installer
readback and updater USTAR. `src/update/version.h` defines the build identity;
`src/standard-commands.inc` defines the 50 managed utilities. Do not relabel an
older binary as a newer build. Build from a clean directory using
[SOURCE-BUILD.md](SOURCE-BUILD.md), then verify the seal:

```sh
python3 scripts/release.py check
python3 tools/release-kit.py --help
python3 tools/classic-installer.py --help
```

`release-kit.py` requires `--product`, `--offline-readback`, `--updater-tar`,
`--output` and the intended `--version`. Use `--final` only for an authorised
release. It verifies the sealed Core/commands against the supplied readback and
USTAR, preserves MacBinary forks/Finder identities, and binds the source companion
by hash in `Package.json`. Stage into a new ignored `work/` directory.

## Deliverables and verification

Provide the native StuffIt/MacBinary installer, maintainer ZIP, update USTAR,
matching source companion, notices and SHA-256 manifest. Use the upstream StuffIt
packager identified in [build instructions](SOURCE-BUILD.md). Independently
extract the native kit and compare all three applications' forks and Finder
identities, Release, all 50 utility payloads and every nested notice. Check
installer upgrade/repair/uninstall and rollback on disposable HFS fixtures.

Verify the companion's per-file manifest and the ZIP's source hash. Preserve
upstream source, patches and toolchain provenance under their original terms;
see [licensing decisions](LICENSING-DECISIONS.md) and
[toolchain provenance](TOOLCHAIN-PROVENANCE.md). Generated `work/` archives in the
companion are limited to the pinned upstream/prepared source required to rebuild,
not engineering reports or captures.

If authorised to stage HTTP/AFP distributions, compare immutable manifests and
every payload hash after copying and preserve the old generation. Activation is
a separate operation. GitHub main pushes, tags and release publication also need
their respective authorisation. A source cleanup must not replace existing
published packages. See [release installation](RELEASE-START.md).
