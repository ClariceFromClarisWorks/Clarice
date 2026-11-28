# NetBSD sort on Clarice

Source is NetBSD/src revision 2d14a5ac52347c15248c19373f50b36d52ef8cf4,
usr.bin/sort. Original URLs and SHA-256 values are in
`src/vendor/netbsd-sort/UPSTREAM.json`; source notices and
`licenses/netbsd-sort.txt` accompany redistribution.

This preserves the qualified campaign candidate: upstream radix/merge sorting,
16 KiB initial input blocks, a 32 KiB spill threshold and 2,048 record
pointers (working-set thresholds, not input limits), elastic long records, runtime-owned HFS temporary files, C-byte
locale, stable tie handling, NUL records, and general/human numeric keys.
`-g`/`-h` use the runtime's binary64 conversion and fixed 20-byte radix keys.
The adapter copies argv because upstream option parsing rewrites it. The
existing runtime owns allocations and spool cleanup on errors/cancellation.

No output replacement (`-o`), alternate temporary directory, month/version
sorting or locale collation is claimed. Unique equal-key representatives may
differ across spill runs. Full memory exhaustion remains possible even when
spilling; tests must use the normal application partition for acceptance.

Merge records and numeric scratch start at 1 KiB and grow on demand. Check
mode uses the same elastic record growth rather than accepting long records
as EOF. Key options inherit final global flags independent of argument order;
field delimiters must be one byte. Native tests use the unchanged application
partition; no available-memory reserve is consumed deliberately.
