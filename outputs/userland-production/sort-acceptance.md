# NetBSD sort production candidate

Private build 2026111979, based on accepted terminal baseline15f6d418. Not
merged or published. Ready for isolated integration; no hardware acceptance.

Reuses pinned NetBSD upstream and exact campaign candidate. Small corrections:
argument ownership, final global/key flag ordering, strict one-byte delimiter,
32KiB spill threshold, 1KiB elastic merge/scratch buffers, and elastic -c/-C
records. Negative control confirmed previous false success on descending70KiB
records; corrected check reports disorder. Existing -o rejection preserved.
Unique equal-key representatives may differ across spill runs.

## Matched normal68000/System6.0.8 Snow, 768KiB application partition

Three repetitions, same disposable seed and compact shell driver, ~337KiB free.
Times are median guest seconds (60Hz TickCount), including loading and native
I/O, not physical SE measurements or isolated CPU time. All successful outputs
byte-verified; failure times are not speed comparisons.

|Input|Current lexical|NetBSD lexical|Current numeric|NetBSD numeric|
|---|---:|---:|---:|---:|
|1KiB|2.21|2.05|3.40|2.38|
|8KiB|9.66|3.71|19.55|4.21|
|16KiB|18.30|10.68|39.03|11.53|
|64KiB|OOM(status2)|37.81|OOM(status2)|43.55|

Tracked peaks:1KiB13,516→45,255B;8KiB83,596→71,882B lexical;
16KiB159,148→71,882B;64KiB candidate71,882B lexical/74,371B numeric.
Small1KiB memory grows~32KiB, offset by bounded ordinary/large working set.
No permanent allocation/cache. CLX29,824→42,368B (+12,544); image20,864→30,080B.

Native system heap84,760B and largest84,450B unchanged. Every command reports
zero retained allocations. Script variables account for196B application-heap
difference across the full loop; per-invocation free heap is stable. Initial
unrolled-driver and oversized-merge failures are preserved privately, not
presented as accepted performance. The initial16KiB allocation alone was not
sufficient: upstream's64KiB per merge-record allocation caused genuine failure.

## Correctness and cleanup

158 independent ASan/UBSan host cases:39 ordinary/fault,24 extended flags/spills,
31 option order/invalid syntax,64 long-check/allocation-failure cases. Shell argv
unchanged, protected output untouched, temporary files reclaimed. Includes
-n/-g/-h/-r/-s/-u/-z/-k/-t/-b/-d/-f/-i/-c/-C and multiple files.
Normal Core loader verifies and executes candidate.48 matched guest calls;
real Command-period cancellation130 and subsequent command0. No native
clarice-sort-* spool files remain. Existing HFS runtime supplies data-fork
reads and owned temporary files; no metadata or filesystem API changes.

The qualification Core also contained the isolated less1.12 export; sort itself
requires only runtime1.9 and imports no new symbols. Integration must retain
existing1.11 for the independently accepted sort-only change. Parent owns clean
combined rebuild/seal and ordinary old-Core upgrade verification. The initial
full build's less link check failed on missing local strspn, corrected afterward;
all38 actual CLX images then passed the existing production validator. No claim
of a sealed or published distribution is made here.
