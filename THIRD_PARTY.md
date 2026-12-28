# Clarice third-party notices

This inventory applies to the current source and its standard command selection.
The installed inventory is defined by `src/standard-commands.inc` and
the release manifest.

The `About credit` cells are the maintained, supplementary display annotations.
`scripts/build-about.py` generates bounded native strings from these cells and
rejects missing/duplicate component dispositions. Groups distinguish included
and build-only software. Full notices below and in the distribution
remain authoritative; the abbreviated display does not replace them or imply
upstream endorsement. Add a row and display annotation when adding a component.

## In the installer kit

| Component | Attribution and terms | About credit |
| --- | --- | --- |
| BusyBox 1.37.0 | [BusyBox](https://busybox.net/) contributors, including Rob Sullivan (less), Manuel Novoa III (wc), Sterling Huxley (vi), and Michiel Huisjes, Prentice Hall and Erik Andersen (MINIX-derived tr). Standard **wc, tr, vi and less** with their selected libbb code are distributed under GPL-2.0-only. Upstream archive SHA-256 `3311dff32e746499f4df0d5df04d7eb396382d7e108bb9250e7b519b837043a4`. See `Licenses/busybox/LICENSE`, `AUTHORS`, `src/ports/busybox-tools` and `scripts/prepare-busybox-tools.py`. | BusyBox contributors; Rob Sullivan; Manuel Novoa III; Sterling Huxley; Michiel Huisjes, Prentice Hall; Erik Andersen |
| BusyBox diff | BusyBox 1.37.0, derived from OpenBSD diff. Matheus Izvekov, Robert Sullivan and Todd C. Miller (GPL-2.0-or-later), with Denys Vlasenko's isqrt (GPL-2.0-only). Distributed under GPL-2.0-only. The pinned archive above supplies editors/diff.c, libbb and their original notices. [Build adaptations](scripts/prepare-diff.py) provide HFS file input, error handling and cooperative polling. | diff - BusyBox and OpenBSD contributors; Matheus Izvekov, Robert Sullivan; Todd C. Miller, Denys Vlasenko |
| tar | [Clarice tar](src/ports/tar/tar.c) adapts the USTAR header and checksum from [microtar](https://github.com/rxi/microtar/tree/27076e1b9290e9c7842bb7890a54fcf172406c84), [MIT licence](licenses/microtar.txt). Clarice supplies HFS traversal, staging and command handling. | tar - rxi (microtar) and Clarice contributors |
| Script editor and buffered replacement | [ed and sponge](src/ports/editor/) adapt sbase c546c3a5724c81cee9a11d816a38ccdf17472129 ([licence](src/ports/editor/LICENSE)). Clarice adds HFS save guards and in-memory scratch. The editor uses the existing OpenBSD regex port. | ed and sponge - sbase contributors |
| Byte filters | [Source](src/ports/bytes/) adapts Toybox xxd by The Android Open Source Project at 6a0c0ef5eeb2c43e4feef9781398c1718b8bddcb ([0BSD](licenses/toybox-rev.txt)) and OpenBSD vis, foldit, vis.h and libc vis/unvis at 692afb53157cd7bcaf79c14d4283029b414dcbb2 ([notices](licenses/bsd-vis.txt)). Clarice supplies CLI adapters, checked plain hex and escape decoding, byte limits and explicit new-file output. Uses the existing newlib getopt and sbase strtonum. | xxd - Android Open Source Project and Toybox contributors; vis and unvis - OpenBSD contributors and UC Regents |
| Numeric tools | [Port source](src/ports/numbers/). The seq integer path adapts [Toybox seq.c](https://github.com/landley/toybox/tree/6a0c0ef5eeb2c43e4feef9781398c1718b8bddcb/toys) by Rob Landley under the [Toybox licence](licenses/toybox-rev.txt). Decimal sequencing, dc and cal adapt [sbase](https://git.suckless.org/sbase/) at c546c3a5724c81cee9a11d816a38ccdf17472129 under the [MIT licence](src/vendor/sbase/LICENSE). The cal day count follows BusyBox 1.37.0 util-linux/cal.c under [GPL-2.0-or-later](licenses/busybox/LICENSE) with the [Regents notice](licenses/bsd-cal.txt). The [OpenBSD expr](https://github.com/openbsd/src/blob/692afb53157cd7bcaf79c14d4283029b414dcbb2/usr.bin/expr/expr.c) source by J.T. Conklin is public domain. | Numeric tools - Rob Landley, sbase contributors, J.T. Conklin, BusyBox, Kim Letkeman and UC Regents |
| Text filters | [Port source](src/ports/formatters/) adapts fold, expand, unexpand and nl from [sbase](https://git.suckless.org/sbase/) at c546c3a5724c81cee9a11d816a38ccdf17472129 under the [MIT licence](src/vendor/sbase/LICENSE). The expand span path follows BusyBox 1.37.0 coreutils/expand.c by David MacKenzie, Free Software Foundation, [GPL-2.0-or-later](licenses/busybox/LICENSE). The [Toybox rev](https://github.com/landley/toybox/blob/6a0c0ef5eeb2c43e4feef9781398c1718b8bddcb/toys/other/rev.c) adaptation retains the [0BSD notice](licenses/toybox-rev.txt). | Text filters - sbase contributors, David MacKenzie, FSF and Elie De Brauwer |
| comm, join and paste | [sbase](https://git.suckless.org/sbase/) comm.c, join.c and paste.c at c546c3a5724c81cee9a11d816a38ccdf17472129, [MIT](src/vendor/sbase/LICENSE). [Port source](src/ports/columns/) adapts the merge and separator handling to checked, byte-preserving CLX streams. | comm, join and paste - sbase contributors |
| base64, uuencode and uudecode | [FreeBSD bintrans](https://github.com/freebsd/freebsd-src/tree/7aa01f3699150a4116fd3118346ed6bed52653c5/usr.bin/bintrans) block encoding and wrapping adapted under the [UC Regents BSD notice](licenses/freebsd-uuencode.txt). The encoding tables and encoder are from BusyBox 1.37.0 libbb/uuencode.c (Glenn McGrath, Rob Landley and Denys Vlasenko, GPL-2.0-or-later). The adapted decoding table and byte assembly come from [sbase uudecode.c](https://git.suckless.org/sbase/file/uudecode.c.html) at c546c3a5724c81cee9a11d816a38ccdf17472129 under the [sbase licence](src/vendor/sbase/LICENSE). [Port source](src/ports/encoding/) distributed under GPL-2.0-only. | Encoding - FreeBSD and UC Regents; BusyBox and sbase contributors; Glenn McGrath, Rob Landley, Denys Vlasenko |
| NetBSD patch | [NetBSD usr.bin/patch](https://github.com/NetBSD/src/tree/2d14a5ac52347c15248c19373f50b36d52ef8cf4/usr.bin/patch), pch.c 1.34 and patch.c 1.35. Larry Wall, with contributions by Marc Espie. [Adapted unified hunk reader and matching](src/ports/netbsd-patch/patch.c) for streaming to a single staged file. [Redistribution notice](licenses/netbsd-patch.txt). | patch - NetBSD, Larry Wall and Marc Espie |
| BusyBox strings, byte inspection | Tito Ragusa (2003), GPL-2.0-or-later; the selected BusyBox 1.37.0 applet and existing Clarice adapters are combined under GPL-2.0-only. The pinned archive is identified above; original source notices and separable adaptations are described in `src/ports/busybox-strings/UPSTREAM.md`. | strings - byte inspection; BusyBox - Tito Ragusa and contributors |
| BusyBox hexdump | BusyBox 1.37.0 contributors and the Regents of the University of California. Combined under GPL-2.0-only. See [source adaptations and BSD notice](src/ports/busybox-hexdump/UPSTREAM.md). | hexdump - BusyBox contributors; UC Regents |
| zlib 1.4 | [gzip and gunzip](src/ports/gzip.c) use [zlib](https://github.com/madler/zlib/releases/tag/v1.4) by Jean-loup Gailly and Mark Adler, copyright 1995–2026, under the [zlib licence](licenses/zlib.txt). The [build script](scripts/build-gzip.sh) verifies the archive by SHA-256 and compiles the unmodified codec with Z_SOLO. Include the original archive with corresponding source. | zlib - Jean-loup Gailly and Mark Adler |
| NetBSD sort | [NetBSD src](https://github.com/NetBSD/src/tree/2d14a5ac52347c15248c19373f50b36d52ef8cf4/usr.bin/sort). The NetBSD Foundation, the Regents of the University of California and contributors including Peter McIlroy, Dan Bernstein, Ben Harris, Jaromir Dolecek and the per-file authors retained in `src/vendor/netbsd-sort`. Standard sort uses the BSD-licensed radix/merge implementation at revision `2d14a5ac52347c15248c19373f50b36d52ef8cf4`. Original notices are in `Licenses/netbsd-sort.txt`; separable adapters are in `src/ports/netbsd-sort`. | NetBSD sort; NetBSD Foundation and UC Regents; Peter McIlroy, Dan Bernstein; Ben Harris, Jaromir Dolecek; and contributors |
| sbase | [sbase](https://git.suckless.org/sbase/) contributors, MIT/X with additional ISC and BSD file terms. Its UTF routines credit Connor Lane Smith and Laslo Hunhold. The Berkeley queue macros retain the Regents’ three-clause notice. Provides grep, sed, head, tail, cut, uniq, tee, basename, dirname, cmp, cksum, sleep, printenv, mktemp and dd. The wc, tr and sort comparison ports remain available in development builds. Revision `c546c3a5724c81cee9a11d816a38ccdf17472129`. Preparation and Macintosh adapters are in `scripts/` and `src/ports/`. The bundled ISC strtonum notice credits Ted Unangst and Todd Miller; additional per-file notices are preserved in the kit. | sbase contributors; Connor Lane Smith, Laslo Hunhold; Ted Unangst, Todd Miller; UC Regents |
| musl regex and fnmatch | [musl](https://git.musl-libc.org/cgit/musl/) (MIT), Rich Felker and contributors, with Ville Laurikari's BSD-2-Clause TRE-derived regex; retained notices for each snapshot. Regex supports the sbase ports; the byte-oriented fnmatch adaptation serves native file inspection/traversal. See the two musl copyright files and `src/vendor/USERLAND-SOURCES.json`. | musl and TRE; Rich Felker and contributors; Ville Laurikari |
| One True Awk | [One True Awk](https://github.com/onetrueawk/awk), Lucent Technologies (1997), under its permissive notice. The [pinned upstream README](https://github.com/onetrueawk/awk/blob/72e9b56caddb4a6f8d1405315a5183c26b8650a4/README.md) identifies Al Aho, Brian Kernighan and Peter Weinberger as authors of the book describing this implementation; the retained source copyright is Lucent Technologies. Revision `72e9b56caddb4a6f8d1405315a5183c26b8650a4`. Preparation and Macintosh runtime are in `scripts/prepare-awk.py` and `src/ports/awk-runtime.c`. | One True Awk; Al Aho, Brian Kernighan; Peter Weinberger; Lucent Technologies and contributors |
| mrsh | [mrsh](https://github.com/emersion/mrsh), emersion and contributors, MIT, revision `4c81598721bc5eeb28f9faa818b3102d0471b7f6`. Parser and AST are adapted; shell execution is Clarice's Macintosh implementation. | mrsh; emersion and contributors |
| E-Kermit 1.8 | [E-Kermit](https://www.kermitproject.org/ek.html) 1.8 by Frank da Cruz and the Trustees of Columbia University, revised three-clause BSD. Original notices and sources are in `src/ports/ekermit/upstream`. | E-Kermit; Frank da Cruz; Trustees of Columbia University |
| Macinclaude MacTCP adapter | [Macinclaude](https://github.com/bdecrem/Macinclaude), Bart Decrem, MIT, revision `f4b06160b186c95f0ebc234214fe916ae2b463b9`. Provenance and changes in `src/commands/vendor/mactcp`. | Macinclaude; Bart Decrem |
| libtelnet | [libtelnet](https://github.com/seanmiddleditch/libtelnet), revision `5f5ecee776b9bdaa4e981e5f807079a9c79d633e`. Sean Middleditch and Jack Kelly signed the public-domain dedication. Credits in `src/commands/vendor/libtelnet`. Used with the native transport and terminal adapter. | libtelnet; Sean Middleditch, Jack Kelly |
| picohttpparser | [picohttpparser](https://github.com/h2o/picohttpparser), Kazuho Oku, Tokuhiro Matsuno, Daisuke Murase and Shigeo Mitsunari, MIT option, revision `dd573d8fa9264c646a400e96ce9f07dea6f156e4`. HTTP parsing in wget and the updater. | picohttpparser; Kazuho Oku, Tokuhiro Matsuno; Daisuke Murase, Shigeo Mitsunari |
| OpenBSD regex | The native BusyBox pager, nl and expr use the BSD-licensed engine in OpenBSD src revision `692afb53157cd7bcaf79c14d4283029b414dcbb2`. The sources retain Henry Spencer and the Regents of the University of California's per-file notices. See `licenses/openbsd-regex.txt` and `src/ports/busybox-less/README.md`. | OpenBSD regex; Henry Spencer; UC Regents and contributors |
| newlib getopt | [newlib getopt](src/vendor/newlib-getopt/SOURCE.json), Gregory Pietsch, revision `1b7c72fdcc4bde7520407d2d3364146f04fb8312`, public-domain notice preserved in the original source and the kit. Used by the BusyBox tools and NetBSD sort. | newlib getopt; Gregory Pietsch |
| Macintosh toolchain | Retro68 by Wolfgang Thaller and contributors, GPL-3.0-or-later with GCC Runtime Library Exception 3.1 where marked; Multiversal MIT; GCC runtime exception; individual newlib notices. The pinned image digest is in `scripts/build.sh`. The pinned Retro68/Multiversal source revisions are listed under Build-only tools below. Runtime sources and original notices are required for the corresponding binary source companion. | Macintosh runtime support; Retro68 - Wolfgang Thaller; and contributors; Multiversal, GCC and newlib |
| GNU Bison parser skeleton | Free Software Foundation; GNU Bison 2.3 generated awk parser skeleton, with the parser-output exception detailed below. | GNU Bison parser skeleton; Free Software Foundation |
| Unicode Character Database | Unicode 15.0.0 data used by the sbase rune tables, with reproduction inputs and terms detailed below. | Unicode Character Database; Unicode, Inc. |
| fastpbkdf2, Telnet and serial services | Joseph Birr-Pixton; CC0-1.0 and source provenance below. | fastpbkdf2 - Telnet and serial services; Joseph Birr-Pixton |
| macarchive, archive tool | Robert Leslie's hfsutils and the UC Regents' Berkeley compress decoder; source terms below. | macarchive - archive tool; hfsutils - Robert Leslie; Berkeley compress - UC Regents |
| ArchiveWorker and ArchiveWorker1M | MacExtract v0.48.0 by the MacExtract authors (0BSD), with zlib 1.3.1 by Jean-loup Gailly and Mark Adler. See the archive notices below. | ArchiveWorker and ArchiveWorker1M; MacExtract authors; zlib - Jean-loup Gailly and Mark Adler |
| Peeler archive decoders | Method 13 and Compact Pro code by pappadf (MIT). | Peeler - pappadf |
| MacRoman character mapping | ICU 75.1 mapping data from the Unicode Consortium. See the licence below. | MacRoman mapping - ICU, Unicode, Inc. |

The generated awk parser includes the Free Software Foundation's GNU Bison 2.3
skeleton, GPL-2.0-or-later with its parser-output exception. The grammar,
generated parser, exception and table generator are in `src/vendor/awk/`.
The sbase rune tables incorporate Unicode Character Database data. Unicode
15.0.0 and the pinned sbase `libutf/mkrunetype.awk` reproduce the tables.
The corresponding-source companion includes those inputs. [Unicode 15.0.0](https://www.unicode.org/versions/Unicode15.0.0/)

The BusyBox vi adapter includes libbb read code credited to Erik Andersen
and a Free Software Foundation memrchr excerpt from libbb/platform.c.
Clarice's BusyBox configuration and patch are under `src/ports/busybox/`,
with the selected-source preparations under `scripts/`. The BusyBox applets,
their linked adapters and the GPLv2 Core can be supplied together under
GPLv2 while preserving each component's notices. The CLX file boundary
does not grant a licensing exception.

Full TRE, UTF, queue, Bison and BusyBox excerpt notices accompany the kit in
`Licenses/selected-source-notices.txt`. Unicode data terms are in
`Licenses/Unicode-Data.txt`.

The Telnet service and FTP server link libtelnet. The
FTP server also uses the existing updater's public-domain SHA-256 code for its
in-memory credential comparison. The Telnet and serial
services both use Joseph Birr-Pixton's
[fastpbkdf2](https://github.com/ctz/fastpbkdf2) HMAC/PBKDF2 adaptation (CC0-1.0).
The bundled original C file and licence match
[upstream commit `bb9c8af`](https://github.com/ctz/fastpbkdf2/tree/bb9c8af4fe8adbfa6a1a770d369c6653c65f9240)
byte for byte. Five upstream commits contain the same pair, so the exact
checkout used for the import remains unknown. The SHA-256 in
`src/update/vendor/` comes from the pinned sbase source and carries a public-domain
notice without a named author. The service sources and CC0 dedication are in
`src/commands/remote/`. The standard kit uses installed Macintosh fonts and
includes neither font data nor the operating system or drivers.

## Build-only tools

| Component | Attribution and terms | About credit |
| --- | --- | --- |
| Host StuffIt packager | Ken McLeod and contributors; BSD terms, pinned source below. | Host StuffIt packager; Ken McLeod and contributors |

The compiler and host archivers run at build time. The binaries include selected
Retro68 startup code, GCC libgcc, newlib libc/libm and Multiversal interface
glue. Retro68 and Multiversal sources are pinned at
`2aa5c87e88771c6057f52bf830af9d440a5e4e36` and
`580f3309649ad4c788c048be3dff2416d7ba49f3` respectively. The companion
carries their build machinery, newlib per-file terms and applicable runtime
exceptions. The [host sit packager](https://github.com/thecloudexpanse/sit/tree/821ae5ea6d0c76ab83ac0942e12f398aa5944250)
(Ken McLeod and contributors, BSD terms) is for legacy StuffIt packaging.
The standard 0.9.0 installer uses MacBinary II.

Original Clarice contributions are GPL-2.0-only within the scope of
[the owner's grant](licenses/Clarice-GPL-2.0-only.txt). For binary downloads,
offer the exact source companion and notices alongside each installer and updater.
For offline redistribution, include them on the same medium. The updater USTAR
is an installation payload. Its separate distribution materials carry the notices.
See [LICENSING-DECISIONS.md](LICENSING-DECISIONS.md) and [LICENSE](LICENSE).

The macarchive command uses Robert Leslie's hfsutils BinHex decoder
under GPL-2.0-or-later and the Berkeley compress decoder under BSD-3-Clause.
The decoder sources retain their notices. The BSD notices must accompany binary
redistributions. [Selected sources and adaptations](src/ports/macarchive/UPSTREAM.md).

The macarchive command also uses adapted Peeler method 13 and
Compact Pro code by pappadf, copyright 2026, under the
[MIT licence](src/ports/macarchive/peeler.LICENSE). Retain its notice with the package.

Both standard MultiFinder ArchiveWorker applications use the [MacExtract v0.48.0
engine](src/ports/macarchive/UPSTREAM.md#archiveworker-for-multifinder)
by the MacExtract authors under [0BSD](src/vendor/macextract/LICENSE)
and zlib 1.3.1 by Jean-loup Gailly and Mark Adler under the
[zlib licence](src/vendor/macextract/third_party/zlib/LICENSE). The
[upstream notice](src/vendor/macextract/NOTICE) records provenance and
exclusions. The helper omits the SpaceSaver dictionary and Apple art.
Keep the helper's notices and matching source with any redistribution.

The macroman command uses the round-trip entries in ICU 75.1’s
`macos-0_2-10.2.ucm` and the existing sbase rune routines. Clarice restores
the pre-Mac OS 8.5 currency-sign mapping. The table’s source and licence are
in `src/vendor/macroman-LICENSE.txt`.
