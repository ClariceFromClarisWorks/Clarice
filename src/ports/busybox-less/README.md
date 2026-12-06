# BusyBox less on Clarice

Genuine BusyBox 1.37.0 `miscutils/less.c` and `libbb/read_key.c` (GPL-2.0-only),
with the existing Clarice BusyBox/runtime bindings. The pinned release archive
and source preparation are shared with the existing BusyBox ports. Original
notices remain in source; `licenses/busybox` applies. Native regex is OpenBSD's
BSD-licensed engine from openbsd/src 692afb53157cd7bcaf79c14d4283029b414dcbb2,
lib/libc/regex; its retained notices are in `licenses/openbsd-regex.txt`.

The adapter opens the existing Core terminal screen, uses real BusyBox key
parsing, and reads keys through `app_screen_read` independently of file/stdin
input. New import requires runtime 1.12. Exit and cancellation restore the
screen via the existing runtime cleanup. The 16-byte key parser state is
command-local; no new resident buffer or renderer is added.

Backward paging retains lines in available command memory. Live resize and
interactive remote-session display are unsupported. Redirected output copies
text without terminal control sequences. Scripted key injection exists only
in host builds with CLARICE_LESS_TEST; it cannot affect normal guest commands.
