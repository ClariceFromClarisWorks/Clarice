# Clarice architecture

Source-grounded at product 137a1ff/build 2026111986, release main 034c113,
30 November 2026. Paths are repository-relative. [Current state](CURRENT-STATE.md)
identifies artifacts. Clarice is Macintosh userland, not a replacement OS or Linux ABI.

## Application, events and memory partition

`src/app.c:main` initialises QuickDraw/fonts/windows/menus/TextEdit/dialogs,
reserves 64 KiB beyond the default stack with SetApplLimit, then grows the heap
through MaxApplZone/MoreMasters. `src/App.r` requests 768 KiB minimum/preferred.
System 6/68000/no-FPU/4 MiB is baseline; single Finder remains supported.

Startup restores the native window and namespace, prepares installed commands,
draws welcome, completes a pending builtin update and runs the profile before
clearing busy. The offline installer has a compile-time `installer_main` entry;
it does not initialise the ordinary namespace before confirmation.

The outer loop polls optional services, replays bounded typeahead, handles up to 32
events, paints damage and uses a six-tick idle WaitNextEvent. `app_yield` is the
busy-command checkpoint: transport-only poll, two-tick throttle, at most 16 events
through zero-sleep WaitNextEvent, bounded paint and activity. Synchronous native
calls and parser/utility work between checkpoints can still stall MultiFinder.
`term_present` paints but deliberately does **not** dispatch events or advance
last_yield. Confusing presentation with service previously caused starvation.

`activity.h`/`activity.inc` implement a one-cell inverse pinwheel after 300 ticks
without output, changing every 30 ticks. Interactive ownership, paging, canonical
reads, background state, dirty/invisible areas can suppress/delay it. It is not an
OS scheduler or a guarantee that the watch cursor appears within a fixed deadline.
Finder activation/exposure/drag/grow and clipping use `handle`/`update`/layout.
`autoKey` shares key processing; new hardware key-repeat behaviour is unqualified.
Experimental 173bbe5 scheduling/CPU limiting is not production.

## Shell, parser and streams

`src/shell.c:shell_run` and `src/sh.inc` combine genuine mrsh parser/AST
(`src/vendor/mrsh`) with Clarice's execution adapter. `shell-env.inc`,
`shell-read.inc`, `shell-printf.inc` supply shared variables/read/formatting.
HOME defaults to exactly `/home`; cwd and exported state remain explicit.
The former 16-variable and 8 KiB-script claims are obsolete. Storage grows on demand;
source/execution depth guards and finite stack remain.

Small simple literals/argv avoid temporary expansion copies. Large owned top-level
statement lists release completed statements; reusable function/compound bodies
keep their lifetimes. Snapshot restoration must not allocate on an error path.
Parser/AST constructors propagate OOM; available-memory preflight is not a proof
that unchecked constructors or recursion are safe.

Finite `sh_pipeline` execution uses sequential native HFS spools, not live IPC.
Redirection order, EOF, statuses and cancellation are tested. Global native stream
refs are saved/restored. Data append uses PBWriteSync/fsFromLEOF **per write**,
not a one-time seek (`src/port-files.inc`). No general Unix subprocess model,
PTYs/jobs or asynchronous signal delivery exists. Awk `system/popen/pclose`
explicitly fail in `src/ports/awk-runtime.c` rather than pretending success.

## CLX loading and execution

`src/module.inc:module_load_selected_source` reads CLX1 legacy format 1 and
requirement-bearing format 2. Host contract is 1.11 with capability checks;
`scripts/pack-command.py` packs code/data, imports and relocations.
`src/clx-imports.inc` exposes pinned C function/data bindings. Utilities execute
synchronously in Core's address space, sharing stack/libc/Toolbox/globals.
Independent installation is not process isolation or a stable general-purpose SDK.

The loader bounds header/image/metadata/CPU requirements, checks payload and
receipts, resolves imports and validates all relocation sites. The accepted
two-pass C relocation walk validates the **entire table before any image patch**.
68000 endian/alignment-safe accessors remain. Selected native pathname/catalog/
volume results are reused only within one operation; no event yield separates
selection from its open, and no persistent path cache is introduced.

`clx-record.inc` binds installed-fast receipts to native identity/metadata.
First/unmatched/strict launches keep full checks. Matching receipts still require
structure/import/relocation checks and pre/post open FCB/catalog identity checks.
Revocation failure disables the fast route. Check-only/install paths retain their
policy. Metadata and command file are released before entry where appropriate;
image and temporary metadata are separate native allocations. The argv pointer
vector is copied because upstream can reorder it; caller string ownership remains.

Status 126 means rejected/unavailable execution, 127 lookup failure, 130 cooperative
cancellation. Runtime cleanup restores streams/screen/abort state and ordinary
images unload. Embedded builtin updater CLXU is locked/relocated in its resource
then released by `self-update.inc`, not permanently resident. A successfully
registered service explicitly transfers image ownership instead of unloading it.

### Heap ownership

`port-files.inc:cli_alloc` uses `native_heap_room(n,32768,1)` then NewPtr.
`heap-admission.h` may ask the Memory Manager to purge but does not reserve a
permanent arena. Total free recovery headroom and contiguous NewPtr success are
separate checks. There is **no current universal 96 KiB command-allocation cap**.
Shell snapshot paths also retain their coded 64 KiB headroom checks; these do not
prove arbitrary stack safety.

`src/ports/runtime.c`, `alloc-pages.inc` own command allocations, small pages,
bounded invocation-local regex spares, streams/descriptors and temporary files.
The setjmp/longjmp exit/cancel boundary flushes/closes/frees before returning.
Newlib's bounded reusable FILE pool is prepared before command images to reduce
fragmentation. Native/libc/Toolbox retained capacity, image, metadata, stack and
system buffers are outside portable allocation counts. `remaining=0` is not a
whole-system leak or fragmentation proof.

## Terminal, input, fonts and vi

`app.c` owns the single fixed-cell model, 1023-byte input, 32/64/128-line retained
history and separate disk command history. `reflow.c` wraps spans;
`prepared-scroll.inc`/`direct-view.inc` reuse prepared rows and moved pixels.
`draw` keeps the large-update compositor/dirty-row fallback. `native-glyphs.inc`,
`glyph-planes.inc`, `kernels.S`, `history-raster-cache.inc` supply measured glyph/
raster paths and derived display caches, not another authoritative text buffer.
Failed cache admission must fall back without consuming recovery headroom.

Accepted phases 1/2 and span-copy resize preserve clipping, cursor, selection,
scrollback and large-update batching. Model agreement must precede pixel reuse;
never remove caret/selection/viewport guards for a faster inner loop. Preferences
and geometry changes retain rollback/safe-save (`preferences-format.h`,
`save_preferences`, `font_layout`). Finder restoration uses actual native regions.

`key`/`execute` distinguish prompt, canonical reads, paging, full-screen ownership,
remote execution and queued typeahead. Queued input is replayed only by the outer
loop, not recursively dispatched while another command owns streams. Pasted
newlines must not submit unexpectedly. Ctrl-W deletes the preceding space-delimited
word; Command-Backspace currently reaches ordinary single-character deletion.
Command-arrow word navigation already exists. Physical repeat latency is separate
from synthetic paced-event/render timings.

`font-preferences.inc` dynamically examines bounded FOND associations, FONT/NFNT
resource existence, RealFont and equal positive CharWidth for ASCII 32..126 at each
plain 6..24-point strike. Names/fixed-width flags alone are insufficient. Preserve
resource lock state and graphics-port font/size/face. Menus belong to the dialog;
discovery/migration occurs when configuring fonts, never in the character/scroll
hot paths. Prefer Monaco 9 when valid; missing/proportional fonts and absent strikes
fall back safely. Snow installed Monaco 9/12, not 11; Courier/Times were absent and
classification of those names is host-fixture evidence only.

`editor-screen.inc` provides local ANSI/grid/input ownership. BusyBox vi 1.37.0
(`src/ports/busybox`) does **not** use ncurses. Its clean-motion shortcut skips
formatting only for proven unchanged text/viewports; edits/exposure/forced redraw
invalidate it. Core cursor-only updates invert old/new cells. Safe save preserves
forks/metadata; unsaved-text recovery is best effort and needs writable storage.
Remote GUI editors and live remote resize are not full PTY capabilities.

## HFS, names and safe files

`namespace.inc:resolve_full/resolve_ex/cli_resolve_info` maps `/` to chosen Clarice
Data and `/mnt/VOLUME` to mounted volumes; `native:` takes colon paths. Slash/
percent and unusual HFS leaves use encoding. Literal catalog dot names must not
be confused with path-navigation components. Ambiguous volume names fail closed;
name alone is not identity. Restore explicit volume reference/parent ID before
PBGetCatInfo calls that overwrite parameters; native leaves are at most 31 bytes.

Clarice links are typed `S6LK/S6UX` HFS files with S 6 L 1 payloads, not OS symlinks.
Removal targets the intended entry, including final links/trailing separators;
directory moves coordinate cwd relocation. `streams.inc`, `port-files.inc`,
`virtual-stream.h` provide data-fork I/O and documented limited devices, not Unix
ownership/permission emulation.

`listing.inc`, `completion.inc`, `catalog-prefix.h`, `commands/inspect.c` use live
**File Manager** reads. Conservative ASCII-order proofs/bounded 24-rank probes
apply only on qualifying local classic HFS/System 6. Uncertain names/foreign
volumes/System 7 use fallback. Second Tab has 16-item pages. No retained directory
snapshot is accepted: rename and visibility changes can evade metadata counters.
Redirected find/du-a may use 4096 B invocation buffering, drained on completion/
error/cancel and freed before retrying required traversal allocations. Long ls
shows stored type/creator; --full/--legend retain their explicit semantics.

`commands/files.c`, `safe-save.inc` and `update/release-native.h` preserve native
forks/Finder data through bounded staged verification/flush/rename/recovery.
Ordinary portable stdio is data-fork-only, not a substitute for native safe copy.
Creation/Finder metadata are preserved where promised; safe replacement can reset
HFS last-backup date. Unknown user files are not silently replaced.

Experimental d97b093 uses a private read-only hfsutils catalog adapter. It is not
production. Flushes can write File Manager pending data; visited-record guards do
not certify a whole damaged volume. Physical/network-volume validation is absent.

## Networking and remote sessions

External ipconfig/ping/wget/ftp/telnet use the MacTCP-compatible adapter in
`src/commands/vendor/mactcp/Net.*`, credited to Bart Decrem/Macinclaude. DaynaPORT
is the installed Ethernet interface, not a second Clarice TCP stack; DNS is native.
Core works offline with no required stack/driver/BlueSCSI startup work. Snow NAT
cannot qualify real MacTCP/MoofTCP passive-open/close/callback timing.

Telnet uses upstream libtelnet and the local terminal adapter. FTP is passive
binary; wget/updater use plain HTTP/picohttpparser; ping uses native ICMP. No TLS,
SSH or SFTP production capability is claimed. Final output flush, cancellation 130
and real cleanup errors remain distinct.

`service.inc` has optional Telnet/serial slots; `session.inc` has **one shared**
supplementary shell. Registration transfers a loaded image only after setup.
`cli_service_stop_slot` disposes it only after native stop succeeds; busy/reentrant
stop refuses rather than freeing live code. `cli_session_run` captures local state,
activates remote state, runs synchronously and restores local state. Exported
variables are inherited at session creation, private locals/functions are not;
remote cwd starts at `/`. UI begin/end temporarily restores the local context.
Transport polling with execute=0 must not start a shell command. No concurrent
in-process commands or independent OS process are implied.

`commands/remote/telnetd.c` holds DriverStorage in the **system heap**: persistent
async PBs, 16384 B receive ring and 4096 B send storage. While an approved peer is
connected, a second passive-open block protects reconnect; idle retains one.
Failed spare allocation falls back to single-stream rearm. TCP owns PB/WDS/payload
pointers through completion; abort/release errors retain buffers/image for retry.
Callbacks do not execute shell work. Receive batches 256 B, pending 4096 B and 1023-byte
lines are bounded; backpressure/error replace recursion or silent overflow.

Physical MacTCP rejected partial wildcard fixed-peer/port 0 listening. Accepted
policy is wildcard listen followed by allowed-peer rejection **before greeting,
authentication or session work**. Disallowed peers can complete a TCP handshake.
Extra clients never obtain a second shell. Lifecycle fixes retain the waiting
listener through the old connection's final output/close.

`remote/auth.inc`, `pbkdf2.inc`, fastpbkdf2 and public-domain SHA256 implement salted
verifiers. New Telnet passwords use 32 rounds; old 1000-round files retain their cost
until password re-entry. No derived-secret cache or silent downgrade. Preserve
peer restriction, 300-tick failed-login cooldown, timeout and secret wiping.
This is an explicit offline-guessing compromise: Telnet is plaintext and HFS lacks
ACL isolation. Serial retains 1000 rounds. Old servers need their old config on rollback.

`commands/serial.c`, `serial-cleanup.h`, `remote/seriald.c`/`serial-backend.inc` use
Serial Manager; detach installed buffers/finish pending I/O before disposal.
The four-pin TTL cable lacks RTS/CTS and three-wire loss is not reliably detectable.
Main builds E-Kermit 1.8 with NO_LP/short packets. Default 1 KiB packets exist only in
an uncommitted prototype. Existing remote-wire hooks and Snow C-Kermit roundtrips
are real evidence, not qualified production Telnet transfer interoperability.

## Installation, update and recovery

`installer-ui.inc` confirms Core/Data locations before creating namespace files.
`offline-install.inc` consumes matching Core/Release/utilities. Core and Data share
a volume; location authority is `update/locations-native.h`, not a folder-name
heuristic. Installer A/B/C provide confirmation, maintenance and explicit uninstall.
App-only removal is default; full Data removal needs separate confirmation and is
neither atomic nor undoable.

Builtin clarice uses demand-loaded CLXU. `commands/repository-client.inc` reads the
LF index, preserves newer independent tools, prepares coherent previous-installation
recovery, installs tools first and verified Core last. The installed catalog is
append-only: **last complete row wins**, with torn-tail recovery. Same-version
changed bytes fail. Tools-first ordering blocks less/runtime 1.12 until an approved
upgrade bridge exists.

`commands/clarice.c`, `update/verify.h`, `transaction.h`, `open-guard.h` bind CRC,
forks, identity, metadata and recovery. `app_update_handoff` defers native helper
launch until stream/history/UI cleanup completes. `update/helper.c` replaces and
relaunches Core with the previous generation retained. Startup --finish completes
verification/journal cleanup; a drawn window is not proof of input readiness.
`repository-recovery.inc`/`recovery-native.h` own retry/rotation/restore through the
snapshot's own Recover Clarice. Preserve unknown files and the customized Data root.

Host `scripts/repository.py` writes immutable verified payloads, then atomically
replaces each index and mirrors identical bytes to exchange. HTTP+AFP activation
is not a cross-server transaction. Native CRC detects corruption, not authenticity.
Host SHA256/manifests/source notices bind packages but do not add transport encryption.

## Direction, not implemented promises

Separate worker applications under MultiFinder/System 7, shared single-Finder
fallback, live pipes, general nested application execution, Unix signals/PTYS/jobs,
SSH/SFTP and a stable SDK remain dependencies. Genuine nano/ncurses sources have
functional evidence; no nano binary is in the GPLv2-only standard release. Its
three-second physical target/licensing gate remain. Build shared services from
accepted ports; do not infer permission for a scheduler, second text architecture,
resident directory cache or kernel/security framework from these goals.
