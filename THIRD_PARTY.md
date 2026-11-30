# Clarice 0.6.0 attribution and redistribution

Distribution for release 0.6.0, accepted build 2026111986.
The installed inventory is defined by `src/standard-commands.inc` and
the release manifest. Retained research source and optional tools have
separate terms.

## In the installer kit

| Component | Attribution and terms |
| --- | --- |
| BusyBox 1.37.0 | BusyBox contributors. Standard **wc, tr and vi** with their selected libbb code are distributed under GPL-2.0-only. Upstream archive SHA-256 `3311dff32e746499f4df0d5df04d7eb396382d7e108bb9250e7b519b837043a4`. See `Licenses/busybox/LICENSE`, `AUTHORS`, `src/ports/busybox-tools` and `scripts/prepare-busybox-tools.py`. |
| NetBSD sort | The NetBSD Foundation, University of California, Berkeley, Peter McIlroy, Ben Harris, Jaromir Dolecek and the per-file authors retained in `src/vendor/netbsd-sort`. Standard sort uses the BSD-licensed radix/merge implementation at revision `2d14a5ac52347c15248c19373f50b36d52ef8cf4`. Original notices are in `Licenses/netbsd-sort.txt`; separable adapters are in `src/ports/netbsd-sort`. |
| sbase | suckless developers and per-file authors, MIT/ISC and retained file notices. Provides grep, sed, head, tail, cut, uniq, tee, basename, dirname, cmp, cksum, sleep, printenv, mktemp and dd, plus the explicit wc-sbase, tr-sbase and sort-sbase alternatives. Revision `c546c3a5724c81cee9a11d816a38ccdf17472129`. Preparation and Macintosh adapters are in `scripts/` and `src/ports/`. The bundled ISC strtonum notice credits Ted Unangst and Todd Miller; additional per-file notices are preserved in the kit. |
| musl regex and fnmatch | Rich Felker and contributors, with Ville Laurikari's TRE-derived regex; retained notices for each snapshot. Regex supports the sbase ports; the byte-oriented fnmatch adaptation serves native file inspection/traversal. See the two musl copyright files and `src/vendor/USERLAND-SOURCES.json`. |
| One True Awk | Lucent Technologies and authors listed in `src/vendor/awk`. Revision `72e9b56caddb4a6f8d1405315a5183c26b8650a4`. Preparation and Macintosh runtime are in `scripts/prepare-awk.py` and `src/ports/awk-runtime.c`. |
| mrsh | emersion and contributors, MIT, revision `4c81598721bc5eeb28f9faa818b3102d0471b7f6`. Parser and AST are adapted; shell execution is Clarice's Macintosh implementation. |
| E-Kermit 1.8 | Frank da Cruz and the Trustees of Columbia University, revised three-clause BSD. Original notices and sources are in `src/ports/ekermit/upstream`. |
| Macinclaude MacTCP adapter | Bart Decrem, MIT. Provenance and changes in `src/commands/vendor/mactcp`. |
| libtelnet | Sean Middleditch and contributors, public-domain dedication and authors in `src/commands/vendor/libtelnet`. Used with the native transport and terminal adapter. |
| picohttpparser | Tokuhiro Matsuno, Kazuho Oku and contributors, MIT option, revision `dd573d8fa9264c646a400e96ce9f07dea6f156e4`. HTTP parsing in wget and the updater. |
| newlib getopt | Gregory Pietsch, public-domain notice preserved in the original source and the kit. Used by BusyBox ports. |
| Macintosh toolchain | Retro68 by Wolfgang Thaller and contributors, GPL-3.0-or-later with GCC Runtime Library Exception 3.1 where marked; Multiversal MIT; GCC runtime exception; individual newlib notices. The pinned image digest is in `scripts/build.sh`. README.md records the pinned Retro68/Multiversal source revisions. Runtime sources and original notices are required for the corresponding binary source companion. |

Notice filenames in the kit are under `Licenses/`. Upstream headers and source
retain per-file notices. Clarice uses installed Macintosh fonts and bundles no
TrueType font. Optional Telnetd retains Joseph Birr-Pixton's fastpbkdf2 (CC0)
dedication and the public-domain libutil SHA-256 implementation. Its original
notices accompany the adapted source.

Original Clarice contributions are GPL-2.0-only within the authority and scope
specified in `licenses/Clarice-GPL-2.0-only.txt`; third-party code retains its
own terms. See LICENSE and LICENSING-DECISIONS.md. Required copyright notices,
licences and exceptions must accompany redistribution. For GPL binaries, supply
complete matching corresponding source under the applicable licence, including
required upstream and runtime sources. Tests and private engineering records
are not substituted for, or included as, required product source.

The source tree does not include Apple System software, ROMs, drivers or disk
images. Optional nano/ncurses and retired comparison-editor sources are outside
this production build and are maintained privately.
