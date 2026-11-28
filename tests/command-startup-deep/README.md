# Deeper command lifecycle investigation

Baseline candidate2a5240a, original main15f6d41. See outputs/command-startup-deep.
Run at repository root on private clones only; same pinned Retro68 image and
Snow controls/seed as the initial startup pass. No hardware/network deployment.

- Build ordinary apps with tests/terminal-phase2/build.sh LABEL; profile adds
  -DCLARICE_COMMAND_PROFILE=ON. Every source timing hook is absent normally.
- run.py UNIQUE-LABEL BUILD [normal] stages unchanged accepted1979 tools and
  starts video-speed Snow. It refuses existing images and unmounts before use.
  Normal cases include builtins, basename,ls,cat,awk and a basename|cat pipeline,
  three ten-command batches, exact output/status and keyboard cancel/recovery.
- Ordinary normal pipeline first-time `time` covers its first stage only; use
  the full-pipeline profile or the enclosing sh batch for whole-pipeline timing.
  The unquoted CASE label routes through cat; analyze.py disambiguates that last
  label. CASE headings are outside time measurements. Fixture script/AST size
  differs from the initial pass, so do not directly ratio the old short-suite
  results against this expanded suite.
- Detailed probe exclusive stages sum exactly to total. Native API/allocator
  timing is a subset of each stage, not an additional cost. Pascal native API
  wrappers preserve their calling convention, including exported function pointers.
  Counts identify calls, not physical disk/cache-miss counts. Draw completion
  records first frame; stream-first is first stream write (possibly pipe spool).
- runtime-marks.py builds disposable basename/awk with entry/upstream/cleanup
  stage markers via the existing cli_port_stats binding. CP_MARKED=1 run.py uses
  these private variants. Never install them into production: they are probes
  requiring this profiling Core. No runtime contract/import names change.
- host.py runs actual loader failures,50 images/imports,namespace and shell tests;
  selected-host.py repeats failure tests through the new selected-native entry;
  identity-host.py checks actual FCB/catalog identity code and native failures.
- analyze.py verifies exact stage accounting, output/status and samples.
- CP_SCOPED=1 runs pipeline and nested-shell context probes. CP_RETAINED=1
  holds the expanded ordinary script AST under an unexecuted branch while
  running the same cleared-viewport probes, isolating the surrounding heap effect.
- CP_TIME=1 run.py LABEL BUILD normal traces each timed invocation in the exact
  ordinary script. Use TIMEPROFILE totals only: subsequent human-readable real
  lines include report I/O and are not measurements. Scope matches `time`, so
  pending presentation after dispatch is excluded; use the complete probe for
  first framebuffer. Includes native create/delete/seek/set-EOF pipeline work.

Reproduce the baseline profiler in a separate checkout at2a5240a by applying
`git apply --unidiff-zero tests/command-startup-deep/baseline-instrumentation.patch`, copying this test directory and building with
CLARICE_COMMAND_PROFILE. Original build-before.py/stack.py used the four captured
work/deep-*-before source files; regenerate them from that patched checkout if
repeating those helpers. Never swap source while another build is running.

The interrupted deep-before run used C rather than Pascal native wrappers and
is excluded. Final resource hashes, compiler stack frames, phase/call counts and
raw normal results are retained. Host capture latency is not guest render time.
