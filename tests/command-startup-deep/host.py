from pathlib import Path
import subprocess,json,re
r=Path.cwd();out=r/'outputs/command-startup-deep/host.txt';w=r/'work/command-startup-deep';w.mkdir(exist_ok=True)
with out.open('w') as log:
 def run(c):subprocess.run(c,stdout=log,stderr=subprocess.STDOUT,check=True)
 run(['cc','-std=c99','-g','-fsanitize=address,undefined','-Wno-multichar','tests/commands/update-host.c','-o',str(w/'loader')]);run([str(w/'loader')])
 for mode in ['--pressure','--receipt-memory']:run([str(w/'loader'),mode])
 rows=json.loads((r/'outputs/terminal-final-integration/verification.json').read_text())['utilities'];pub=r.parent/'Clarice-Main-SelfUpdate-Merge/work/vi-standard-1979/repository'
 exp=w/'exports';exp.write_text('\n'+'\n'.join(sorted(re.findall(r'CLX_IMPORT\("([^"\n]+)"',(r/'src/clx-imports.inc').read_text())))+'\n')
 run([str(w/'loader'),str(exp),*[str(pub/x['payload']) for x in rows]])
 for f in ['tests/commands/dispatch-host.py','tests/commands/imports.py','tests/namespace/resolve-info.py','tests/namespace/volume-host.py','tests/namespace/rename-host.py']:run(['python3',f])
 files=['ast.c','array.c','buffer.c','arithm.c','parser/parser.c','parser/program.c','parser/word.c','parser/arithm.c']
 run(['cc','-std=c99','-g','-fsanitize=address,undefined','-Wno-multichar','-Isrc/vendor/mrsh/include','-Itests/shell','-Isrc','tests/shell/host.c',*['src/vendor/mrsh/'+s for s in files],'-o','work/sh-host'])
 run(['python3','tests/shell/compare.py'])
print(out.read_text())
