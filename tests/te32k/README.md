# Isolated TE32K comparison

Original test tooling only. Historical TE32K and Liteline source/binaries must
remain outside this repository. No physical Macintosh is used.

The baseline is Clarice commit `0c61cd6`; the ordinary renderer is called through
an opt-in `CLARICE_TE32K_BENCH` adapter. Networking, shell initialisation and user
profiles are not invoked. This measures display operations, not application
startup or end-to-end command execution.

## Build

Acquire and unpack the archive identified in `outputs/te32k/REPORT.md` into a
private research directory. `unar` supports its StuffIt method; the pinned
container's older `macunpack` does not. Preserve the original archive and hashes.
Use `prepare-source.py EXTRACTED_DIRECTORY RESEARCH_DIRECTORY` to normalise old
MacRoman/CR text and install the small header compatibility adapter externally.

Set `TE32K_RESEARCH` to that external directory and run `sh tests/te32k/build.sh`
from this worktree. The TE32K executable stays under that external directory's
`build/`; the diagnostic Core stays under ignored `work/te32k/core/`.
The generated self-update resources required by the normal Core CMake project
must already exist in `work/update-command/`; the benchmark never invokes them.

The compiler/container digest is pinned in `build.sh`. Both targets use 68000,
`-Os`, function/data sections and single-segment linking. Only the historical C
file uses GNU89 for its old implicit-int definitions.

## Private Snow

Copy an existing Snow 1.5.0 source tree into ignored `work/snow-source`, without
editing the shared tree. Copy `snow.rs` to `core/examples/te32k_compare.rs`, then:

```sh
cargo +1.95.0 build --offline --release \
  --manifest-path work/snow-source/Cargo.toml \
  -p snow_core --features mmap --example te32k_compare
```

Set `TE32K_BOOT_IMAGE` to an existing System 6 boot disk, and run
`python3 tests/te32k/prepare.py`. This copies that disk twice and replaces only
the `:Clarice` application in each disposable clone. The source disk is not
mounted or modified. Stop private Snow before preparing or extracting media;
the scripts check for an open writer.

Run the private frontend with a Plus v3 ROM path and one cloned disk. Its input
commands are `frame ABSOLUTE_PATH.ppm`, `click X Y COUNT`, and `quit`. Normal
video speed is explicit. Open the replaced application from Finder. It records
guest ticks and model/pixel comparisons and returns to Finder when finished.

The test viewport is 66 columns × 24 rows, Monaco 9, six-pixel cells and
eleven-pixel lines. The source fixture has 62 non-space ASCII characters per
logical line. The small fixture is 1,511 bytes; the 100-line fixture is 6,299
bytes. Resize uses 48 lines so narrowing to 50 columns remains inside Core's
128-row history. Appending 100 lines starts at 24 and finishes at 124.

Snapshots and full-redraw pixel comparisons, text checks, file writes and fixture
preparation are outside timed intervals. Timed operations include the renderer's
own layout, scrolling, drawing and scrollbar update. Character editing includes
one small check after insertion to reject an inactive/no-op key handler.
Explicit allocation counters include source call sites; they exclude internal
Toolbox allocations. FreeMem/MaxBlock are sampled between operations and at
cleanup, not presented as a comprehensive transient peak.

After `quit`, run `python3 tests/te32k/extract.py`. Evidence is written to
`outputs/te32k`. PBMs contain the guest screen, not host screenshots.

The accepted evidence combines the main run with a corrected focused run.
Build the latter with `BENCH_FOCUS=ON`, and prepare/extract it with
`BENCH_MEDIA_SUFFIX=-focus`. It reruns the three append cases with TE32K's
native one-pixel inset aligned correctly, the genuine covered-window update,
and two sparse cases. `analyze.py` deliberately excludes the superseded main
append/exposure records. The focused oracle compares full bytes and masked edge
bits to reduce untimed test overhead; `pixels-test.c` verifies 20,000 rectangle
boundaries and inside/outside bit changes. TE32K additionally loads 40,319 bytes
and checks scrolling near the end, without pretending Core has an equivalent
unbounded document model.

## Semantics and guardrails

Core's model is a bounded terminal history plus editable command line. TE32K's
model is an editable text document. This harness does not add terminal parsing
to TE32K or document editing to Core. The edit case uses the common 40-character
single-line task. Core uses a block caret; TE32K uses a thin caret.

The historical bulk-insert implementation scans newline positions starting one
byte beyond the insertion point without checking the text end. To avoid its
leading-CR case, append uses public Activate/Return/Deactivate, then inserts the
remaining text and follows the selection. All that work is timed. This is an
adapter choice, not an engine algorithm patch, and must be retained in reporting.

The exposure operation must actually select the covering window before hiding
it. Reject an empty invalid region; otherwise a zero-tick no-op can masquerade
as a very fast update. The final report records the separate corrected run.

Preflight runs are not acceptance evidence. Do not use their timings where an
inactive key handler, obscured viewport or unexposed window invalidated a case.
