# Build 2026111983 sed integration

The starting main was aa434e2 (1982 product 555ffd4). The candidate ef562ef and main share ancestor 1ddaa34. Product commit 846c867 selects the qualified port adaptation and five test files byte-for-byte and advances the build stamp. The 49 other utility payloads match 1982 byte-for-byte.

## Matched performance

Normal 68000 Snow ran the sealed 1982 and 1983 sed executables under the same ordinary 1983 Core, alternating variants with the qualification fixtures. Figures are median guest runtime ticks including loading, three runs per cell. Each fixture consists of 16-byte records. Output sizes, hashes, exit statuses, load ticks and each repetition are recorded in [snow.json](snow.json).

| Input | Literal 1982 | Literal 1983 | Reduction | Capture 1982 | Capture 1983 |
|---|---:|---:|---:|---:|---:|
| 1 KiB | 237 | 159 | 33% | 179 | 180 |
| 8 KiB | 952 | 290 | 70% | 460 | 466 |
| 32 KiB | 3393 | 730 | 78% | 1424 | 1425 |
| 64 KiB | 6657 | 1331 | 80% | 2690 | 2703 |

The shortcut accepts parsed ASCII alphanumeric literals of 1–15 bytes and ASCII input lines up to 256 bytes. The ordinary compiled regex remains available for previous-pattern reuse and fallback. The existing regex and libc imports and CLX 1.11 contract are retained.

## Correctness and memory

- Host tests passed 19 upstream comparisons, 35 boundary comparisons and 228 differential cases, including errors and side files. Twelve deterministic cancellation cases passed.
- All 88 paired Snow trials matched output and exit status across variants, covering global/numbered replacement, captures, previous patterns, addresses, escaping, zero-length matches, invalid regex and memory exhaustion. Both exhausted invocations returned 2, the following commands returned 0 and every trial reported zero retained command allocations. A separate guest run verified pipeline and redirected output, diagnostics, both interruption keys and prompt recovery. Each keyboard cancellation returned 130.
- The literal workload's peak command allocation fell from 13,464 to 11,416 bytes. The 64 KiB capture workload used 13,084 bytes in both variants. The post-exhaustion largest block was 343,032 bytes in both. The sed executable grew by 344 bytes to 66,992 bytes and its loaded image grew by 256 bytes to 47,232. The application partition remains 768 KiB. The optimisation adds no resident cache.
- All 50 sealed utilities passed package/import validation and the installed copies passed on the disposable guest. The native scroll regression matched the 1982 timings of 33.80, 33.28 and 33.28 guest seconds, with zero pixel mismatches over 21 bursts, 20 views and 144 scrollbar comparisons. The installed-font Preferences migration and relaunch showed Monaco 9 at 66 × 24. These measurements apply to Snow. Physical-SE timings remain unmeasured.

## Distribution

[Package verification](verification.json) covers the ZIP, native StuffIt installer, updater USTAR, source companion and checksums. Native extraction verified both forks and Finder identity of all three applications. The installer includes 50 utilities and 28 notice files. All 1,321 source members matched the source manifest, including the port adaptation and build preparation script from the product commit.

[Staging readback](staging.json) and the [file manifest](Manifest-1983.json) identify the immutable HTTP and Macintosh Exchange AFP staging directories. The active development updater remains on 1982. Earlier distributions, recovery material and release tags are preserved.
