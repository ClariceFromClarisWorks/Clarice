# Font Preferences qualification

The category is derived from installed fonts, not stored in a new preference
format. The existing fixed terminal cells still render proportional families.
Native plain bitmap sizes are offered within the existing supported 6–24 range;
this does not imply larger installed strikes are absent. Unsupported scaled sizes
map to the nearest installed native size (ties prefer the smaller size). Saved
Monaco 11 therefore uses Monaco 12 on the stock fixture. Families without a
supported bitmap fall back to Monaco, then the system font. Preferences OK saves
the normalised choice; Cancel does not rewrite the existing preference file.

Native API basis: Apple's [Font Family resource](https://leopard-adc.pepas.com/documentation/mac/Text/Text-269.html)
and [Font Manager structures](https://leopard-adc.pepas.com/documentation/mac/Text/Text-277.html).
Only the documented bounded FOND association table is interpreted. Positive,
plain association entries must have a FONT/NFNT resource. RealFont alone can
accept outline sizes on later systems, so it is not the bitmap inventory.
Old FONDs can omit the fixed-width flag: the same printable glyph-width test as
the renderer supplies the classification. No Apple implementation code is copied.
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
