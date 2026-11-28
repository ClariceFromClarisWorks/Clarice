"""Use the pinned accepted implementation as a differential oracle."""
from pathlib import Path
import subprocess
root=Path.cwd();work=root/'work/terminal-resize-host';work.mkdir(exist_ok=True)
old=subprocess.check_output(['git','show','0f6e2b7:src/reflow.c'])
(work/'original.c').write_bytes(old)
flags=['cc','-O2','-g','-fsanitize=address,undefined','-Isrc']
subprocess.run(flags+['-Dterminal_reflow=original_terminal_reflow','-c',str(work/'original.c'),'-o',str(work/'original.o')],check=True)
for source,name,extra in [('tests/terminal/reflow.c','existing',[]),('tests/terminal-resize/reflow-differential.c','differential',[str(work/'original.o')])]:
 subprocess.run(flags+[source,'src/reflow.c',*extra,'-o',str(work/name)],check=True)
 subprocess.run([str(work/name)],check=True)
