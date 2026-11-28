# Font Preferences candidate — isolated acceptance

Based on shared accepted terminal baseline `15f6d418` (product `a74171f`).
Private embedded build remains **2026111979**; the integrator owns the next stamp.

Implemented derived Monospaced/Proportional categories, native plain bitmap
strike dropdown within the existing 6–24 supported range, and an explicit retained
`11 (scaled)`-style entry for legacy/custom sizes. Family changes choose the nearest
supported bitmap strike, or retain an explicit scaled fallback. Existing preference
format/legacy loading and fixed terminal cells remain unchanged. Proportional fonts
use the already established widest-cell rendering, not proportional terminal layout.
Temporary menus are released on all close/failure paths. No new bitmap/cache.

## Acceptance

- ASan/UBSan: bounded FOND records, all truncations, invalid counts, plain versus
  styled/outline entries, duplicates/range, nearest size; actual helper tests cover
  missing bitmap resources, old FOND fixed-width omission, literal menu names,
  allocation/append/title failures, handle state, fallback, and 100 clean repeats.
- Existing format roundtrip/error tests; Preferences dispatcher/no-op/save-failure
  and menu damage tests; 60,000 existing full/bounded viewport comparisons pass.
- Normal 68000 System 6.0.8 Snow, **768 KiB application partition**: actual category,
  family and bitmap-size menus, scaled11 preserved on Cancel, Chicago12/Geneva9
  acceptance, grid clamping, vi under Geneva9 and prompt restoration, and saved
  Geneva9 restored after relaunch. Runtime reports **remaining=0** after vi.
- Existing Preferences opening guard remains: it is unavailable during a foreground
  editor; no live editor/font-transition architecture was added.
- Guest diagnostics: **305 PASS records**, including **143 pixel-labelled checks**,
  both themes, proportional/fixed cells, wrapped input/cursor, editor/prompt restoration,
  selection/clipboard, clipped updates, cancellation, no-op OK/Cancel, geometry clamps
  and failed-save recovery. `FONT-END failures=0` at stock Monaco9.

## Costs (Snow guest ticks; not physical-SE acceptance)

| Existing workload | Accepted terminal evidence | Font candidate |
|---|---:|---:|
| Typing40 samples,total/worst ticks |35 /1|29 /1|
| Fast wrap12 transitions,total/worst ticks |105 /10|99 /9|
| Fast wrap repainted rows |24|24|
| Preferences OK /Cancel ticks |55 /52|62 /62|

The renderer was not modified: small timing variation is **not a claimed rendering
speedup**. Baseline figures are the accepted `integrated-events` run; the candidate
has the additional warm font probe, so these are comparative regression observations,
not an isolated microbenchmark. New dialog repeats measured61–62 ticks, first65.
First font enumeration measured Chicago3/Geneva2/Monaco7 ticks in this fixture.

Native heap evidence (`stock9-guest.txt`): initial app335948/largest331404/system84760;
after explicitly enumerating all three families app unchanged/system77822;
after first dialog app335460/largest331404/system76592. Seven subsequent dialog
cycles and the fixed/proportional editor checks retained exactly those values.
The initial488-byte app and8168-byte system deltas include native dialog/font
Resource Manager capacity; they are **not zero native memory use**, and this run
has not measured how much of that native capacity is immediately purgeable. No
progressive decline, leaked dialog menus or retained command allocations observed.

Normal binary: CODE1 **+2279 B**, MacBinary **+2304 B**, text **+2168 B**, data
**+48 B**, BSS **+8 B**. Only CODE1 and DITL140 resource payloads differ; SIZE remains
768 KiB. No extra startup calls, persistent font index or renderer allocation.

## Existing scaled-font limitation

A deliberately scaled Monaco11 run reports42 pixel mismatches in the old scroll,
wrap and partial-update oracle, plus3 checks that assume the fixed9-point View menu.
A fresh private build of the **accepted shared baseline** reproduces the identical
45 assertion multiset, with no candidate-only failures. Its only test-source change
is the unique `FBASE11-END` completion label; every production source file was
verified byte-identical to the shared baseline. Both full logs are retained here.
The limitation is pre-existing; it was not hidden or fixed by changing the renderer.
Existing scaled selections remain intact as requested. Native Monaco9/12 is the
recommended path; stock9 full acceptance passes. System7, additional font collections
and physical-SE behavior remain unvalidated.

No integration, publication, GitHub push or physical access. Candidate is ready for
parent review and combined integration testing, with the scaled-font limitation
explicitly retained. See tests/font-preferences/README.md for native API references
and private-fixture reproduction; size/provenance records and selected UI frames
are alongside this report.
