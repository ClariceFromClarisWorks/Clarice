# Clarice

Clarice is a native Unix-like command-line environment for 68k Macintosh systems.
The validated target is an 8 MHz Macintosh SE, System 6.0.8, 4 MiB RAM, with a
768 KiB application partition. This source is development build **2026111997**;
the published [v0.6.0 release](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.0)
is build 2026111986.

Use `open [--] application` at the local prompt to launch a Macintosh application.
For example, `open "/mnt/My Disk/TeachText"` names an application on a mounted
disk. MultiFinder keeps the current Clarice session available. Under Finder
alone Clarice closes before handing control to the application. Use the
application's File menu to open a document.

Use `df` or `ls /mnt` to find volumes already mounted by the Macintosh.
To inspect a disk image in an emulator, attach a copy as a disk using the
emulator's controls. Once its volume appears in Finder, use its name under
`/mnt`. For read-only access, the emulator or disk driver must enforce write
protection. Clarice has no command to mount an image file or bless a System
Folder.

At the local shell prompt, Command-Left and Command-Right move by whitespace-delimited words. Command-Backspace deletes to the Command-Left boundary and keeps the text after the cursor.

### File transfer over a Telnet session

The optional Telnet service was tested in Snow with C-Kermit 9.0.302. On the
client, use `SET TELNET BINARY-MODE REQUIRED` before connecting. Set
`FILE TYPE BINARY`, `BLOCK-CHECK FORCE-3` and `WINDOW 1` with C-Kermit's
`SET` command. Both Telnet directions must negotiate binary mode.

At the Clarice remote prompt, run `kermit receive /tmp/new.bin` or
`kermit send /tmp/file.bin`. Wait for `Kermit ready` before starting the
matching send or receive on the client. A Clarice receive requires a new
destination name. Transfers carry one data fork; use a MacBinary container for
a complete Macintosh file. After success press Return if the prompt is no
longer visible. A failed or interrupted transfer closes the login. Reconnect
before issuing another shell command.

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

## Third-party software

Clarice uses utilities from BusyBox and sbase, NetBSD sort, One True Awk,
and the mrsh parser. Its text and networking tools also use musl/TRE,
libtelnet, picohttpparser, the Macinclaude MacTCP adapter and E-Kermit.
See the [third-party notices](THIRD_PARTY.md) for credits and component
licences, and the [licensing scope](LICENSING-DECISIONS.md) for Clarice's
own [GPLv2 grant](licenses/Clarice-GPL-2.0-only.txt).

## Corresponding source

For a binary distribution, obtain the source companion named in the installer
or beside the updater download. It includes the project source, build scripts,
the pinned BusyBox archive and the linked runtime sources. The public Git checkout
downloads some of those inputs during a build. See [licence terms](LICENSE).
