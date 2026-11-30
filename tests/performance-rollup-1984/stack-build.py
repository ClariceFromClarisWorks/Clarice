"""Private source-copy probe, not a production stack or scheduling change."""
from pathlib import Path
import shutil,subprocess,sys
root=Path.cwd();lab=root/'work/rollup-stack-lab';lab.mkdir(exist_ok=False);shutil.copytree(root/'src',lab/'src');(lab/'work/update-command').mkdir(parents=True)
for n in ('SelfUpdateData.r','clarice.clx'):shutil.copyfile(root/'work/update-command'/n,lab/'work/update-command'/n)
p=lab/'src/app.c';s=p.read_text();at=s.index('static void execute(void);')
s=s[:at]+'''static int room_active,room_guard;static long room_min;
static __attribute__((noinline)) long stack_room(void){unsigned long sp;__asm__ volatile("move.l %%sp,%0":"=d"(sp));long left=sp-(unsigned long)LMGetApplLimit();if(room_active&&left<room_min)room_min=left;return left;}
int room_stop(void){if(room_active&&stack_room()<8192){room_guard++;return 1;}return 0;}
'''+s[at:]
# Same cases as the qualification, with native status/limit transcripts retained.
s=s.replace('int main(void) {',r'''static void stack_cases(void){
 unsigned char name[]="\pMacintosh SE:stack-results";short ref;HCreate(0,0,name,'CLRC','TEXT');if(HOpen(0,0,name,fsWrPerm,&ref))return;
 const char *cases[]={"sh \"/mnt/Macintosh SE/SE Startup AB/verify\" >/tmp/csab/before-verify.txt 2>&1","sh /tmp/n7","sh /tmp/n6","sh /tmp/n5","sh /tmp/n0","f() { f; }; f >/tmp/function-limit 2>&1","pwd",0};
 for(int i=0;cases[i];i++){char b[180];room_min=2147483647;room_guard=0;long start=stack_room();strcpy(input,cases[i]);cursor=strlen(input);room_active=1;execute();room_active=0;long n=snprintf(b,sizeof b,"%d status=%d start=%ld sampled_min=%ld guard=%d heap=%ld largest=%ld\n",i,shell_status,start,room_min,room_guard,FreeMem(),MaxBlock());FSWrite(ref,&n,b);FlushVol(name,0);}
 long n=10;FSWrite(ref,&n,"STACK-END\n");FSClose(ref);FlushVol(name,0);}
int main(void){''')
s=s.replace('while (!done) {',' while(!done){static int tested;if(!tested&&FrontWindow()==win){tested=1;stack_cases();}')
p.write_text(s)
p=lab/'src/sh.inc';s=p.read_text();import re
for name in ('simple','dispatch','command_body','source','andor'):
 s,n=re.subn(r'(static int sh_'+name+r'\([^;\n]*?\)\{)',r'\1if(room_stop())return 2;',s);assert n==1,(name,n)
p.write_text('extern int room_stop(void);\n'+s)
image='ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c'
subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(root)+':/src',image,'sh','-ec','cmake -S /src/work/rollup-stack-lab/src -B /src/work/rollup-stack -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake\ncmake --build /src/work/rollup-stack -j4'],check=True)
