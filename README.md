# Clarice

Clarice brings a Unix-like command line and genuine Unix utilities to classic
68k Macintosh computers, using HFS, the Macintosh Toolbox and native bitmap fonts.
The primary validated target is a stock **8 MHz Macintosh SE, System 6.0.8,
4 MiB RAM**. The application partition remains **768 KiB**.

The latest published release is [**v0.6.0, build 2026111986**](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.0).
Development main carries **build 2026111987**, including the subsequently accepted
shell assignment and built-in loop improvements. Development source is distinct
from the published release; see [release notes](RELEASE-NOTES.md).
System 7 and PowerBook hardware qualification remain incomplete.

## Features

- An mrsh-based shell with quoting, variables, functions, conditionals, loops,
  redirection and sequential, file-backed pipelines. Use `help NAME` for built-ins.
- **50 managed utilities**, including One True Awk, sbase tools, NetBSD `sort`
  with disk spilling, BusyBox `wc`, `tr` and `vi`. See the
  [command inventory](src/standard-commands.inc) and each command's `--help`.
- HFS directory listing and Tab completion, data/resource-fork-aware file
  operations, and Finder type/creator and attribute inspection with `hfsattrib`.
  Volumes appear under `/mnt`; `df` reports filesystem allocation space.
- Fixed-cell terminal rendering, scrollback and selection, with native
  monospaced bitmap font selection and saved window preferences. Clarice uses
  installed Macintosh fonts; no bundled TrueType font is required.
- External CLX utility images, a native installer, rollback support and a
  separately configured updater.
- MacTCP-based `ipconfig`, `ping`, HTTP `wget`, passive binary `ftp` and `telnet`.
  The optional Telnet server requires separate installation and configuration.

Recent work improves terminal editing, scrolling, exposure and resizing, command
startup, shell throughput, sorting, literal `sed` substitution, HFS enumeration
and Telnet connection cleanup. It preserves the existing application partition.

## Install

Download the installer and checksums from the
[release page](https://github.com/ClariceFromClarisWorks/Clarice/releases/latest).
On the Macintosh, expand the StuffIt archive, keep its folder together, quit
Clarice and open **Install Clarice**. Choose **Install/Upgrade** to retain the
existing Data folder and preferences. Preserve the previous recovery snapshot.
See [Start Here](RELEASE-START.md) and [installation and recovery](INSTALL.md).
No Apple System software, ROMs or driver disk images are distributed.

## Build and contribute

The repository contains source, build scripts, portable regression tests, assets
and required upstream notices. Start with the [source map](src/README.md),
[architecture](docs/ARCHITECTURE.md), [build instructions](SOURCE-BUILD.md) and
[test guide](docs/TESTING.md). The full build uses the pinned Retro68 Docker
image and produces its artifacts under ignored `work/`.

```sh
sh scripts/build.sh
sh scripts/build-installer.sh
sh scripts/test-shell.sh
```

See [contributing](CONTRIBUTING.md), [licensing](LICENSE) and
[upstream attribution](THIRD_PARTY.md). Preserve upstream notices and keep
Macintosh adaptations separable. Engineering journals and generated test results
are maintained outside the public source tree.

## Limits

Clarice is a Macintosh application, not a Unix kernel. It does not supply Unix
process isolation, a full PTY/job-control environment or concurrent pipelines.
MultiFinder cooperation remains an area for further work. Updates can take
several minutes on an SE, and large-directory timings vary with storage.
SEControl remote-input readiness is not proof of application responsiveness.
Serial and Kermit interoperability remain experimental.

HTTP, FTP and Telnet are unencrypted; use trusted networks. Preserve backups and
both HFS forks when transferring applications. See [installation](INSTALL.md)
for recovery and editor limitations.
