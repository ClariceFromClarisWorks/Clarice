from pathlib import Path
import subprocess
r=Path.cwd();pairs={'src/module.inc':'work/deep-module-before.inc','src/shell.c':'work/deep-shell-before.c','src/sh.inc':'work/deep-sh-before.inc','src/clx-record.inc':'work/deep-record-before.inc'};saved={p:(r/p).read_bytes() for p in pairs}
try:
 for p,q in pairs.items():(r/p).write_bytes((r/q).read_bytes())
 subprocess.run(['sh','tests/terminal-phase2/build.sh','startup-deep-before-fixed','-DCLARICE_COMMAND_PROFILE=ON'],check=True)
finally:
 for p,b in saved.items():(r/p).write_bytes(b)
