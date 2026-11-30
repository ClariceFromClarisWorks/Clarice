# Clarice source engineering

Read [README](README.md), [source map](src/README.md),
[architecture](docs/ARCHITECTURE.md) and [testing](docs/TESTING.md).

- Primary performance target: stock 8 MHz 68000 Macintosh SE, System 6.0.8,
  4 MiB RAM. Preserve Macintosh Plus, later 68k and single-Finder compatibility.
  Keep the application partition at 768 KiB unless explicitly authorised.
- Clarice is a native Macintosh CLI, not a replacement OS. Prefer documented
  Toolbox, File Manager and Memory Manager services. Reuse genuine upstream
  implementations and preserve licences, attribution and separable adaptations.
- Preserve newer local work. Inspect ancestry and source before integrating;
  do not duplicate accepted changes or import unrelated experiments.
- Measure before optimising. Avoid unnecessary work before adding caches or
  buffers. Compare complete operations, first/repeat costs, heap and cleanup.
  Distinguish host tests, ordinary 68000 Snow execution and physical acceptance.
  Never present host capture latency as Macintosh execution time.
- Preserve output, statuses, cancellation, ownership, safe HFS saves, both forks,
  Finder metadata, loader ABI and necessary authentication. Do not invent Unix
  capabilities or fake success. Escalate material security or data-safety changes.
- Keep tasks focused; do not rebuild runtime binaries for documentation-only work.
  New commands require accurate help and option/status/stream tests.
- Do not push, publish, activate updater generations, modify hardware or rewrite
  history without the relevant user authorisation. Keep recovery material intact.

## Public source boundary

This repository publishes source, build/test fixtures, public user/developer
documentation, assets and required licence/provenance notices only.

Keep session transcripts, handovers, current-state/workstream journals, roadmap
campaigns, benchmark reports, screenshots, recordings, machine connection details,
private endpoints and diagnostic captures **outside this repository** in private
engineering storage. Generated build/test output belongs in ignored `work/`.
Do not force-add ignored reports, recreate a tracked `outputs/` directory, or
copy internal reports into documentation, source comments or source packages.
When retiring unused source, trace build scripts, conditional includes, tests and
source packaging first. Remove exclusive stale generators/fixtures together,
preserve historical notices, and archive unique prototypes privately. Optional
ports and shared upstream files are not unused merely because the default build
does not compile them.
Public documentation should explain supported behaviour and how to build/test,
not record internal coordination. Required upstream notices and source provenance
remain public; do not strip licensing evidence as part of cleanup.

Enable the repository hooks with `git config core.hooksPath .githooks`.
Run `python3 scripts/check-public-tree.py` before committing. The pre-push check
also examines new commits: deleting a private file later does not make an earlier
commit safe to publish. Do not bypass a failed boundary check or push private
legacy development history. Preserve it separately and transfer only reviewed
source changes onto a clean public ancestor.
