# Clarice

Clarice is a native Unix-like command-line environment for 68k Macintosh systems.
The validated target is an 8 MHz Macintosh SE, System 6.0.8, 4 MiB RAM, with a
768 KiB application partition. This source identifies **v0.8.0**, build
**2026112029**. Telnet, serial and FTP server modules are available in the separate Services package. The [release registry](#release-registry) identifies the exact
source revisions and package checksums for each published version.

Preferences → Prompt selects the default folder name, a home-relative full path, a minimal prompt, or a custom format of up to 63 printable characters. Use `%m` for HOSTNAME, `%1~` for the current folder, `%~` for the home-relative path, `%/` for the absolute path, and `%%` for a percent sign. Other tokens appear literally. The prompt follows the effective HOME (default /home) independently of the startup folder.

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

Scroll down past the live prompt to leave empty viewing space below it, without
adding blank lines to the transcript. Typing returns to the normal live view.
Preferences includes **Redraw while dragging**, enabled by default. Turn it off
to move the scrollbar thumb first and redraw the text when released. The same
setting is available as `prefs drag live` or `prefs drag release` and persists
across launches. Extra space is available at the local prompt; editors and
running commands keep their existing scrolling behavior.

### Local startup folder

Preferences → Startup folder selects Home (`/home`, the default) or a custom
folder for the next local launch. The equivalent commands are `prefs startup home`
and `prefs startup "/home/My Folder"`. Use an existing absolute `/path` or
`native:Volume:Folder:` path, at most 255 bytes. Quote spaces at the shell prompt;
enter the path without shell quotes in Preferences. Unix path components encode
literal HFS slash and percent characters as `%2F` and `%25`.

An unavailable custom folder falls back to `/home`, with a diagnostic. This
setting does not change `HOME` or remember the last working folder. The existing
`/etc/profile` runs once afterwards, so an explicit `cd` there takes precedence.
It may explicitly source a personal file; no additional startup file is run
automatically. Use absolute paths in startup scripts when they should be
independent of this preference. Child scripts do not replay the profile. Supplementary Telnet and
serial shells retain their root-directory start and exported-environment policy.

### Download progress

At an interactive terminal, `wget` and `ftp get` show approximate time remaining
when the download has a known length and a usable average rate. The estimate
starts after two seconds, is omitted when the window is too narrow, and clears
after three seconds without observed progress. It also clears before final
close and commit; it does not predict that finishing work. Unknown-length
downloads, FTP uploads and Kermit retain their existing progress display.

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

## Release registry

The product revision identifies the build source. The published tag resolves to the release commit, which can also include packaging, notices and documentation. Each checksum link opens the distributed list. Its label is the SHA-256 prefix of the list itself, with the full digest in the link title.

| Published version | Internal build | Product source | Release commit | Package SHA-256 |
| --- | --- | --- | --- | --- |
| [v0.1.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.1.0) | Unrecorded | [9a27266](https://github.com/ClariceFromClarisWorks/Clarice/commit/9a27266638f53dff7cda841e4498cfd2610fb834) | [9a27266](https://github.com/ClariceFromClarisWorks/Clarice/commit/9a27266638f53dff7cda841e4498cfd2610fb834) | [f72d79bf0b0f](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.1.0/release-SHA256SUMS.txt "f72d79bf0b0f6231a5043077e83ac5f893c378d888b5f4ed3a438862dd057210") |
| [v0.2.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.2.0) | Unrecorded | [61bc8e2](https://github.com/ClariceFromClarisWorks/Clarice/commit/61bc8e28715c31c7cc795193aff28c8848b35b82) | [6fc74fc](https://github.com/ClariceFromClarisWorks/Clarice/commit/6fc74fc831fc9f0f72691d75cce8b309a0cfd9df) | [69693defd719](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.2.0/SHA256SUMS.txt "69693defd719a92b220293f0c65dbe4b48348b4f5303d702b811a57ea331b347") |
| [v0.3.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.3.0) | Unrecorded | [c99b352](https://github.com/ClariceFromClarisWorks/Clarice/commit/c99b352524897257bb2c4ba385ccec091ca6ecf5) | [c99b352](https://github.com/ClariceFromClarisWorks/Clarice/commit/c99b352524897257bb2c4ba385ccec091ca6ecf5) | [86c7470cbebd](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.3.0/release-0.3-SHA256SUMS.txt "86c7470cbebdb57738a12b905a4523c8dd6b1f2695a36a4e61f4cfd5a3fb035a") |
| [v0.4.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.4.0) | Unrecorded | [f218eca](https://github.com/ClariceFromClarisWorks/Clarice/commit/f218ecaf741b0aa8d460ce245a72324b35d69903) | [f218eca](https://github.com/ClariceFromClarisWorks/Clarice/commit/f218ecaf741b0aa8d460ce245a72324b35d69903) | [a8b2401513dd](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.4.0/SHA256SUMS.txt "a8b2401513dd5bf39cea59a9a9cd9b262f21760a345d1a24fad66bf3d1e92889") |
| [v0.5.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.5.0) | 2026111978 | [61b7d99](https://github.com/ClariceFromClarisWorks/Clarice/commit/61b7d99863222caf087cc6ccaeafaa6167bb72fc) | [7df881d](https://github.com/ClariceFromClarisWorks/Clarice/commit/7df881dea8c549fddbd2759006530d1719c932a5) | [4deab5a01ede](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.5.0/SHA256SUMS.txt "4deab5a01edeed586a70c52c0223368596a6b4a27fe61fba5c0f37ea6ddf50b3") |
| [v0.5.1](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.5.1) | 2026111979 | [0229205](https://github.com/ClariceFromClarisWorks/Clarice/commit/0229205526a97e4c3d7cb1ccf935eb8bbc016186) | [b24d38f](https://github.com/ClariceFromClarisWorks/Clarice/commit/b24d38f9689b908dd1182f6972d4cf939697b904) | [c752ade0aa36](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.5.1/SHA256SUMS.txt "c752ade0aa36dedf2a2a82cc1538ecf04c17e430aa5a0e7145bac9c42786af39") |
| [v0.6.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.0) | 2026111986 | [cbb144d](https://github.com/ClariceFromClarisWorks/Clarice/commit/cbb144d3667ac5e48bf2be76b6950e6d37ece66b) | [7e1ad49](https://github.com/ClariceFromClarisWorks/Clarice/commit/7e1ad497a47e2e2f8b6f70930c17e7b00fa75f57) | [29f6fa386234](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.6.0/SHA256SUMS.txt "29f6fa3862347043f80a61ba362b5c666ba31af834389e6fd8973203575cf952") |
| [v0.6.1](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.1) | 2026111991 | [864ec5c](https://github.com/ClariceFromClarisWorks/Clarice/commit/864ec5c04f999043c33bb26b9d1e6c8ccd477bd4) | [a276df4](https://github.com/ClariceFromClarisWorks/Clarice/commit/a276df45ecc491aadf885cf40c2ec1ae7cc158b8) | [58a604baa1f6](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.6.1/SHA256SUMS.txt "58a604baa1f6abb5b2d55d44ff48056ad45c60ea2df99bbe44109624e0458dcf") |
| [v0.7.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.7.0) | 2026112028 | [c476dc8](https://github.com/ClariceFromClarisWorks/Clarice/commit/c476dc8f0b58a928e081ef40209c5eca000ec686) | [c476dc8](https://github.com/ClariceFromClarisWorks/Clarice/commit/c476dc8f0b58a928e081ef40209c5eca000ec686) | [835c2dd39933](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.7.0/SHA256SUMS.txt "835c2dd39933b404ebd3769c1ed0e2579b65f106a92465462ba6bf76c53ae238") |
| [v0.8.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.8.0) | 2026112029 | [2f642b8](https://github.com/ClariceFromClarisWorks/Clarice/commit/2f642b8353b1093f43e37e7be6514d0b79613638) | [2f642b8](https://github.com/ClariceFromClarisWorks/Clarice/commit/2f642b8353b1093f43e37e7be6514d0b79613638) | [869ff8a5096b](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.8.0/SHA256SUMS.txt "869ff8a5096b6566a22517d179ba036b744c12485c2ca309560b1d51a7bdd18d") |

For v0.1.0 through v0.4.0, the packaged source, patches and build scripts match the tagged trees. An internal build number could not be established. For v0.2.0, the tag adds the checksum inventory to the product source revision. Its inventory covers the MacBinary and disk image. The separately verified SHA-256 of the distributed `Clarice.zip` is `c03b6dfb153092939095bb9bf5a98ee272978d88b4bc0eb15ddb65c0890fad28`.

## Build from source

Use a fresh checkout, Docker with Linux/AMD64 support, Python 3, a POSIX shell,
`patch`, and Internet access to fetch the checksum-pinned BusyBox source archive.
No Macintosh ROM, System software or Apple driver image is needed to compile.

```sh
docker pull --platform linux/amd64 ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
sh scripts/build.sh
sh scripts/build-installer.sh
```

Build the installer after the complete Core build. The installer records the
sealed Core fork checksums and checks the matching kit before installation.

The complete build produces:

- `work/build/Clarice.bin`: fork-preserving MacBinary Core application.
- `work/distribution/kit/`: Core, the managed utilities and notices.
- `work/distribution/Clarice-release.tar`: updater USTAR.
- `work/install-ux/build/Clarice.bin`: native Install Clarice application.
- `work/update-helper/ClariceUpdater.bin`: Recover Clarice application.

The separate supported service modules are built with:

```sh
sh scripts/build-telnetd.sh
```

Their output is `work/remote-sessions/telnetd.clx` and `seriald.clx`; they are not
part of the standard collection. Serial interoperability remains experimental.

The outgoing `serial` terminal and optional incoming `seriald` shell both
support modem or printer at 4800, 9600, 19200, 38400 or 57600 baud (default).
Use `serial -b BAUD DEVICE` for the terminal and Preferences > Serial server
for the shell. Both use 8N1 with no flow control. The password-protected serial
shell starts only when enabled. Free the printer port from AppleTalk first.
Three-wire cable removal cannot be detected reliably.

### Modem and printer redirection

The local shell exposes `/dev/tty.modem` and `/dev/tty.printer` as raw byte
streams at **9600 baud, 8N1, with no flow control**. For example:

```sh
printf 'hello\r' >/dev/tty.modem
dd bs=1 count=16 </dev/tty.modem >received.bin
cat send.bin >/dev/tty.printer
```

List the virtual ports with `ls /dev`. Long listings mark them as character devices (c). The names exist independently of attached cables. For a wired test, open and configure the peer at 9600 8N1 before starting a read on the Macintosh.

Choose one open direction per port. `>` and `>>` both send bytes to the port.
The stream has no file position, truncation or carrier-based end of file. Reads
wait for input. Use a count for a bounded capture or Command-period to cancel a
waiting command. Busy ports are refused. Free the printer port from AppleTalk
before using it, and reserve the two device names for local commands. The
dedicated `serial` command remains available for selectable baud rates and
interactive sessions.


`telnet HOST [PORT]` uses the VT100 display. `telnet --dumb HOST [PORT]` uses
a plain scrolling terminal and sends keys immediately. `telnet --line HOST [PORT]`
adds local line editing while the peer leaves echo local. Return submits the
line, Backspace removes one byte and Ctrl-U clears it. The client discards
buffered input when the peer takes over echo and switches to immediate keys.

The optional Telnet server uses negotiated window columns (NAWS) for command
layout. It defaults to 80 and uses up to 130 columns. It offers a line shell.
Peer filtering occurs after a TCP handshake and before negotiation or login.
Telnet uses MacTCP's configured interface and has no separate bind selector.
Passwords and commands pass without encryption or cryptographic peer identity.

Build the optional foreground FTP server with `sh scripts/build-ftp.sh --server`.
Copy `work/ftp/ftpd.clx` to the Macintosh as a binary file and run
`appinstall install /path/to/ftpd.clx ftpd`. Start it locally with an allowed IPv4 peer,
a redirected password line and the HFS folder to export.

```
ftpd --peer 192.0.2.14 --password-stdin /home/exchange < /home/private/ftp-password
```

The FTP login is `clarice`. Keep the password file outside the export and
restrict access to it. FTP transmits passwords and files in plaintext. Use
a trusted network. The server handles one client in the foreground. It uses
MacTCP's configured interface and passive TCP ports 2121 and 2122 by default,
with filtering before the control greeting and on the data connection.

The default is read-only. With `--write`, clients can upload new files, make
directories, rename entries within a directory, and delete files and empty
directories. `--write --replace` also allows replacement of an unlocked file
when the client sends `ALLO` with the exact byte count before `STOR`. Plain
binary transfers operate on data forks. Replacement preserves the existing
resource fork and Finder metadata. To transfer a whole Macintosh file,
first encode it as a MacBinary file with `macarchive encode`, transfer
the container, and extract it explicitly at the destination.

The server does not follow Finder aliases or Clarice links. FTP path components
are literal HFS names with slash as the separator. `ftpd --help` shows port
options and the local cancellation key. Active mode, TLS and resumed transfers
are unsupported.

See [installation](INSTALL.md) for preserving HFS forks and using the native kit.
Keep previous recovery packages; building source does not activate an updater.

The repository contains production source, its build scripts and required legal
notices. Tests, benchmark instrumentation, deployment/release tooling and engineering
records are maintained privately and are not prerequisites for compilation.
The build seal checks source identity, complete inventory, hashes and the embedded
updater; it is not a claim that a build has passed private runtime qualification.
All generated files stay under ignored `work/`.

The development build also produces `wc.clx`, `tr.clx` and `sort.clx` under `work/build` for sbase comparisons. On a disposable development installation, use `appinstall install SOURCE NAME` to install them as `wc-sbase`, `tr-sbase` and `sort-sbase`. Install `core.clx` under the names `benchls` and `benchscan` for directory measurements. Standard installations use BusyBox `wc` and `tr` and NetBSD `sort`. For scripts that used the retired names, `wc -m` counts bytes and `tr` operates on bytes. UTF-8 character counting and multibyte translation require the separate development tools.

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

### Optional Macintosh archive command

Run `sh scripts/build-macarchive.sh` to build `work/macarchive/macarchive.clx`.
Install it with `appinstall install /path/to/macarchive.clx macarchive`.
The optional binary and redistribution notices are staged in `work/macarchive/package/`. It adds no command to the standard installation. Use `macarchive --help` for
the supported forms.

`macarchive extract INPUT NEW-FOLDER` extracts into a new folder and preserves
existing items. The following formats were checked on 68000 System 6 in Snow.

| Format | Supported extraction | Representative verification |
| --- | --- | --- |
| StuffIt v1 (`.sit`) | Files and folders using stored or 14-bit LZW methods. Entry header and fork CRCs are checked. | Stored two-fork control and the retained Clarice 0.6.1 installer, including 83 files in its LZW archive. |
| StuffIt 5 (`.sit`) | Unencrypted, single-volume Macintosh archives. Stored forks and non-randomized Arsenic (method 15). Header CRCs and the CRC supplied with each fork are checked. | Apple MacsBug 6.2.2 and MR-MacsBug, plus a stored-fork control. |
| BinHex 4 (`.hqx`) | One file, with header and both fork CRCs checked. | A two-fork Macintosh file converted with hfsutils. A changed payload with its original CRC is rejected. |
| MacBinary II (`.bin`) | One file, with header CRC, declared fork lengths and file bounds checked. | A two-fork Macintosh file and a round trip through Clarice's encoder. |
| MacBinary III (`.bin`) | The same checks, with the MacBinary III signature required. Secondary-header contents and Finder comments are skipped. | The retained Clarice 0.6.1 installer wrapper and a two-fork control with a secondary header and comment. |

`macarchive list INPUT` reads the catalog of a supported StuffIt 5 archive
without creating files. It checks headers and fork bounds. Extraction also
checks fork contents. StuffIt 5 preserves type, creator, Finder flags and dates
where recorded. Archive comments and extended Finder fields are skipped.

For a `.sit.bin`, extract the MacBinary wrapper first, then extract the enclosed
`.sit`. StuffIt X, encrypted or split archives, and unlisted compression methods
are unsupported. If the sender supplies a whole-file checksum for MacBinary,
verify it before extraction. MacBinary has no fork checksums, so a same-length
change inside either fork can pass its structural checks.

`macarchive encode FILE NEW.bin` writes MacBinary II for one HFS file, preserving
its name, both original forks byte-for-byte, and the stored Finder type, creator,
flags and dates. Names must fit classic HFS.

When System 6 creates a native copy, it may update recovery information in
bytes 16–127 of a valid resource fork. The structural header, resource contents
and map, and all bytes outside that reserved area should match. BinHex and
supported StuffIt checksums cover the original fork including the reserved bytes.
Command-period cancels extraction. If Clarice cannot verify ownership of a
staged item during cleanup, it reports the retained path.

### Read-only file and resource inspection

`file FILE` reports stored Finder codes and both fork sizes separately from
content observations. It checks at most 512 data-fork bytes for ASCII text,
PNG/GIF/PDF headers and MacBinary II/III framing. A recognized header does not
validate the whole file. Unknown content is reported explicitly. Suggested
codes are advisory; the command never changes metadata or guesses a creator.

Run `sh scripts/build-rsrc.sh` to build the optional `work/rsrc/rsrc.clx` and
its package under `work/rsrc/package/`. It requires Core runtime 1.2 or later.
Install it with `appinstall install /path/to/rsrc.clx rsrc`; it is separate
from the standard command collection.

- `rsrc list FILE` lists resource types, signed IDs, escaped names and sizes.
  Empty resource forks produce no rows.
- `rsrc extract 'STR ' 128 FILE > /tmp/resource.bin` writes one resource's
  payload. Quote four-byte types containing spaces, or use eight hexadecimal
  digits after `0x`, such as `0x53545220`. Nonprintable type/name bytes appear
  as `\xHH` in listings.

Inspect a closed file or a copy: already-open targets, system-reference
resources and compressed resources are unsupported. Extraction streams the
payload; the resource map must fit available memory. Always redirect to a
different file, since the shell can truncate its output before `rsrc` runs.
Use `rsrc --help` for status and argument details.

### Optional strings utility

Run `sh scripts/build-busybox-strings.sh` to build the optional BusyBox 1.37.0
`strings` package. Install its `strings.clx` with
`appinstall install /path/to/strings.clx strings`.

`strings FILE` finds runs of at least four printable ASCII or tab bytes across
the whole data fork. Use `-n LEN` for a different minimum, `-f` for filenames,
and `-o` or `-t o|d|x` for byte offsets. With no file operand, or with `-`, it
reads stdin. `-a` explicitly selects the whole-input behavior already used by
default. It does not parse executable sections, decode MacRoman or inspect a
resource fork; a resource-only application has an empty data stream. Use
`rsrc` to extract a resource first when that is the intended input.

The minimum-length buffer uses invocation memory and fails if it cannot fit;
longer matching runs stream without growing that buffer. Errors return nonzero,
and cancellation returns 130. Input beyond the native signed 32-bit offset
range fails instead of wrapping; output already emitted is retained on errors
or cancellation. See `strings --help` for details. The package and
its notices are separate from the standard command collection.
