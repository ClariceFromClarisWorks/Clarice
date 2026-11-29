from pathlib import Path
import subprocess
out=Path('outputs/performance-rollup-1984/host.txt');Path('outputs/utility-correctness').mkdir(exist_ok=True);Path('outputs/parser-safety').mkdir(exist_ok=True)
with out.open('w') as log:
 def run(cmd):subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT,check=True)
 run(['sh','scripts/test-shell.sh'])
 for p in ['tests/shell/compound-failures.py','tests/shell/elastic-failures.py','tests/shell/compound-oom.py','tests/shell/parser-oom-probe.py','tests/cooperation/separated/shell-ownership.py','tests/performance-rollup-1984/host-extra.py','tests/ports/sed-literal-host.py']:
  run(['python3',p])
print(out.read_text())
