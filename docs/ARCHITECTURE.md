# Architecture

Clarice runs inside a classic Macintosh application partition. The ordinary
build targets the 68000 and uses native System 6/7 services rather than a kernel
emulation layer. The standard partition is 768 KiB.

## Core

`src/app.c` owns application startup, the Event Manager loop, windows and
preferences. The included terminal modules handle fixed-cell layout, history,
selection, cursor state and QuickDraw presentation. Small-update paths reuse
existing state; large updates retain their compositor. Font discovery belongs
in preferences/setup, not typing or scrolling.

`src/shell.c`, `src/sh.inc` and `src/shell-env.inc` connect the upstream mrsh
parser to the Macintosh execution environment. Built-ins execute in Core.
Finite pipelines use sequential HFS spools; they are not concurrent processes.
Preserve stream order, variable scope and invocation ownership on failure too.

## External utilities and services

`src/module.inc` validates, loads, relocates and unloads CLX command images.
`src/clx-imports.inc` is the runtime import table. CLX supplies in-application
execution, not memory isolation. Image compatibility and callback lifetimes must
be preserved across runtime changes. `src/standard-commands.inc` defines the
managed utility inventory.

`src/service.inc` and `src/streams.inc` provide native file/stream services.
HFS operations must preserve applicable data/resource forks, Finder identities,
replacement safety and meaningful errors. Directory operations use the native
File Manager. Optional direct-catalog experiments are not the accepted path.

Networking uses the installed Macintosh TCP stack through native adapters.
The optional remote server has separate configuration and lifecycle. Serial and
Kermit support do not imply fully qualified interoperability.

## Source boundaries

See [the source map](../src/README.md) for detailed ownership and invariants.
Keep upstream sources and licences intact; adapt at the platform boundary.
There is no Unix kernel, full PTY/job control or separate protected process model.
System software, ROMs and proprietary driver images are not source dependencies
shipped by this project. See [attribution](../THIRD_PARTY.md).
