# Local development integration — 27 November 2026

The user authorised integration of the reviewed terminal candidate into the
current dev tree, preserving newer local work, with no release work, physical
hardware access or push.

`Clarice-Main-SelfUpdate-Merge`, local `main`, fast-forwarded from
**0c61cd6f1164d7f2db4cc8c48d33c576552ff8c9** to reviewed candidate
**5067b18d4d926cfba1234b4db6475fb84375dbbd**. This includes Phase 1 `02fb74f`,
Phase 2 `7e75b4e` and the medium-exposure fix `ad1fb0f`, together with their tests
and evidence. The subsequent integration bookkeeping commit changes documentation
only. No additional implementation was introduced.

Preflight confirmed that dev HEAD and its two local edits were unchanged since
review. No incoming path collided with untracked work. The candidate already
contained the complete newer local GPLv2 clearance section verbatim; the original
status document and patch were backed up under ignored
`work/terminal-integration-20261127` before replacing that path through the
fast-forward. The section is present exactly once. The unrelated modified
`outputs/namespace/build.log` remains byte-identical and uncommitted. Existing
untracked paths remain in place; no other worktree was changed.

Verification confirms that the integrated source, test and script trees match the
reviewed candidate exactly, including the recorded acceptance source hashes.
The build version and existing updater inputs are unchanged, as are local remote
refs and tags. No release path was part of the merge. [Verification record](integration-applied.json).

The [integration review](REPORT.md) remains the acceptance record: a fresh ordinary
68000 build with application resources identical to the accepted Phase 2 build,
ten passing focused host suites, and reused Snow pixel, recovery and memory
acceptance. No new build or test execution was needed for this source-identical
integration and documentation update. Combined stored CODE grows by 705 bytes
relative to the prior dev baseline; BSS, heap buffers and the application partition
are unchanged. Physical SE and System 7 qualification remain pending.

Releases, published packages and physical hardware were not touched. Nothing was
pushed. Stop after this local integration; any release preparation or hardware
acceptance requires separate authorisation.
