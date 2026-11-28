# Build 1982 combined acceptance

Product 555ffd4, accepted candidate78859c4, baselinec5482f6/build1981.
The candidate is a direct child; main fast-forwarded, then only its build identifier
changed to1982. See outputs/font-integration-1982/REPORT.md and artifact identities.

The full existing scripts/build.sh sequence produced the seal and all50 tools.
Existing scripts/build-installer.sh builds the native installer. host.py runs
font, preferences format/no-op, terminal, shell and loader fault/pressure tests.
Opt-in font diagnostics use tests/font-preferences/snow.py; ordinary native pixel
checks use tests/native-mono/ordinary.py. Every guest clone has its own label;
never reuse/overwrite a live or evidence disk. Migration/restart use the existing
font-preferences helpers and actual saved config plus screenshots.

utilities-snow.py validates the50 sealed tools in normal Core, then exact repeated
small and64KiB sorts/pipelines, memory and cleanup on disposable HFS fixtures.
The original executed copy used outputs/consolidation-1982; its verified evidence
was copied to outputs/font-integration-1982/utilities. The retained runner directs
future evidence to this task's folder. Existing output folders intentionally
prevent accidental reruns over evidence.

kit-roundtrip.py roundtrips3 APPLs, Release and50 command payloads through stopped
HFS media. tools/release-kit.py and tools/classic-installer.py build the source/ZIP
and native StuffIt/MacBinary kits. Independent unar extraction uses the existing
archive verifier container snapshot (image ID under work/font-integration-1982).
verify.py validates manifests, source/licences, packages, both application forks,
Finder identities, prior recovery packages and release tags.

stage.py writes immutable files only into versioned HTTP/AFP stage-1982 folders;
all files are byte-compared and fetched back through the HTTP service. The root
active index is deliberately preserved. No physical deployment or public release.

The first large AFP source-copy readback failed. retry-source.py records the bad
copy's digest, writes a new short temporary file in64KiB chunks, fsyncs/closes,
verifies bytes before replacement and again afterward. The normal staging script
then rechecks every file and HTTP payload. Only the new stage-1982 source file is
replaced; prior packages/root indexes stay untouched. This is a bounded host-side
copy workaround, not a production networking or integrity-policy change.
