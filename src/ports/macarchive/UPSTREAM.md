# macarchive sources

StuffIt method 2 uses the 14-bit block-mode decoder in [zopen.c](https://github.com/thecloudexpanse/sit/blob/821ae5ea6d0c76ab83ac0942e12f398aa5944250/zopen.c), from thecloudexpanse/sit revision `821ae5ea6d0c76ab83ac0942e12f398aa5944250`. The file carries the Regents of the University of California's BSD-3-Clause notice. zopen.h retains its own BSD notice. The calling adapter supplies a bounded stream, rejects invalid initial codes and supplies the omitted compress header. Compression is excluded from the linked command.

BinHex 4 decoding uses Robert Leslie's [hfsutils 3.2.6](https://deb.debian.org/debian/pool/main/h/hfsutils/hfsutils_3.2.6.orig.tar.gz), source archive SHA-256 `bc9d22d6d252b920ec9cdf18e00b7655a6189b3f34f42e58d5bb152957289840`. Its file headers grant GPL-2.0-or-later. The native adapter owns the input stream and preserves the upstream header and fork CRC checks, RLE decoding and alphabet. Encoding and the Unix descriptor entry points are excluded from the linked command. Clarice uses the GPLv2 option.

The optional command's HFS staging, MacBinary framing and SIT v1 entry reader are Clarice code. Header integers and the MacBinary header CRC reuse the updater's existing primitives. The optional command does not extend the updater's accepted package formats.

## StuffIt 5

Clarice's StuffIt 5 reader and Arsenic decoder are independent implementations.
The format references are the [StuffIt 5 format notes](https://github.com/MacPaw/XADMaster/wiki/StuffIt5Format),
[the archive field tables in psx-spx](https://psx-spx.consoledev.net/dev/ps1/cdr/cdromfileformats/compression/#stuffit-5-sit-macintosh-windows-1997-big-endian),
and [Matthew Russotto's description of Arsenic](https://github.com/MacPaw/XADMaster/wiki/StuffItArsenicAlgorithm),
including the published clarification about runs across blocks. Retained
MacsBug 6.2.2 and MR-MacsBug archives establish the archive and entry header CRC
coverage and exercise the decoder against independently extracted fork bytes.
The filename conversion uses the MacRoman character mapping. MacExtract code,
tests and assets are outside this implementation.

The supported subset is single-volume, unencrypted Macintosh entries with
stored or non-randomized Arsenic forks. The Arsenic stream verifies its own
expanded CRC-32. Clarice uses a bounded input stream and releases the inverse
transform tables between forks. No StuffIt 5 code is linked into the Core or
updater.
