# Reading the Clarice source

Clarice is a native Macintosh application with a Unix-like shell and separately
packaged utilities. On System 6, a CLX utility runs synchronously inside Core's
address space. It has invocation-owned resources, not Unix process isolation.
Start with this map, then use function names in GitHub's symbol search.

## Where to look

| Area | Entry points and files |
| --- | --- |
| Native window and events | [app.c](app.c): `main`, `handle`, `key`, `app_yield` |
| Shell input, wrapping and pixels | `compose_input_rows`, `draw_native`, `paint_window`; [prepared scrolling](prepared-scroll.inc), [dense drawing](direct-view.inc), [reflow](reflow.c) |
| Full-screen editor terminal | [editor-screen.inc](editor-screen.inc): `screen_key`, `app_screen_read`, `draw_editor`; [ANSI model](ports/terminal/screen.h) |
| Shell entry and builtins | [shell.c](shell.c): `shell_run`; [execution adapter](sh.inc): `sh_source`, `sh_command`, `sh_pipeline` |
| Variables and nested scopes | [shell-env.inc](shell-env.inc): `env_assign`; `sh_save`/`sh_restore` in sh.inc |
| Standard streams and files | [streams.inc](streams.inc), [native file boundary](port-files.inc), [namespace](namespace.inc) |
| Safe file replacement | [safe-save.inc](safe-save.inc); [caller contract](ports/safe-save.h) |
| External command loading | [module.inc](module.inc): `module_load_selected_source`; [receipts](clx-record.inc), [exported imports](clx-imports.inc) |
| Optional remote services | [service.inc](service.inc), [session.inc](session.inc), [transport clients/server](commands/remote) |
| Utility runtime and ports | [ports/runtime.c](ports/runtime.c), individual [ports](ports); managed BusyBox vi uses [busybox/platform.c](ports/busybox/platform.c) and its upstream.patch |
| Build and installation | [CMakeLists.txt](CMakeLists.txt), [build script](../scripts/build.sh), [release procedures](../RELEASE-PACKAGING.md) |

## Follow a request

**A shell key:** native `handle` translates the EventRecord and modifiers; `key`
updates the editable input/cursor; the outer loop presents dirty state through
`draw`. Composition determines the viewport and caret; drawing compares against
the last committed frame. A paint does not necessarily happen for each key.

**A vi key:** `key` routes it to the active editor screen. `screen_key` queues
terminal bytes; BusyBox's adapter reads them through the runtime. The real vi
implementation executes the command and emits buffered ANSI. `screen_feed`
updates the terminal model; `draw_editor` presents changed rows or cursor cells.
BusyBox vi's own refresh policy is separate from Core's presentation policy.

**An external shell command:** shell parsing/dispatch selects the executable;
`module_load_selected_source` verifies, loads and relocates it, then calls its
entry point. The port runtime releases invocation-owned allocations and files;
the loader releases its image and metadata. An optional service can explicitly
retain its image, so its stop callback must succeed before Core unloads it.

## State and ownership rules

- app.c owns the window, history, display model and event dispatch. The editable
  command, retained history and editor ANSI screen serve different existing roles.
- `dirty` requests incremental presentation; `force_draw` requires restoration.
  The committed cursor/model describes painted state, not every intermediate key.
- shell.c includes private `.inc` implementation pieces in dependency order.
  They share its translation unit and static state; compiling one independently
  or reordering includes can change visibility and ownership assumptions.
- Streams can route to a remote session, local shell/editor, native file or
  virtual spool. Preserve descriptor ownership and redirection order.
- Scope restoration and cancellation cleanup must work when allocation fails.
  Do not retain a large allocation or unload callback-owned code for convenience.
- Conditional diagnostics are not ordinary runtime work. Timing a paint is not
  the same as timing queue-to-visible response, and Snow is not physical SE proof.

## Making a readable change

Use ordinary multiline C, four-space indentation and the root `.clang-format`.
The initial pass used clang-format 18.1.8 with include sorting and comment reflow
disabled. Apply it only to a file you are changing, for example
`clang-format -i src/service.inc`; do not bulk-format vendor trees, generated
sources, assembly or upstream patch files. Preserve original upstream notices and
keep adaptations in their existing port boundary/patch.

Comments should explain ownership, invariants, native/compiler constraints and
why a fallback is required. Avoid narrating each assignment. Do not change logic,
function boundaries, include order or names merely to reformat code. Verify
normal generated code and relevant tests when presentation-only edits are large.
To inspect implementation history across this pass, use
`git blame --ignore-revs-file=.git-blame-ignore-revs src/app.c`.
The recorded revision changes source presentation, not runtime behaviour.

Some existing host tests slice production source text: update their search markers
when formatting changes, without removing assertions or narrowing the cases.

For broader context use [architecture](../outputs/ARCHITECTURE.md),
[testing](../outputs/TESTING.md), [current state](../outputs/CURRENT-STATE.md) and
[upstream attribution](../THIRD_PARTY.md). Experimental performance reports describe
particular builds; their presence does not mean that branch is shipped.
