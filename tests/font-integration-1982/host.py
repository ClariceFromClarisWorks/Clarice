from pathlib import Path
import subprocess
out=Path('outputs/font-integration-1982/host.txt')
with out.open('w') as log:
 def run(args):subprocess.run(args,stdout=log,stderr=subprocess.STDOUT,check=True)
 for path in ['tests/font-preferences/host.py','tests/terminal/preferences-noop.py','tests/terminal/menu-noop.py','tests/terminal-phase2/host.py','tests/commands/imports.py','tests/commands/dispatch-host.py','tests/command-startup-deep/host.py','tests/command-startup-deep/selected-host.py']:
  run(['python3',path])
 for name,path in [('choices','tests/font-preferences/choices.c'),('preferences-format','tests/preferences/format.c')]:
  run(['cc','-Isrc','-fsanitize=address,undefined',path,'-o','work/font-integration-1982/'+name]);run(['work/font-integration-1982/'+name])
print(out.read_text())
