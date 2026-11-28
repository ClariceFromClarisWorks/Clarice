# Native monospaced font acceptance

Baseline c5482f6, verified development 2026111981. Build ordinary Core with
`tests/terminal-phase2/build.sh mono-normal`; use the existing generated updater
payload from that verified build. No updater payload, partition or build number
change is needed for this isolated candidate.

The Font Manager/FOND basis is documented in tests/font-preferences/README.md.
The candidate requires a bounded plain FOND association, an installed FONT/NFNT,
RealFont and equal positive CharWidth results for ASCII 32–126 at that exact size.
Family flags and names do not override metrics. Original FONT resources retain
the legacy resource-ID fallback. Existing supported range stays 6–24 points.
Discovery occurs only at configuration/menu creation. Font Manager can retain its
own width tables; Clarice introduces no new persistent owner or allocation.

Run tests/font-preferences/host.py (ASan/UBSan actual helper extraction), choices.c,
terminal/preferences-noop.py, menu-noop.py and terminal-phase2/host.py.
Host fixtures include a third-party family name with menu punctuation, a false
fixed-width declaration, zero metrics, per-strike disagreement, missing bitmaps,
resource state restoration, allocation failures and repeated cleanup.
These mocked resources are not evidence that those fonts are installed in Snow.

Use font-preferences/snow.py LABEL diag BUILD with an opt-in usability/font
probe build. The normal modes migration/proportional/missing/valid use ordinary
Core and saved Monaco11/Geneva12/absent-family/Monaco12 configurations. Their
real Preferences OK writes saved.conf; restart.py exercises quit/relaunch.
`prefs` uses direct terminal output, so font-before/after redirection can be empty;
inspect saved.conf and screenshots, not those empty files, for font identity.

ordinary.py LABEL BUILD runs three timed native-scroll checks on private System6
Snow disks at Monaco9/80 columns. Timings are guest ticks (time prints seconds
truncated from ticks). The broad unqualified scrollbench failed on unchanged
baseline at 66 columns; this is excluded as acceptance evidence and retained in
outputs/native-mono for transparency. Do not silently convert it to a pass.

No running disk is mounted, no physical Macintosh is used and no distribution
is created. Source/build hashes, exact options, limitations and results accompany
the report in outputs/native-mono.
