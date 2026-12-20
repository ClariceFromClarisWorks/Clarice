# Standard hexdump command

This port combines BusyBox 1.37.0 with the Clarice runtime under
[GPL-2.0-only](../../../LICENSE). Keep the per-file notices. When distributing
a binary, include the notices below, the licence and the corresponding source
and build scripts.

[Source preparation](../../../scripts/prepare-busybox-source.py) verifies
`busybox-1.37.0.tar.bz2` (SHA-256
`3311dff32e746499f4df0d5df04d7eb396382d7e108bb9250e7b519b837043a4`).
The upstream tree in `work/busybox/busybox-1.37.0` contains LICENSE and
AUTHORS. The [adapter](../../../scripts/prepare-busybox-hexdump.py) generates
marked copies of `util-linux/hexdump.c`, `libbb/dump.c` and `include/dump.h`.
It restricts formats, adapts offsets and word conversion to the 68000, and
uses [Clarice input](input.inc). For complete rows in the default and single
`-C` formats, [Clarice row formatting](rows.h) replaces individual conversions.
BusyBox handles partial rows, other formats and the final offset. Both upstream
C files carry GPL v2 or later notices.
The build also links Manuel Novoa III's unmodified `libbb/skip_whitespace.c`
(GPL v2 or later), Gregory Pietsch's public-domain newlib getopt and
[Clarice's port adapters](../../../THIRD_PARTY.md).

## University of California notice from libbb/dump.c

```
/*
 * Copyright (c) 1989 The Regents of the University of California.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ''AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */
```
