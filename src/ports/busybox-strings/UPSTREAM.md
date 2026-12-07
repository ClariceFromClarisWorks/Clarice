# Optional BusyBox strings for Clarice

This package builds the genuine BusyBox 1.37.0 `miscutils/strings.c` applet,
Copyright 2003 Tito Ragusa. Its original GPL-2.0-or-later notice is retained.
The selected BusyBox library code, Clarice adapters and combined package are
distributed under GPL-2.0-only, with the original per-file notices preserved.
See the repository licence inventory and upstream `LICENSE` and `AUTHORS`.

The shared source preparer verifies the BusyBox 1.37.0 archive SHA-256
`3311dff32e746499f4df0d5df04d7eb396382d7e108bb9250e7b519b837043a4`.
`scripts/prepare-busybox-strings.py` separately verifies the unmodified applet
SHA-256 `71fe1fcdfb19da2d8709fcc704b19a291fb5c92281ae9118273b803eddf87b70`
before staging its explicitly marked changes under `work/`:

- Include `extra.h` to reuse the existing checked decimal-conversion boundary,
  preserving upstream's initial-digit rule and saved errno on successful input.
- Calculate the minimum-length buffer size as `(size_t)n + 1`, avoiding signed
  overflow at the upstream `INT_MAX` argument boundary.
- Do not increment the byte offset at EOF. Refuse input beyond the native signed
  32-bit offset range instead of overflowing the counter.

The upstream scanner, ASCII/tab classification, options, run buffering and
output formatting remain intact. The separate entry point supplies exact help
and version text and copies arguments before upstream parsing mutates them.
The source preparer also stages Gregory Pietsch's public-domain newlib option
parser, pinned at `src/vendor/newlib-getopt/getopt.c`
(original SHA-256
`2399ee8333cde616dae0344ec2cf373bb350a32d0e2b19b3f8045412b97a1a15`),
using the existing qualified `scripts/prepare-userland-getopt.py` adapter.
It treats a lone `-` as an operand, preventing a read past the option string's
terminator while preserving normal option permutation. Its corresponding
lone-`+` correction applies only to the unused `getopt_long_only` entry point.
Original notices remain in the staged file; shared vendored source and provenance
are unchanged, and this package adds no second parser patch implementation.
The established BusyBox platform and invocation runtime supply standard streams,
read-only file opens, allocation, errors, cancellation and cleanup. They are
unchanged. Existing buffered reads and writes service events; there is no added
per-byte event check, resident cache or retained allocation.

Whole-input scanning is the default; `-a` is accepted with the same meaning.
There is no executable-section, resource-fork or Unicode decoding. `-n` accepts
1 through 2147483647, subject to actual application-memory admission. The applet
retains `LEN + 1` bytes, its short offset-format string and copied arguments,
in addition to the existing runtime and stream buffers. Long printable runs
are streamed without growing that buffer. All storage belongs to the invocation.
Each input may contain at most 2147483647 bytes; an error after output has begun
may leave partial output. Files named `-` select stdin. No operands also select
stdin; upstream's `-f` labels for these two forms remain distinct.

Build with `sh scripts/build-busybox-strings.sh`. It uses the pinned ordinary
68000 toolchain and emits `work/busybox-strings/strings.clx` plus an optional
package directory. It does not alter the standard command inventory. The CLX
declares the same existing runtime 1.9 floor as the current BusyBox tools,
with no new Core imports or ABI changes. Binary distribution also requires the
corresponding source and notices described in the repository's licensing and
packaging policy.
