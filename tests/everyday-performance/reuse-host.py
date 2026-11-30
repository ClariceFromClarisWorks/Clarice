"""Exercise value aliasing, export state, scope restoration and growing OOM."""
from pathlib import Path
import subprocess
r=Path.cwd();d=r/'work/everyday';s=(r/'tests/shell/host.c').read_text().split('int main(int argc,char **argv){')[0]
s=s.replace('#include "alloc.h"','#include "../../tests/shell/alloc.h"')
s+=r'''
#include <assert.h>
int main(void){
 assert(!env_assign("x","abcdef"));assert(!env_set("x"));
 struct sh_env *old=env_find(sh_env,"x");size_t calls=host_calls;
 assert(!env_assign("x",old->value));assert(env_find(sh_env,"x")==old);
 assert(!strcmp(old->value,"abcdef")&&(old->flags&SH_ENV_EXPORT));
 assert(host_calls==calls);assert(!env_assign("y","other"));
 assert(!env_assign("x","ghijkl"));assert(sh_env==old&&!strcmp(old->value,"ghijkl"));
 size_t live=host_live;assert(!env_assign("x",old->value+4));old=env_find(sh_env,"x");assert(!strcmp(old->value,"kl")&&host_live==live-4);
 char fail[32];snprintf(fail,sizeof fail,"%lu",(unsigned long)host_calls+1);
 setenv("CLARICE_SHELL_FAIL_ALLOC",fail,1);assert(env_assign("x","long replacement")==-1);
 assert(!strcmp(env_get("x"),"kl")&&(old->flags&SH_ENV_EXPORT));
 unsetenv("CLARICE_SHELL_FAIL_ALLOC");assert(!env_assign("x","long replacement"));
 assert(!env_set("unsetvar"));assert(!env_assign("unsetvar",""));
 assert((env_find(sh_env,"unsetvar")->flags&3)==3);
 assert(!shell_run("x=outer; f() { for x in a bb ccc; do :; done; }; sh -c 'x=inner'; test \"$x\" = outer; f; test \"$x\" = ccc"));
 sh_functions_free(sh_functions);free(sh_owned_args);env_free(sh_env);assert(!host_live);
 puts("PASS alias, in-place ordering/export/unset state, growing OOM preservation, nested scope, zero retained allocations");
}
'''
p=d/'reuse-host.c';p.write_text(s)
files=['ast.c','array.c','buffer.c','arithm.c','parser/parser.c','parser/program.c','parser/word.c','parser/arithm.c']
subprocess.run(['cc','-std=c99','-g','-fsanitize=address,undefined','-Wno-multichar','-I',str(r/'src/vendor/mrsh/include'),str(p),*[str(r/'src/vendor/mrsh'/f) for f in files],'-o',str(d/'reuse-host')],check=True)
subprocess.run([str(d/'reuse-host')],check=True)
