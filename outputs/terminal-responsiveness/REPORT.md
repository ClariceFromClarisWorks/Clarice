# Phase 1 terminal responsiveness

Integrated baseline `0c61cd6`, accepted product `d44e891`, build **2026111979**. The ordinary baseline rebuild has byte-identical CODE resources to the installed 1979 acceptance image. The candidate is a local development Core. Physical SE acceptance is pending. [Binary comparison](evidence/normal-builds.txt)

## Results on System 6.0.8 Snow

The largest improvements were a one-row exposure (96 → 13 ticks per six paints), Backspace across a wrap (115 → 47), and a real MultiFinder return (89 → 49 ticks from the guest resume event to the last restoration paint). Ordinary typing, single-line scrolling and resize showed little change.

Each table entry gives the median and range of three six-operation batches in guest ticks. The last column gives the slowest individual operation across all 18. One tick is approximately 1/60 second. Resize alternates 66×24 and 58×20. Timing starts once the requested dimensions are known. The scrollbar rows here measure action-to-paint. Actual mouse tracking and application switching are reported below. [Raw baseline](evidence/baseline.txt) · [Raw candidate](evidence/candidate.txt)

| Operation | Before, median (range) | After, median (range) | Worst single operation, before → after |
|---|---:|---:|---:|
| Character echo | 12 (11–12) | 11 (11–12) | 2 → 2 |
| Move caret left | 13 (12–13) | 13 (13–14) | 3 → 3 |
| Backspace within a row | 10 (10–10) | 10 (10–11) | 2 → 2 |
| Type across wrap boundary | 54 (53–54) | 55 (53–56) | 10 → 10 |
| Backspace across wrap boundary | 115 (115–116) | 47 (46–48) | 20 → 9 |
| One history line, short rows | 35 (35–36) | 36 (35–36) | 6 → 6 |
| One history line, dense rows | 36 (36–36) | 36 (35–36) | 6 → 6 |
| Shift–Up/Down, dense history | 85 (84–86) | 80 (79–81) | 15 → 14 |
| Scrollbar page action, dense history | 85 (84–86) | 81 (81–81) | 15 → 14 |
| Large thumb-position change, dense history | 84 (84–85) | 79 (79–80) | 15 → 14 |
| Expose part of one text row | 96 (96–98) | 13 (12–14) | 17 → 3 |
| Expose whole window | 115 (115–117) | 116 (114–116) | 20 → 20 |
| Activation handler alone | 10 (10–10) | 15 (15–16) | 2 → 3 |
| Resize and persist geometry | 467 (465–472) | 467 (466–471) | 82 → 82 |
| Extend a selection across three rows | 3 (3–4) | 2 (2–2) | 1 → 1 |

## What consumed the time

1. **Resize and Finder restoration.** On resize, writing the accepted geometry took 208–214 ticks per six operations on baseline, sizing the window took 118–120, and layout/reflow took 31–32. Geometry persistence retains its existing behaviour. During a dense MultiFinder return, Core forced a full paint for resume, then received a Window Manager exposure. The candidate lets the Window Manager drive exposure and updates the caret on activation. A real return still required one exposure paint.
2. **Unwrapping an editable command.** Six Backspace boundary crossings submitted 142 rows for blitting. Glyph work took 53–57 ticks and presentation 17–21. Extending the existing guarded pixel move to the reverse direction reduced this to 12 row blits. The old and new caret stay in the excluded bottom row. Selection, clipped source pixels or a caret in the source continue through the normal compositor.
3. **Clean partial exposure.** A 20-pixel-wide rectangle inside one row caused 144 row blits over six events. The candidate uses the update region's vertical bounds, retains QuickDraw's exact clipping for holes, and repaints the scrollbar when its region is exposed. Six events now produce six row blits. Pending model changes still paint after `EndUpdate`.
4. **Dense pages and dragging.** Glyph staging consumed 48–52 of the original 84–86 ticks per six keyboard pages. The existing ASCII validation now also identifies rows with NUL padding. Full printable rows go straight to the glyph routine. Short rows preserve their spaces and extended bytes retain the native fallback. The keyboard page median fell from 85 to 80 ticks.
5. **Short scrolls and ordinary input.** Control maintenance consumed 12–14 ticks per six short-line scrolls. Six echo events spent 0–1 ticks in key dispatch and 4–5 in model composition on baseline. A caret move, character edit or selection change stayed within three ticks in this fixture. The event drain still has its original 32-event bound.

Phase counters include Toolbox calls and can overlap. Glyph staging includes character preparation inside the direct renderer. Row presentation includes clipping and transfer. A zero sampled subphase can fall below tick resolution. Raw VRAM bandwidth and physical keyboard scan latency remain unmeasured.

## Real gestures and pixel evidence

On the released renderer, the final foreground comparison found **47 incorrect pixels** at local x 404–414, y 252–262, all in the grow box. The candidate explicitly draws that corner on activation. A control build with only this correctness repair passed the pixel oracle and took **90, 89, 89 ticks** for the three real returns. The full candidate returned in **49, 49, 49**. The activation handler alone costs about one additional tick for repairing the corner. Three switches on the ordinary candidate also restored identical hashes for the sampled 416×264 client area, followed by a successful typed command. [Corrected control](evidence/grow-control.txt) · [Normal-build readback](evidence/normal-smoke.txt)

Three real thumb drags traversed the same 39 history lines in four painted positions. Cumulative painting was **56, 56, 56 → 52, 52, 52 ticks**. The worst paint fell from 14 to 13 ticks and the worst detected-position-to-painted interval from 16 to 15. One earlier candidate gesture coalesced to two paints. Its raw timing is preserved separately in the main candidate log. Actual arrow clicks and thumb endpoints are recorded there as well. [Matched repeat](evidence/gesture-repeat.txt)

The candidate passed **734 guest checks**. They include exact full-redraw comparisons, disconnected damage with a protected hole, both themes, pending input outside clipping, selection, editor restoration, ASCII padding and extended-byte fallback. Eleven host test programs passed, including 11,844 directional wrap transitions, 8,505 geometry cases and cancellation during tracking. Under both single Finder and MultiFinder, the ordinary Core delivered all 100 edited characters plus LF, cancelled a loop with Command-period (status 130), accepted the next command and quit to Finder. [Host checks](evidence/host.txt) · [Guest checks](evidence/candidate.txt) · [Normal-build checks](evidence/normal-smoke.txt)

## Costs

Normal CODE 1 grew **338 bytes**, the MacBinary grew 384 bytes, and BSS stayed at 41,452 bytes. The candidate uses the same heap allocations and existing bitmaps. The dense path uses 40 temporary row flags on the stack. The ordinary application retains its 768 KiB minimum and preferred partition. After warm-up and successive batches of 12 external commands, normal MultiFinder free heap was **368,660 / 368,634 / 368,642 bytes**, with the largest block **368,418** at all three checkpoints. Under single Finder the largest block moved from 3,301,720 to 3,301,648 after the first batch and held there through the second. Final free heap was 3,301,872 bytes. Every checkpoint reported zero remaining command allocations. [Sizes](evidence/normal-builds.txt) · [Heap readings](evidence/normal-smoke.txt)

## Reproduction and physical acceptance

Use copies of the same System 6.0.8 HFS installation, Snow 1.5.0 Plus/68000, 4 MiB, FPU disabled, 512×342 monochrome, Monaco 9, 66×24 and 128 history rows. Build ordinary Core with the pinned Retro68 toolchain, then enable both `CLARICE_USABILITY_DIAGNOSTICS` and `CLARICE_DRAW_DIAGNOSTICS` for measured runs. The seed was the accepted 1979 fresh-install image, SHA-256 `4acb57ae55260a13386197ed46cc655a61dc052a7596eeb579342dc7a3f44b39`, and Macintosh Plus v3 ROM 4D1F8172. Apply the same test files to baseline. Launch from Finder. The probe posts single keys, dispatches them through Core and compares the resulting client pixels with a forced native QuickDraw redraw outside the timed section. It writes guest observations to `/tmp/usability.txt` and `/tmp/response-memory`. [Exact fixtures, key order and timing boundaries](../../tests/terminal/responsiveness-guest.inc)

For real gestures, put an empty `/tmp/response-gestures` on the private image before launch. Short typing cases use five 18-character history lines. The short scrollbar case uses 32 such lines. Dense cases use 110 distinct 66-character lines. The automated matrix uses fixed uncapped Snow speed. Use video speed for physical mouse gestures and normal typing. At the guest-ready marker, click the up/down arrows, drag the thumb from the live end to 39 lines back, type and erase one character to return live, then switch to Finder and back using the application icon. Repeat three times. A plain q ends the probe. Timings use the guest event and paint clocks. The host framebuffer establishes which application is visible.

Historical physical SE dense-jump profiles also placed glyph work and transfer ahead of layout. Those profiles used an earlier renderer. The separate 1965 run's 155 diagnostic failures include synthetic glyph widths incompatible with its font cache. Its timings are excluded. The local physical archive is `Clarice/outputs/physical-se-baseline-2026111965/README.md`. [Earlier physical counters](../jump-perf/REPORT.md#next-focused-opportunity-checkpoint-review)

Physical sign-off still requires the matched common-case key, boundary Backspace, small exposure, held-arrow/drag, Finder-return and resize checks on the stock 8 MHz SE. Capture guest ticks, pixels, cancellations and heap under the same geometry. Snow establishes functional parity and emulator costs for this phase.
