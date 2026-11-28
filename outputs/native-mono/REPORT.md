# Native monospaced bitmap Preferences

29 November 2026. Isolated branch codex/native-mono-fonts-20261129, based exactly
on verified c5482f6 / build 2026111981. The private candidate retains that build
identifier; its source commit and SHA-256 distinguish it. No production-main,
physical SE, release, tag, package or canonical distribution change.

## Implementation

Removed the category popup and its menu lifecycle. Families come from the
installed Font Manager menu, with no family-name allowlist. Each offered plain
FOND association must have an installed FONT/NFNT resource, pass RealFont at that
size and have equal positive CharWidth results for ASCII 32–126 in plain face.
FOND's fixed-width bit cannot override inconsistent or zero metrics. Legacy FONT
resources retain the documented family/size resource-ID route. Bounds and handle
state restoration remain in place. No Apple implementation code is copied.

API references: [Apple FOND documentation](https://leopard-adc.pepas.com/documentation/mac/Text/Text-269.html)
and [Font Manager structures](https://leopard-adc.pepas.com/documentation/mac/Text/Text-277.html).

The existing 6–24 point range remains; only actual valid strikes within it appear.
Each family selection constructs its own size menu before replacing the old menu;
allocation/empty-list failures preserve the previous choice. Valid saved settings
remain valid; unavailable sizes map to the nearest native strike. A proportional
or missing family migrates to Monaco 9 where available, then another discovered
valid family. No usable font causes a clear startup error rather than accepting
ambiguous proportional metrics. Normal OK persists migration, Cancel preserves
the file. Binary legacy configurations use the existing migration/save path.

Renderer, buffers, glyph optimisations, grid, loader and utility interfaces are
unchanged. Discovery occurs at font configuration and Preferences creation/family
selection, never during typing/scrolling. No Clarice allocation site or persistent
buffer was added. Resource Manager/Font Manager may populate their native tables.

## Actual installed-font evidence

Private System 6 Snow / Mac Plus ROM / 4 MiB / normal 68000 builds; the fixture
reports System 0607, so this is not physical SE/System6.0.8 acceptance.
Actual installed menu: Chicago, Geneva, Monaco. Candidate offers **Monaco 9/12**
(bitmap mask 0x48); **Monaco 11 is absent**. Chicago and Geneva are excluded.
Courier and Times are not installed: their real classification is unverified.
No invented strikes or installed third-party fonts were used.

Host sanitizer tests discover a third-party family with punctuation in its name,
reject misleading fixed-width flags, zero widths and a proportional strike within
an otherwise fixed family. They also cover native-only lists, size changes,
missing resources, malformed FOND bounds, fallback, state restoration, menu
allocation failures and 100 clean menu lifecycles. These are deterministic Toolbox
fixtures, explicitly separate from installed Snow evidence. Switching between two
real installed monospaced families is unavailable in this Snow inventory.

## Acceptance

- Existing preferences dispatcher, menu damage/no-op tests, bounded FOND tests and
  60,000 terminal viewport/model comparisons pass.
- Matched diagnostic builds: baseline 330 checks, candidate 305, zero failures.
  The lower count reflects omission of proportional Geneva rendering exercises;
  cursor, wrapping, selection, editor restoration, resize, cancellation, partial
  exposure and exact pixel comparisons still run in Monaco 9/12 and both themes.
- Ordinary build: saved Geneva12 → Monaco9; missing family → Monaco9; saved
  Monaco11 → Monaco12; valid Monaco12 remains unchanged. Real OK persistence
  verified from saved files; Quit/relaunch of migrated Monaco9 verified visually; valid Monaco12 also survives Quit/relaunch.
  Empty redirected `prefs` files are not evidence: that command renders directly.
- Ordinary before/final native scrolling: each completed three checks of 21
  bursts + 20 views, with zero pixel mismatches; final check reports 144 scrollbar
  staging comparisons and zero mismatches. Monaco9, 80 columns, same fixture.
- Broad legacy scrollbench at the initial 66-column fixture failed 155 checks on
  the unchanged baseline. Retained as excluded evidence; it was not fixed or
  reclassified as passing by this focused Preferences task.

## Guest performance and memory

| Workload | Baseline | Candidate |
|---|---:|---:|
| Ordinary native scroll/pixel full operations, ticks |2026 / 1996 / 1996|2028 / 1997 / 1997|
| Diagnostic 40 typing events, total / worst ticks |29 / 1|32 / 1|
| Diagnostic 12 fast wraps, total / worst ticks |101 / 9|101 / 9|
| Fast-wrap rasterised / moved pixels |104544 / 1149984|104544 / 1149984|
| Warm Preferences dialog |62 ticks|62–63 ticks|

Timing uses guest TickCount (60 Hz), never host capture latency. One matched
fixture pair with three ordinary scrolling repetitions: no material regression
established, no speedup claim. Native scrolling medians differ by one tick in
about 2000. Classification now checks both Monaco strikes, around 10 ticks in
the diagnostic inventory versus 5 previously; this cost is outside input hot paths.

After ordinary scrolling, app free/largest: 325330/324110 → 325526/324294 bytes;
owned remaining=0 both. Eight diagnostic dialogs stabilise at candidate free
335020/largest331416; system free75064, unchanged across repeats. Baseline's
final system free is also75064; native width-table creation happens earlier in
the candidate. Diagnostic code/workloads differ, so these aren't isolated normal
BSS deltas. Normal BSS remains41464 bytes; partition remains768 KiB.

Normal MacBinary448384→448256 (−128 B); resource fork448225→448034 (−191 B);
CODE1 292314→292139 (−175 B). Exact artifacts and hashes: sizes.json. Candidate
normal SHA-256: 4ad54e31cd5f72f59258aa1507d9bfd5837c3e02164a8886d48196fd60ce4e5e.
The compiled normal app preserves the existing generated verified updater payload;
it is not a package or new release.

## Limits and next step

Monospacing is established for printable ASCII; this task does not introduce a
Unicode/shaping architecture or promise equal widths for every script. Native
strikes outside the existing 6–24 point range remain outside the UI. System 7,
real Courier/Times/third-party fonts and physical SE acceptance remain unverified.
Review this isolated candidate against then-current main before integration.
Stop after this task; no push, tag, publication or physical deployment performed.
