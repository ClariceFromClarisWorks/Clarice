# Clarice licensing scope

The project owner's grant for original Clarice contributions is **GPL-2.0-only**,
effective 26 November 2026, within their authority. The operative notice is
[licenses/Clarice-GPL-2.0-only.txt](licenses/Clarice-GPL-2.0-only.txt) and the full
terms are in [LICENSE](LICENSE). This does not relicense third-party material or
assert ownership of contributions the owner is not authorised to license.

The scope includes original Core, shell, terminal, native runtime and commands,
installer/updater/recovery, interfaces, adapters, artwork and build scripts.
In mixed files, it covers only original contributions within that authority.
Existing upstream copyrights, permissions, exceptions and adaptation notices
remain applicable. Project attribution is **Clarice**; this is not a legal
copyright-holder name or a rights assignment.

The standard build includes GPL-2.0-only BusyBox combinations, BSD-licensed
NetBSD sort, and the other upstream components identified in
[THIRD_PARTY.md](THIRD_PARTY.md). Retain their per-file notices. Toolchain/runtime
components retain the appropriate GCC Runtime Library Exception, Multiversal
MIT, newlib and Retro68 terms; GPL-3.0 text is retained for the toolchain's
applicable components, not as a relicensing of Core.

Supply complete matching corresponding source with distributed GPL binaries,
including required upstream source archives, generated-source inputs, adapters,
build scripts and runtime sources. A checkout that fetches upstream inputs at
build time is not itself an assembled release source companion. Preserve the
pinned originals and modifications needed to reproduce the distributed binary.
No licence exception for private development is implied.

Unshipped optional/editor experiments and their historical decision records are
maintained privately. No Apple System software, ROM or driver redistribution
grant is asserted. Do not include such media in a source or installer package.
