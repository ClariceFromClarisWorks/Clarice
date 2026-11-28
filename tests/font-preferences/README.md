# Font Preferences qualification

Terminal Preferences offers only dynamically discovered monospaced families and
plain installed bitmap strikes within the existing supported 6–24 point range.
The category popup is removed. Every offered strike must have a FONT/NFNT
resource, pass RealFont and have equal positive printable ASCII widths at that
size. Names and the FOND fixed-width declaration alone are insufficient.
Unsupported sizes map to the nearest valid strike (ties prefer smaller).
Saved Monaco 11 maps to Monaco 12 on the stock fixture. Invalid/proportional
families fall back to Monaco 9 when installed, then another valid monospaced
family. An empty inventory fails configuration safely; startup reports an error.
Valid saved values remain valid; OK saves migrated values and Cancel does not
rewrite the preference file. See tests/native-mono/README.md for acceptance.

Native API basis: Apple's [Font Family resource](https://leopard-adc.pepas.com/documentation/mac/Text/Text-269.html)
and [Font Manager structures](https://leopard-adc.pepas.com/documentation/mac/Text/Text-277.html).
Only the documented bounded FOND association table is interpreted. Positive,
plain association entries must have a FONT/NFNT resource. RealFont alone can
accept outline sizes on later systems, so it is not the bitmap inventory.
The printable glyph-width test supplies the classification even when a FOND flag
is absent or misleading. No Apple implementation code is copied.
Borrowed resource handles retain their original lock/purge state; only temporary
menus are disposed. Discovery occurs only when configuring fonts or opening/changing Preferences,
never during typing, scrolling or glyph drawing.

Host: compile `choices.c` with `-Isrc -fsanitize=address,undefined`, run `host.py`,
plus the existing preferences-format, terminal/preferences-noop.py,
terminal/menu-noop.py and terminal-phase2/host.py tests.

Private guest: build the normal Core via terminal-phase2/build.sh. The optional
probe uses `-DCLARICE_USABILITY_DIAGNOSTICS=ON` and
`-DCMAKE_C_FLAGS=-DCLARICE_FONT_PREF_TEST`. `snow.py LABEL diag BUILD` clones the
recorded System 6.0.8 fixture and runs the unchanged stock-size acceptance matrix
plus font/menu/heap cases. `normal` requests 11pt through the command interface;
`migration` starts from a saved Monaco 11 configuration and verifies the native
fallback. Both accept native runner commands on an interactive stdin; use separate move/hold,
move, release steps for popup selection. `restart.py LABEL` checks the same
stopped private fixture after ordinary Quit. Emulator images are never installers.
