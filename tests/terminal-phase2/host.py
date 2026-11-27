"""Compare visible models with the pre-change compositor; guard unused rows."""
from pathlib import Path
import subprocess

root=Path(__file__).resolve().parents[2]
source=(root/'src/app.c').read_text()
baseline=subprocess.check_output(['git','show','ef772c6:src/app.c'],cwd=root,text=True)
def body(s):
    return s[s.index('static void input_position'):s.index('static void pstr')]
head=(root/'tests/terminal/viewport-host.py').read_text().split("code=r'''",1)[1].split("'''+s[a:b]",1)[0]
# Exercise the real capped/continuation prompt, including empty inputs where
# formatting can now be skipped. The older viewport fixture's fixed four-byte
# prompt does not obey the product's cap at narrow widths.
head=head[:head.index('static int prompt_prefix')]+r'''
static int continuing;
static const char *test_prompt;
static void shell_prompt(char *p,size_t cap){snprintf(p,cap,"%s",test_prompt);}
'''+source[source.index('static int prompt_prefix'):source.index('/* Cursor is composed')]
old=body(baseline)
for name in ['input_position','viewport_live_first','compose_input']:
    old=old.replace(name,'old_'+name)
code=head+old+body(source)+r'''
static unsigned rng=68000;
static unsigned next(void){rng=rng*1664525u+1013904223u;return rng;}
int main(void){
 char before[40][COLS],after[40][COLS];long a,b;int ap,bp;
 for(int test=0;test<30000;test++){
  columns=1+next()%130;visible=next()%38;current_line=next()%400;oldest_line=current_line>127?current_line-127:0;
  busy=next()>>31;tty_reading=next()>>31;completing=next()>>31;completion_wait=next()>>31;
  searching=(next()%8)==0;paging=(next()%8)==0;background=next()>>31;
  continuing=next()>>31;test_prompt=test%2?"/ > ":"/a/much/longer/working/directory > ";
  scrollback=next()%2?0:next()%150;
  for(int r=0;r<ROWS;r++){int n=next()%(columns+1);memset(text[r],0,COLS);memset(text[r],'A'+r%26,n);wrapped[r]=next()>>31;}
  int n=next()%1024;for(int i=0;i<n;i++)input[i]=next()%12?'x':'\n';input[n]=0;cursor=next()%(n+1);strcpy(search,"match");
  if(test%4==0){input[0]=0;cursor=0;text[current_line%ROWS][0]=0;}
  assert(old_viewport_live_first()==viewport_live_first());
  memset(after,0xa5,sizeof after);old_compose_input(before,&a,&ap);compose_input(after,&b,&bp);
  assert(a==b&&ap==bp&&!memcmp(before,after,(visible+1)*COLS));
  for(unsigned i=(visible+1)*COLS;i<sizeof after;i++)assert(((unsigned char*)after)[i]==0xa5);
  /* The new early rejection cannot discard an admissible dense viewport. */
  if(!busy&&!scrollback)assert(b+visible>=current_line);
 }
 puts("PASS 30000 pre/post visible-model and viewport comparisons, including 7500 empty inputs, real capped/continuation prompts, widths 1..130, unused-row canaries and live-input dense-path rejection; wraps, explicit newlines, ring history, selection metadata, search, paging, canonical input and background caret");
}
'''
out=root/'work/terminal-phase2-host';out.mkdir(parents=True,exist_ok=True)
(out/'host.c').write_text(code)
subprocess.run(['cc','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',str(out/'host.c'),'-o',str(out/'host')],check=True)
subprocess.run([str(out/'host')],check=True)
