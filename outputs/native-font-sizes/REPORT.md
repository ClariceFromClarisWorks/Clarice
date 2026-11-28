# Native bitmap size policy — 29 November 2026

Unpublished local candidate based on product 691d187, build 2026111980 (HEAD da0d139). No new distribution/version, physical access or publication. SE installation unchanged.

Preferences offers only installed plain native bitmap strikes within 6–24pt. Unsupported saved/requested sizes use the nearest supported size; ties prefer smaller. Monaco 11 maps to native 12 on the System 6 fixture. A family without supported strikes falls back to Monaco, then the system font. Existing View size choices are disabled when unavailable. Preferences OK persists the normalised value; Cancel does not rewrite the file. Font discovery remains outside rendering/input loops.

## Acceptance

- Host ASan/UBSan: bounded FOND parsing, absent resources, native-only menus, fallback, resource-lock preservation, allocation failures and 100 repeated menu lifecycles pass.
- Preferences no-op/failure and menu-damage tests pass; 60,000 viewport/model comparisons pass.
- Normal Retro68 68000 Core and isolated diagnostic Core build successfully.
- Matched disposable System 6.0.8 Snow diagnostic fixtures: baseline 305 checks, candidate 330 checks, zero failures. Candidate adds native 12pt Monaco/Geneva exact pixel checks in both themes; 147 explicitly pixel-labelled checks pass. Existing wrapping, clipping, selection, scrolling, cancellation and cursor checks pass.
- Normal Core starts from a real saved Monaco 11 configuration as Monaco 12. Real size popup offers only 9/12. OK saves size=12 (saved-clarice.conf); quit/relaunch preserves 12 (screenshots). Normal runtime remaining=0, heap=374888, largest=372168 after UI/command checks.
- Repeated diagnostic dialogs stabilise at app=334838, largest=331412, system=76584. Baseline app=335460, largest=331404, system=76592. The diagnostic images differ in test code, so these are not isolated production RAM deltas. Added native12 drawing exercises additionally retain 1520 bytes of ordinary Font Manager capacity; no new Clarice bitmap or heap owner is introduced.

## Matched guest ticks (not physical SE timings)

| Operation | Before | After |
|---|---:|---:|
| 40 typing events total / worst | 32 / 1 | 30 / 1 |
| 12 fast wrap transitions total / worst | 99 / 9 | 100 / 9 |
| Selected wrap pixels rasterised / moved | 104544 / 1149984 | 104544 / 1149984 |
| Warm Preferences dialog | 61–62 | 61–62 |

One matched run, resolution/noise around one tick: no material drawing regression demonstrated; not a speedup claim. New font-selection validation adds roughly 3 ticks to the tested size-changing operation. No per-glyph work changed. UI currently excludes all scaled sizes rather than subjectively ranking individual scaled fonts.

## Size and limits

Normal MacBinary 447872 → 448384 bytes (+512). CODE1 291792 → 292319 (+527). Linked text +460, data +44, BSS +8 bytes; no added persistent allocation or screen buffer. Existing partition unchanged. Native System 7 and physical font validation remain outstanding.

Normal candidate SHA-256: bb5f272afc91b917b824c0fb0a179f20bb635775debb4aaaaca1e4be5495b9cf
