from pathlib import Path
import subprocess
r=Path.cwd();p=r/'work/command-startup-deep/selected-host.c';s=(r/'tests/commands/update-host.c').read_text().replace('../../src/',str(r/'src')+'/');needle='#include "'+str(r/'src/module.inc')+'"';assert needle in s
s=s.replace(needle,'#define module_run module_run_unselected\n'+needle+'\n#undef module_run\nstatic int module_run(const char *path,int argc,char **argv){char native[PATH_CAP];if(resolve(path,native))return module_load(path,argc,argv,1);return module_load_selected(path,argc,argv,native);}')
p.write_text(s)
subprocess.run(['cc','-std=c99','-g','-fsanitize=address,undefined','-Wno-multichar',str(p),'-o',str(p.with_suffix(''))],check=True)
subprocess.run([str(p.with_suffix(''))],check=True)

for mode in ['--pressure','--receipt-memory']:subprocess.run([str(p.with_suffix('')),mode],check=True)
