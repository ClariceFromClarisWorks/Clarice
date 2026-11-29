# Live HFS completion and directory listing

Development baseline 2026111983, product `846c867`, checkout `4fce0cf`. Measurements used fixed fast Snow, a 4 MiB 68000 Mac Plus, System 6.0.8, and disposable clones of the same HFS volume. A guest second is approximately 60 ticks. Physical SE acceptance is pending.

## End-to-end measurements

Medians of three runs. The folder contained 1,000 empty files named `e0000` through `e0999`. Completion ticks cover the complete first Tab operation. Foreground listing ticks come from `status runtime` immediately after typing `ls -P /tmp/completion/n1000` at the normal prompt. They include loading the utility and drawing its multi-column output. The time command runs its operand in script mode, so it was used only for the redirected file and wildcard tests.

| Operation | 1983 | Candidate |
|---|---:|---:|
| Command Tab, `gre` | 54 ticks | 21 ticks |
| Command Tab, ambiguous `sor` | 74 ticks | 37 ticks |
| Filename Tab, unique `e0000` | 318 ticks | 18 ticks |
| Filename Tab, absent prefix before first entry | 315 ticks | 17 ticks |
| Filename Tab, one character matching every entry | 440 ticks | 389 ticks |
| Filename Tab, unique last entry `e0999` | 318 ticks | 317 ticks |
| Foreground full listing, system RAM Cache off | 418 ticks | 417 ticks |
| Foreground 10-file listing, system RAM Cache off | 34 ticks | 34 ticks |
| Shell script, `ls -1 …/e000[01]` | 7.91 s | 4.13 s |
| Shell script, `ls -1 …/e099[89]` | 9.81 s | 9.51 s |
| Redirected `find` | 12.51 s | 7.61 s |
| Redirected `du -a` | 17.95 s | 9.76 s |
| Redirected `du -s` | 7.10 s | 7.66 s |

The one-character Tab still has to prove the shared prefix across all 1,000 entries. The final entry also requires a full scan. The `du -s` ranges overlapped (7.05–8.90 s and 6.90–8.36 s). Its summary bypasses the output buffer. [Individual runs and output fingerprints](measurements.json)

## What extra RAM buys

A separate experiment changed System 6's General control panel RAM Cache on disposable Snow PRAM. The same candidate and standard `ls` image were used for each configuration within each series. The raw catalog measurement reads 1,000 live File Manager records once, without drawing. Redirected listing times are three-run medians.

| System RAM Cache | Raw catalog, ticks | Redirected `ls -1`, s | Redirected `ls -l`, s |
|---|---:|---:|---:|
| Off | 248 | 7.38 | 7.36 |
| 128 KiB | 267 | 6.13 | 7.76 |
| 256 KiB | 210 | 5.38 | 7.26 |
| 384 KiB | 210 | 5.38 | 6.48 |
| 512 KiB | 209 | 5.66 | 6.50 |

At the prompt, the candidate with cache off took 419, 417 and 417 ticks. With 256 KiB it took 445, 357 and 373 ticks. The first listing was slower with the cache enabled and the next two were faster. A physical trial of 256 KiB is the useful starting point. The setting spends system-wide RAM and affects other applications. Clarice does not change the control panel.

## Implementation and checks

- Tab and shell wildcard expansion can stop after the last possible literal prefix on local classic HFS under System 6. Comparison only uses the ASCII letters and digits whose order is known. Other filesystems and System 7 retain full enumeration. A live directory binding removes duplicate lookups. Completing external command names can open the first PATH entry's executable header directly. Later PATH entries still check shadowing and symbolic links still resolve normally.
- Redirected `find` and `du` combine small writes into an optional 4,096-byte buffer. Allocation failure falls back to direct writes, and a required traversal frame takes priority. Normal terminal output streams immediately. Tests verified the full path sequence against independently constructed expected output, including ordering, totals, tab characters and line endings.
- Host checks covered case folding, quoted spaces, both Tab stages, PATH shadowing, links, escaped HFS names, ambiguous volumes, file and allocation errors, and cancellation. The existing disposable native filesystem fixture passed 121 injected filesystem errors, 20 cancellation points and three allocation failures. Native wildcard and byte-boundary checks passed with ASan/UBSan.
- The normal Snow build completed a filename through a keyboard Tab and listed the fixture. Command-period interrupted a redirected `find`, Ctrl+C interrupted a long Tab scan, both returned status 130, and the next command ran. In the diagnostic build, pending input was polled in 2–3 ticks and presented in 3–9 ticks, including a run with about 32 KiB free. Repeated normal listings reported zero retained command bytes and stable free heap/largest block within each configuration.
- Core MacBinary grew 640 bytes to 448,896. Linked Core text grew 720 bytes, initialized data fell 16 bytes, and BSS stayed at 41,464 bytes. In the matched normal listing runs after warm-up the candidate had 724 fewer free application-heap bytes. The shared inspection utility grew 1,004 bytes to 15,288. Completion allocates no new persistent heap storage. The standard `ls` utility image was the same in all foreground measurements.

## Alternatives tested

A native rename preserved the parent modification date, child count and volume write count. A Finder visibility change also escaped those checks. Treating those values as proof that a previous name list was still current could silently lose a rename or return a hidden entry. Apple's description also explains why indexed reads are sensitive to concurrent changes. [Apple Technical Note FL31](https://leopard-adc.pepas.com/technotes/fl/fl_31.html)

Large jumps through the catalog index saved some total ticks but a single synchronous call held the event loop for 107 ticks. Sequential calls peaked at two ticks in the same test. A larger application-side listing buffer and a standalone smaller `ls` image failed to produce a consistent large-directory improvement. The existing shared listing image was retained. [Reproducing the completion probes](../../tests/completion/README.md)

## Follow-up on full listings and late matches

On the same 1,000-file System 6.0.8 Snow fixture, four matched first-Tab trials gave 328 → 157.5 ticks for all 1,000 matches, 320 → 148 for the last file and 306.5 → 146 for an absent late prefix. The first file stayed around 19–20 ticks. The candidate reads live endpoints up to 24 ranks apart on local classic HFS. It skips an interval only when its ordering proves the result. Candidate broad trials included one 268-tick run. A timing build found one 109-tick File Manager call from index 944 to 968; ordinary calls took a few ticks. Injected typing and Ctrl+C were processed in three ticks and visible in four, including at 33 KiB free. These timings are samples, not a worst-case guarantee. The prefix proof uses the distinct case-folded weights of ASCII letters and digits in classic HFS. [HFS comparison implementation](https://raw.githubusercontent.com/torvalds/linux/master/fs/hfs/string.c)

The median foreground listing fell from 417 to 387 ticks. Eight-cell columns fit more short names on a row. Event checks still occur after a slow read and at least every four names on a partial row. Redirected output for the 1,000 names matched all 6,000 expected bytes. A real Snow Finder rename appeared immediately in both Tab and the next listing. The Core MacBinary grew 384 bytes and the listing CLX grew 52 bytes. The normal command retained zero bytes, with the same 324,936-byte largest free block as the prior candidate.

A 33,000-byte purgeable cache gave 89–92 ticks on repeat with disk history disabled. With history and measurement-file writes on the same volume, safe invalidation increased the median to 447 ticks. The candidate uses live File Manager reads. A separate fixture-specific sector experiment read the actual catalog names using 8 KiB of scratch space. It displayed the complete directory in 164 ticks and reproduced the 6,000 output bytes. That experiment knew the disk locations beforehand. [Guest records](large-directory-runs.json)
