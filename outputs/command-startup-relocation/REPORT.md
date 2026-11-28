# CLX startup relocation acceptance

The candidate extends 107c9f2's invocation-local path, catalog and volume reuse on the startup branch. A two-pass C walk validates all relocation records before applying any patch. It keeps the existing CLX word accessors, two open-file identity checks, receipt and checksum policy, error paths, heap admission and allocation lifetimes. It adds zero cache bytes and keeps the 768 KiB partition.

Matched ordinary 4 MiB System 6 Snow Plus, 68000 without FPU, 60 Hz guest ticks. Three ten-command batches per case, 66×24 Monaco 9, video pacing. Median ticks are below. The independent private rebuild of the pathname candidate exactly matched its normal resource fork. A final build of the submitted module on the committed 107c9f2 sources also exactly matched the tested candidate resource fork.

| Ten commands | Original 15f6d41 | Path/catalog 107c9f2 | With relocation change |
|---|---:|---:|---:|
| basename | 764 | 676 | 673 |
| ls | 713 | 626 | 624 |
| cat | 726 | 641 | 638 |
| awk | 1465 | 1380 | 1349 |
| basename piped to cat | 1475 | 1296 | 1289 |

The independent matched ten-awk batches improved from 1477/1380/1377 to 1446/1349/1346. In a compact ordinary script, nine warmed installed-policy trials reduced relocation from median 17 to 14 ticks and full shell completion from 102 to 97. Strict-policy shell completion was 331 to 330. Reads remained around 41–42 ticks. All 20 answers per build matched 42. Native-word-access alternatives gave lower inner-loop timings but expanded-script awk medians of 1415 or 1394 ticks. Only the C walk is included.

Both routes passed host loader, low-memory and receipt-preservation checks. All 50 standard utilities passed guest package checks. A truncated input returned 126, followed by a successful awk invocation. Normal output, errors and keyboard cancellation 130 matched. Final three ordinary samples on both builds had 299458 B free / 298248 B largest with zero tracked remaining. Resource fork 445423 B, MacBinary 445568 B and BSS 41464 B are unchanged. The loader's compiled local frame fell 4 B. The guest has the existing System 6.0.8 media/0607 runtime-report discrepancy. No physical timing or build-1980 integration is claimed.

The adjacent measurements file contains command arguments as defined in tests/command-startup-deep/run.py, the three ordinary batches per case keyed by workload, the focused awk trials, and normal resource identities. In its ten-command section, original/before/after come from the coordinated startup acceptance; ref/walk/words/combined are the independent ordinary builds. See also the prior command-startup-deep report for retained-script allocation costs and identity validation.
