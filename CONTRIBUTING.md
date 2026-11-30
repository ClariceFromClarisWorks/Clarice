# Contributing

Start with the [source map](src/README.md), [architecture](docs/ARCHITECTURE.md),
[build instructions](SOURCE-BUILD.md) and [tests](docs/TESTING.md).

Make focused changes, preserve upstream notices, and explain ownership or native
constraints where they are not obvious. Use the root `.clang-format` for changed
project C files; do not reformat vendor sources or generated files wholesale.
Preserve Macintosh forks, meaningful failures, cancellation and low-memory recovery.

Benchmark performance changes on ordinary 68000 builds with matched fixtures.
Report host, emulator and hardware evidence separately. Public contributions
should contain source, reproducible tests and concise user/developer documentation.
Keep generated artifacts and private engineering journals outside Git.
Enable local publication checks with `git config core.hooksPath .githooks`;
see [engineering rules](AGENTS.md).
