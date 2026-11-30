# Clarice

Clarice is a native Unix-like command-line environment for 68k Macintosh systems.
The validated target is an 8 MHz Macintosh SE, System 6.0.8, 4 MiB RAM, with a
768 KiB application partition. This source is development build **2026111987**;
the published [v0.6.0 release](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.0)
is build 2026111986.

## Build from source

Use a fresh checkout, Docker with Linux/AMD64 support, Python 3, a POSIX shell,
`patch`, and Internet access to fetch the checksum-pinned BusyBox source archive.
No Macintosh ROM, System software or Apple driver image is needed to compile.

```sh
docker pull --platform linux/amd64 ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
sh scripts/build.sh
sh scripts/build-installer.sh
```

The complete build produces:

- `work/build/Clarice.bin`: fork-preserving MacBinary Core application.
- `work/distribution/kit/`: Core, all 50 managed utility names and notices.
- `work/distribution/Clarice-release.tar`: updater USTAR.
- `work/install-ux/build/Clarice.bin`: native Install Clarice application.
- `work/update-helper/ClariceUpdater.bin`: Recover Clarice application.

The separate supported service modules are built with:

```sh
sh scripts/build-telnetd.sh
```

Their output is `work/remote-sessions/telnetd.clx` and `seriald.clx`; they are not
part of the 50-command collection. Serial interoperability remains experimental.
See [installation](INSTALL.md) for preserving HFS forks and using the native kit.
Keep previous recovery packages; building source does not activate an updater.

The repository contains production source, its build scripts and required legal
notices. Tests, benchmark instrumentation, deployment/release tooling and engineering
records are maintained privately and are not prerequisites for compilation.
The build seal checks source identity, complete inventory, hashes and the embedded
updater; it is not a claim that a build has passed private runtime qualification.
All generated files stay under ignored `work/`.

## Source and licences

See [upstream attribution](THIRD_PARTY.md), [project grant](licenses/Clarice-GPL-2.0-only.txt),
[licensing scope](LICENSING-DECISIONS.md) and [GPLv2 terms](LICENSE).
BusyBox 1.37.0 is downloaded and verified by the build; its upstream archive is
retained in `work/busybox/` and is part of corresponding-source distribution.
Preserve that archive, prepared inputs, project source, build scripts and notices
when distributing built binaries under their applicable terms.

The pinned Retro68 image derives from revision
`2aa5c87e88771c6057f52bf830af9d440a5e4e36` of
[Retro68](https://github.com/autc04/Retro68) and Multiversal revision
`580f3309649ad4c788c048be3dff2416d7ba49f3` of
[Multiversal](https://github.com/autc04/multiversal). Its runtime/source notices
remain in `licenses/`. A binary distribution must supply the matching required
runtime/toolchain source and exceptions; the development Git checkout alone is
not a preassembled release source companion.
