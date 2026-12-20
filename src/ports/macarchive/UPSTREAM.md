# macarchive sources

StuffIt method 2 uses the 14-bit block-mode decoder in [zopen.c](https://github.com/thecloudexpanse/sit/blob/821ae5ea6d0c76ab83ac0942e12f398aa5944250/zopen.c), from thecloudexpanse/sit revision `821ae5ea6d0c76ab83ac0942e12f398aa5944250`. The file carries the Regents of the University of California's BSD-3-Clause notice. zopen.h retains its own BSD notice. The calling adapter supplies a bounded stream, rejects invalid initial codes and supplies the omitted compress header. Compression is excluded from the linked command.

BinHex 4 decoding uses Robert Leslie's [hfsutils 3.2.6](https://deb.debian.org/debian/pool/main/h/hfsutils/hfsutils_3.2.6.orig.tar.gz), source archive SHA-256 `bc9d22d6d252b920ec9cdf18e00b7655a6189b3f34f42e58d5bb152957289840`. Its file headers grant GPL-2.0-or-later. The native adapter owns the input stream and preserves the upstream header and fork CRC checks, RLE decoding and alphabet. Encoding and the Unix descriptor entry points are excluded from the linked command. Clarice uses the GPLv2 option.

The command's HFS staging, MacBinary framing and SIT v1 entry reader are Clarice code. Header integers and the MacBinary header CRC reuse the updater's existing primitives. The command does not extend the updater's accepted package formats.

## StuffIt 5

Clarice's StuffIt 5 reader and Arsenic decoder are independent implementations.
The format references are the [StuffIt 5 format notes](https://github.com/MacPaw/XADMaster/wiki/StuffIt5Format),
[the archive field tables in psx-spx](https://psx-spx.consoledev.net/dev/ps1/cdr/cdromfileformats/compression/#stuffit-5-sit-macintosh-windows-1997-big-endian),
and [Matthew Russotto's description of Arsenic](https://github.com/MacPaw/XADMaster/wiki/StuffItArsenicAlgorithm),
including the published clarification about runs across blocks.
Filenames use the MacRoman character mapping.

The supported subset is single-volume, unencrypted Macintosh entries with
stored or non-randomized Arsenic forks. The Arsenic stream verifies its own
expanded CRC-32. Clarice uses 17-bit links for up to 131,072 rows and a
combined symbol and 24-bit link for larger tables. When the table cannot
be allocated safely, Clarice replays the arithmetic stream to
build an inverse transform index based on the Elias–Fano representation
described in [Quasi-Succinct Indices](https://vigna.di.unimi.it/ftp/papers/QuasiSuccinctIndices.pdf).
The compact index replaces the wide row table without a temporary disk file.
Clarice releases the index between blocks. No StuffIt 5 code is linked into the
Core or updater.

## StuffIt v2 and Compact Pro decoders

The macarchive command uses [Peeler](https://github.com/pappadf/peeler/tree/855e3fab0f038da282700742818f6c7c43a2c59f)
at 855e3fab0f038da282700742818f6c7c43a2c59f, copyright 2026 pappadf,
under the [MIT licence](peeler.LICENSE). The method 13 and Compact Pro
adaptations retain the decoder tables and streaming algorithms. Clarice
supplies bounded input, per-fork allocation, CRC checks, cancellation and
HFS staging. No Peeler code is used for StuffIt 5 or by the updater.

## ArchiveWorker for MultiFinder

The decoder in this separate Macintosh application is adapted from
[uzTools/MacExtract v0.48.0](https://github.com/uzTools/MacExtract/tree/fd7eac44cd1abdf09d8311228a1a13ec146e5c98),
commit `fd7eac44cd1abdf09d8311228a1a13ec146e5c98`.
Copyright (C) 2026 by the MacExtract authors. The original engine is
[0BSD](../../vendor/macextract/LICENSE). See the upstream
[provenance and exceptions](../../vendor/macextract/NOTICE).
The unmodified inflate subset of zlib 1.3.1 by Jean-loup Gailly and Mark Adler
retains the [zlib licence](../../vendor/macextract/third_party/zlib/LICENSE).
Preserve both licence files, the upstream NOTICE and the original source headers.

Clarice supplies the application, request and reply handling, cooperative
event processing, progress, cancellation and HFS output. The engine is
compiled directly for 68000 without MacExtract's user interface or overlays.
The selected format table in `unc_formats.h` omits SpaceSaver and StuffIt 5.
The classic reader in `fmt_sit.c` omits its call to the Arsenic decoder and
`unc_crypt.c` omits the StuffIt 5 key routine. The final blank line was removed from
`fmt_dd_probe.c` and `unc_implode.c`. The original Clarice StuffIt 5 implementation remains on the standard command path. The helper contains
neither Aladdin's SpaceSaver dictionary nor Apple's floppy and folder art.
The upstream NOTICE covers the original project, including material omitted
here. Clarice's own code remains GPL-2.0-only.

Both helper sizes limit the allocation in
`fmt_nufx_bz2.c` to the maximum RLE representation of the declared NuFX
thread length. The BZip2 level ceiling and output checks still apply.
