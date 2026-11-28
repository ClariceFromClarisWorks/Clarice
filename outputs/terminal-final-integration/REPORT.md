# Corrected terminal integration review

29 November 2026. Review base local main **f02cbfe** in
`Clarice-Main-SelfUpdate-Merge`; isolated preparation on
`codex/terminal-final-integration-20261129`. Publication, release tags/assets,
canonical HTTP/AFP and physical hardware are outside this task.

## Candidate and source review

Exact corrected candidate: **2c2bcad5ce3d180007fe767cb1316b53997c3784**.
It records the previously uncommitted, physically accepted span-copy resize fix
on **0f6e2b7**, together with its acceptance evidence. Prepared integrated product:
**a74171f6a496eac0ae2fe41d4748172cf29fe291**. This merge retains the complete
candidate ancestry and local main's later documentation. Runtime source matches
the accepted corrected candidate exactly; no new renderer experiment is added.

| Included change | Commit |
|---|---|
| Original renderer reference | `0c61cd6` |
| Phase 1 clipped exposure, wrapped editing and Finder/grow restoration | `02fb74f` |
| Phase 2 bounded model preparation and existing 68000 row comparator | `7e75b4e` |
| Medium-exposure staged repair and fallback correctness | `ad1fb0f` |
| Shared prompt/input layout and redundant work removal | `ce478aa` |
| Prepared one-line history movement in both directions | `82bace4` |
| Bound edit/history row preparation while retaining guards | `c97d6f3` |
| Share live viewport with scrollbar maintenance | `0f6e2b7` |
| Copy history spans through resize wrap boundaries | `2c2bcad` |

Phase 1/early Phase 2/exposure were already in main. Main has only two documentation
commits beyond the common ancestor `298e613`; there is no competing runtime
change. The sole merge conflict was the current-state insertion point; both
branches' entries and main's newer GPLv2 clearance section were preserved.
Unrelated modified build log and untracked local work were fingerprinted and
are not staging inputs. No reset, stash or broad replacement of main was used.

Runtime review covered occupied old/new edit rows, input-only invalidation,
scrollback/paging/selection/caret fallback guards, retained-pixel model agreement,
directional row movement, native clipping, full-redraw fallback, live versus
scrolled viewport sharing, exact-width deferred wrap and resize failure rollback.
No blocking defect was found. The large-update compositor and safe Preferences
persistence remain. TE32K code was not copied. Joshua Stein's TextView and Marco
Piovanelli's WASTE/Dan Crevier remain credited in the retained research reports;
no additional third-party code is introduced.

Only `app.c`, `direct-view.inc`, `prepared-scroll.inc`, `reflow.c` and opt-in
CMake diagnostics differ from previous main under `src/`. Loader, runtime import
bindings, standard command table, utility sources, updater and installer sources
are byte-identical to current main. The unchanged CLX runtime is 1.11, capabilities 1.

## Builds and costs

Fresh normal, main-benchmark and event-diagnostic 68000 builds pass using the
accepted pinned Retro68 image. **Every resource and byte after the MacBinary
wrapper header matches the corresponding accepted corrected build**. Wrapper
timestamps/CRC may differ. `verification.json` records full hashes.

The private embedded build stamp remains **2026111979**; it is not a new release
or an assertion of identity with released 1979 Core. Product commit plus binary
hash identify this development artifact. Existing accepted updater resources
were copied into the private build directory, not rebuilt or published.

| Ordinary application | Previous main | Integrated | Delta |
|---|---:|---:|---:|
| CODE1 |288400|289513|+1113B|
| Resource fork |444315|445428|+1113B|
| MacBinary |444544|445568|+1024B|
| Static BSS |41452|41464|+12B|
| Application partition |768KiB|768KiB|0|

No new persistent buffer or cache is added. Relative to the corrected accepted
candidate, code/resources/static storage are identical. Peak stack and internal
Toolbox allocation are not newly measured; inherited accepted measurements and
fresh complete-operation heap evidence are distinguished.

## Fresh matched Snow results

Three repetitions, guest 60Hz TickCount, normal-video Plus/68000, 4 MiB, Monaco 9,
66×24. Integrated runs are fresh. Original, previous-main and corrected-candidate
baselines are retained accepted evidence with the same fixture and emulator pins;
they were not rerun in this task. Previous main runtime matches the recorded
`terminal-hybrid/evidence/start` baseline. Ranges and all first/worst samples
are in `measurements.json`. Setup/logging/pixel oracles are outside timing.

| Operation | Original 0c61 | Previous main | Accepted corrected | Integrated [range] | Worst |
|---|---:|---:|---:|---:|---:|
| initial24 | 24 | 24 | 24 | 24 [23–24] | 24 |
| append1 | 16 | 15 | 16 | 16 [15–16] | 16 |
| append100_paint_each | 778 | 769 | 763 | 763 [759–763] | 15 |
| append100_paint_once | 30 | 31 | 30 | 30 [30–30] | 30 |
| scroll1 | 134 | 124 | 110 | 110 [109–111] | 5 |
| scroll_page | 14 | 14 | 14 | 14 [13–14] | 14 |
| repeated_pages | 334 | 340 | 331 | 331 [331–332] | 14 |
| expose_quarter | 168 | 83 | 80 | 80 [80–81] | 7 |
| full_redraw | 193 | 198 | 180 | 180 [180–180] | 15 |
| selection | 15 | 17 | 16 | 18 [17–18] | 1 |
| insert_delete | 431 | 382 | 260 | 260 [255–260] | 3 |
| resize_reflow | 552 | 554 | 482 | 482 [482–482] | 41 |
| sparse_full | 192 | 200 | 184 | 184 [183–184] | 16 |
| sparse_scroll1 | 133 | 122 | 110 | 109 [109–110] | 5 |

Editing, sparse/dense scrolling, partial exposure and corrected resize retain
accepted performance. Page scrolling, dense redraw and batched output have no
material regression. Selection moves 16→18 ticks per 100 updates versus the
accepted corrected run, with overlapping ranges and unchanged 1-tick worst;
first append moves 15→16 versus previous main, also overlapping and unchanged
worst. These small quantised movements are reported rather than hidden.

The separate diagnostic event matrix uses the existing uncapped fixture; actual
mouse/Finder gestures use normal-video speed. All 15 cases have three six-operation
batches; full results remain separate from the headline table. Finder returns
are 49/48/48 ticks, matching accepted corrected evidence.

## Correctness and compatibility acceptance

- Fourteen supported focused host suites pass: full/bounded viewport models,
  20,000 sanitizer differential reflows, 8,505 geometry/rollback cases, wrapping,
  selection, input layout, paste/clipboard state, 100,000 cursor comparisons,
  160 glyph-path/300 editor-render comparisons, scrolling guards and normal/
  profiling import lookup (203/205 exact bindings). Sanitizers are used where
  supported. The legacy standalone native-glyph harness was attempted but lacks
  its current include/stub fixture; it is not counted as passing. The accepted
  editor-render suite and actual guest pixel comparisons provide that coverage.
- Fresh main suite: 466 checks, zero pixel/model/I/O/exposure errors; 12 exact
  cross-build viewport matches against original, previous main and corrected
  candidate. All intermediate resize, selection and scroll replay checks pass.
- Fresh events: 752 assertions, including wrapped input/cursor, selection,
  scrolling, window geometry and partial/full damage. Saved Preferences read
  from the stopped guest are 416×264, Monaco 9. Finder switching/restoration passes.
- Fresh ordinary single Finder and MultiFinder: exact 101-byte edited/wrapped
  output, cancellation 130, next-command recovery, normal Quit and repeated heap
  snapshots. MultiFinder includes three exact content-restoration comparisons.
- All 50 current 1979 standard utilities match the accepted manifest/hash seal.
  Every CLX checksum, runtime requirement and import binding is compatible.
  A private guest loads/checks all 50 with `appinstall check`; all return 0.
  Pipeline execution returns the expected `INTEGRATED`, with zero retained
  invocation-owned memory. This is compatibility validation, not a full retest
  of all utility behaviour. The first new driver mistakenly used `command check`
  and returned 2 for all entries; its failed evidence is retained and excluded.
  The corrected fresh-disk run is `integrated-utilities-checked`.

Main heap 311376→311402, largest 307564 unchanged. Events heap 281812 unchanged,
largest 280116→280098. Ordinary samples span 26 bytes free heap and 16/18 bytes
largest block under MultiFinder/single Finder; later largest samples are stable.
Every recorded invocation-owned remaining value is 0. No new peak-memory claim.

## Physical acceptance carried forward

The physical test application resources are identical to this integration's
normal application resources. Accepted SE evidence therefore applies without
another deployment: full original-versus 0f6e2b7 terminal acceptance, followed by
focused corrected resize **787→707 ticks (10.2%)**, exact 104,544-pixel match,
geometry persistence across Quit/reopen and stable warmed heap. See
[focused physical evidence](../terminal-resize-physical/REPORT.md) and its links.
This task made no physical connection or deployment.

No additional terminal-specific physical rerun is required by this source-
identical integration. Wider System 7/other-machine qualification, the historical
SE instability and its OS-version discrepancy remain outside this acceptance;
do not represent them as resolved. A future changed distribution/build requires
its own applicable packaging/release checks.

## Integration and preservation

All review/regression criteria passed. Local main fast-forwarded from **f02cbfe**
to **8f8bdd7**, containing product **a74171f** and the acceptance record. A final
documentation-only checkpoint records this outcome. The
[applied verification record](integration-applied.json) checks unchanged
unrelated files, release tags, release assets and source identities. No push,
release tag, publication, canonical package change or hardware deployment is
included. Stop after this integration; no further renderer work is authorised.

Normal build SHA-256: `adabdf79686801bc7908f9c5037128f14907ef28cccb5dc2aaf7009b35bdd216`.
