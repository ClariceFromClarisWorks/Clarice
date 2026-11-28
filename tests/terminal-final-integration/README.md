# Corrected terminal integration acceptance

Candidate `2c2bcad`, prepared integration product `a74171f`, previous local main
`f02cbfe`. Run only in a private worktree; no physical-device or publishing tools
are used. The existing pinned Retro68 wrapper builds `integrated-normal`,
`integrated-bench` (CLARICE_TE32K_BENCH) and `integrated-events`
(CLARICE_USABILITY_DIAGNOSTICS, CLARICE_DRAW_DIAGNOSTICS, CLARICE_PHASE2_PROFILE).
Use accepted 1979 updater input resources; never regenerate release packages.

- `verify.py`: compares every resource of all three binaries with the accepted
  corrected artifacts; checks runtime scope, all 50 accepted standard1979 tool
  hashes, CLX format/checksums, runtime requirements and import bindings.
- `run.py`: existing matched main/event/ordinary Snow drivers with recorded pins,
  independent disk clones, original normal-script/profile fixtures. Sequential
  runs; refuses existing disk labels. Timing is guest ticks, not capture time.
- `utilities.py`: after the preceding guests stop, prepares another private disk,
  copies the exact50 tools to a temporary guest folder, runs `appinstall check` for
  each through the real Core loader, and checks a pipeline and invocation cleanup.
  This is compatibility acceptance, not a complete behavioural retest of50 tools.
- `analyze.py`: validates fresh logs,12 cross-build pixel comparisons, event
  assertions, both Finder modes' input/cancellation/recovery/heap results and50
  guest compatibility checks; compares fresh timings with labelled accepted data.

Machine-local input paths and binary hashes are retained in verification and
preservation records. Main timings use normal-video speed; the existing diagnostic
event matrix uses uncapped guest execution and normal-video manual gestures.
Do not combine those timing tables. Preserve the accepted baselines as read-only
inputs. These scripts neither merge nor push.
