# Shell gate and workstream reconciliation

Actual starting main33ef74f, reported published development product846c867/build1983.
Main33ef74f already includes reviewed Telnet authentication/prerequisites. They are
preserved unchanged as baseline source; no networking experiment is imported.
Candidate5f6d6de has4fce0cf as sole parent and applies cleanly to33ef74f as796e3b2.
The source diff is exactly sh.inc, mrsh ast.c and parser/word.c; the fourth file is
an ownership test. No event loop, loader, HFS reader, runtime import or partition
change. Terminal a74171f, CLX107c9f2/4120011, sort6b921a5, bitmap8bf4248 and
monospaced78859c4 are verified ancestors. Sed ef562ef was already selected by846c867:
production sed adapter and preparation script match it byte-for-byte. No duplicate
sed cherry-pick. Excluded173bbe5/d97b093/a06aa72 are not ancestors of the trial.

## Stack decision

Native68000 compiler frames: simple command3456→3504 bytes (+48), external
dispatch2796 unchanged, source44 unchanged. The per-call local argument vector
accounts for the observed cumulative recursive increase. An independent private
source-copy diagnostic lowers its emergency guard from the earlier16KiB to8KiB.
At the production recursive execution limit, baseline/candidate both return2 with
**zero guard trips**, minimum sampled headroom13876→13248 bytes (−628). Subsequent
pwd succeeds. The ordinary uninstrumented pair also returns2 for function/source
limits, recovers to pwd, reuses copied functions37 times including a pipeline and
reports zero retained command allocations. No new practical failure was observed.

One63-AND script succeeds in both diagnostic builds (minimum20116→19980). More
extreme multi-file AND-chain cases hit the8KiB diagnostic in both (8060/7904).
Those inherited combinations do not acquire a new supported nesting guarantee.
The emergency guard is diagnostic-only; production retains its existing source,
execution and parser limits. Samples are not a universal high-water bound for
arbitrary external programs or Toolbox callbacks. The exact measured margin and
unchanged limit/recovery behavior support integration; no speculative stack-frame
redesign or scheduler work is included. Physical stress acceptance remains planned.

## Semantics and ownership

Host ASan/UBSan:48 shell comparisons,3 cancellation cases,11 compound ownership/
control checks,196 adapter-allocation faults,18 compound allocation positions,
parser-constructor failure, compact-literal forced failure, vector growth0–67,
function copies/reuse and late syntax error pass. The64/65 AND boundary, inverted
pipelines and here-doc allocation failures retain behavior. Inline literal ownership
is distinguished by its own embedded-string pointer; copied nodes use the existing
allocation/free path. Only completed owned top-level statements are consumed;
function/loop bodies remain reusable. No retained command allocation observed.

Ordinary candidate: Ctrl+C and Command-period return130, next commands recover;
BusyBox vi opens/navigates/quits, next command writes its marker, source unchanged.
Sed host differential228 cases/12 deterministic cancellations pass. Fresh ordinary
Core pair runs the actual66992-byte qualified sed for literal/capturing-regex output
checks, six successful invocations each with zero owned remaining. First sed-core
fixture accidentally retained an older seed sed; exclude unsuffixed sed-core logs.
A setup-only keyboard run lacked a host '-' mapping and is excluded; keys2 is the
complete successful run. Neither setup issue changed product code or acceptance.

## Performance gate

Fresh normal68000/noFPU pair on the same System6 MultiFinder/4MiB fixture and pinned
managed1983 utilities. Three repetitions, guest ticks (not capture latency), full
operation including wrapper/output. Full verify30258→13587 median (55.1% less),
100 appends8074→2578 (68.1%), short ten pwd109→61, basename435→358, ls443→379.
Raw cases and separate large/short context results are in benchmarks.json. The
larger harness retains more AST and must not be mixed with short-harness totals.
All30 ordinary statuses are0 and verify transcripts contain50 successful checks
and VERIFY-FAILED:0. Candidate improves free/largest-block availability in script
context; final coherent-build costs and combined acceptance follow in REPORT.md.

Decision: pass the shell qualification gate. Integrate the exact source candidate,
run the coherent package/utility/font/terminal checks, and stage only. Do not
activate the updater, push, tag, touch physical hardware or import excluded work.
