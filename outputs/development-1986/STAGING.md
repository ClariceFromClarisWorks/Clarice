# Development1986 HTTP/AFP staging

Build **2026111986**, product **137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832**, sealed build
**e3e6626f446ed7faf07f6c2f922a4d3d692d6dc6fcdbd4ed331f50da7420b301**; source/implementation unchanged since local acceptance.
Staging accepted on29November2026; no rebuild was required for this packaging-only task.

- HTTP: http://192.168.1.112:8089/full/stage-1986/
- AFP: /Volumes/Private/Macintosh Exchange/Clarice/stage-1986
- System6native installer: http://192.168.1.112:8089/full/stage-1986/Clarice-1986-Installer.sit.bin
- Manifest SHA256: c963cd984a7e377a56642d66b582dede6716d78a3ecffbb0a8fbdfa1e657e8a2

All45staged files were verified by complete SHA256/length readback from both
locations, then downloaded through HTTP and checked against the qualified local
bytes. Both repository indexes and all51entries/36distinctpayloads match. This
includes the3-application/50utility fork-preserving native installer, ZIP,
corresponding source archive, updater USTAR, binary seal, optional qualified
Telnetd sidecar, build/checksum notes and stage manifest. No serial service or
private configuration is included.

Preservation:542pre-existing local HTTP/recovery/control files retain bytes,
SHA256 and mtime;566pre-existingAFPfiles retain size/mtime. No old generation was
overwritten or removed. Both canonical indexes remain byte-identical and unchanged
atbuild2026111983 (SHA256 b6b88f61bc632ecbfb0a0d4f6957aacfc83ed86c9d2023b8036fdf20b57cc023).
Main's pre-existing dirty build log, old seal, origin/main and release tags were
unchanged during staging. The staging evidence is subsequently committed locally;
no GitHub push, updater activation, public release/tag or physical SE access.

Reproduction:tests/development-1986/stage.py in the isolated Clarice-Dev-1986
worktree, using its verified private build. Existing immutable files may be reused
only when hashes agree. The established64KiB temporary-write/readback procedure
handles large files on the mounted exchange share. Detailed identities and every
staged hash are in [staging.json](staging.json). Earlier acceptance remains in
[REPORT.md](REPORT.md). Stop here; activation/hardware deployment require separate
authorisation.
