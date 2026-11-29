"""Isolate the observed mixed-workload listing variance on fresh matched media."""
from pathlib import Path
import sys
# Reuse the exact catalog media/controller and result extraction, with only the
# workload list reduced. Source and payloads are never edited for this check.
s=Path('tests/hfs-reconciliation-1985/catalog.py').read_text()
s=s.replace("('ls -1','ls -lah','find','du -a','du -s')","('ls -1','ls -lah')")
s=s.replace("for trial in range(3)","for trial in range(5)")
s=s.replace("s.count('remaining=0')==31 and s.count('rc=0')==39 and s.count('rc=1')==3", "s.count('remaining=0')==21 and s.count('rc=0')==35 and s.count('rc=1')==5")
exec(compile(s,__file__,'exec'))
