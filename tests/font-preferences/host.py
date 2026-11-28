"""Run the actual native menu helpers against deterministic Toolbox fixtures."""
from pathlib import Path
import re,subprocess
root=Path(__file__).resolve().parents[2];out=root/'work/font-preferences';out.mkdir(parents=True,exist_ok=True)
source=(root/'src/font-preferences.inc').read_text()
source=re.sub(r'\(const unsigned char\*\)"\\p([^"\n]*)"',lambda m:'pascal_text("'+m[1]+'")',source)
head=r'''
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define noErr 0
typedef unsigned char Style;
typedef unsigned char **Handle;
typedef struct {short txFont,txSize;Style txFace;} Graf,*GrafPtr;
static Graf port={4,11,0};
typedef struct Menu {int n;unsigned char items[32][256];} *MenuHandle;
typedef int DialogPtr;
static MenuHandle pref_popup_menus[4];
static int win,live,attempt,fail_at,missing_bitmap,bitmap_loads,memory_error,mixed;
static unsigned char fondbytes[4][72],*fondptr[4];
static signed char states[4]={0x60,0x40,0,0};
static struct Menu all;
static void pstr(unsigned char *p,const char*s){p[0]=strlen(s);memcpy(p+1,s,p[0]);}
static unsigned char* pascal_text(const char*s){static unsigned char p[256];pstr(p,s);return p;}
static MenuHandle NewMenu(int id,const unsigned char*s){(void)id;(void)s;if(++attempt==fail_at)return 0;MenuHandle m=calloc(1,sizeof *m);assert(m);live++;return m;}
static void DisposeMenu(MenuHandle m){free(m);live--;}
static int CountMItems(MenuHandle m){return m->n;}
static void AppendMenu(MenuHandle m,const unsigned char*p){if(++attempt==fail_at)return;assert(m->n<32);memcpy(m->items[m->n++],p,p[0]+1);}
static void SetMenuItemText(MenuHandle m,int n,const unsigned char*p){memory_error=0;if(++attempt==fail_at){memory_error=-108;return;}memcpy(m->items[n-1],p,p[0]+1);}
static void GetMenuItemText(MenuHandle m,int n,unsigned char*p){assert(n>0&&n<=m->n);memcpy(p,m->items[n-1],m->items[n-1][0]+1);}
static int enabled[8];
static void EnableItem(MenuHandle m,int n){(void)m;enabled[n]=1;}
static void DisableItem(MenuHandle m,int n){(void)m;enabled[n]=0;}
static int MemError(void){return memory_error;}
static MenuHandle GetMenuHandle(int id){(void)id;return &all;}
static int installed_font(unsigned char*p,short *id){for(int i=0;i<all.n;i++)if(!memcmp(p,all.items[i],p[0]+1)){*id=i+4;return 1;}return 0;}
static Handle GetResource(unsigned long type,short id){
 if(type=='FOND'&&id>=4&&id<=7)return &fondptr[id-4];
 if(type=='NFNT'){assert((states[0]|states[1]|states[2]|states[3])&0x80);bitmap_loads++;if(!missing_bitmap&&id>=100&&id<104)return &fondptr[0];}
 return 0;
}
static void LoadResource(Handle h){(void)h;}
static unsigned long GetHandleSize(Handle h){(void)h;return 72;}
static signed char HGetState(Handle h){return states[h-fondptr];}
static void HSetState(Handle h,signed char state){states[h-fondptr]=state;}
static void HLock(Handle h){states[h-fondptr]|=0x80;}
static int RealFont(short id,int size){(void)id;return size==9||size==12||size==15;}
static void GetPort(GrafPtr *p){*p=&port;}
static void TextFont(short id){port.txFont=id;}
static void TextSize(short size){port.txSize=size;}
static void TextFace(Style f){port.txFace=f;}
static int CharWidth(int c){if(mixed&&port.txFont==6&&port.txSize==15&&c=='i')return 5;return (port.txFont==4||port.txFont==6)?6:port.txFont==7?0:c=='i'?3:7;}
static void DeleteMenu(int id){(void)id;}
static void DisposeDialog(DialogPtr d){(void)d;}
static void SetPort(int w){(void)w;}
'''
main=r'''
static void word(unsigned char *p,unsigned n){p[0]=n>>8;p[1]=n;}
int main(void){
 const char *names[]={"Monaco","Geneva","Odd;Name/Font","Large only"};
 for(int i=0;i<4;i++){
  pstr(all.items[all.n++],names[i]);fondptr[i]=fondbytes[i];word(fondbytes[i],i==0?0x8000:0);word(fondbytes[i]+52,2);
  for(int j=0;j<3;j++){word(fondbytes[i]+54+j*6,i==3?36:9+j*3);word(fondbytes[i]+58+j*6,100+i);}
 }
 word(fondbytes[1],0x8000); /* Misleading family flag must not admit Geneva. */
 int fixed,chosen;assert(native_font_choices(4,&fixed,0)==0&&fixed&&bitmap_loads&&states[0]==0x60);
 word(fondbytes[0],0); /* System 6 FOND may omit its fixed-width declaration. */
 assert(native_font_choices(4,&fixed,0)==0&&fixed&&states[0]==0x60);
 word(fondbytes[0]+52,65535);native_font_choices(4,&fixed,0);assert(!fixed&&states[0]==0x60);word(fondbytes[0]+52,2);
 MenuHandle fonts=font_family_menu(4,&chosen);assert(fonts&&CountMItems(fonts)==2&&chosen==1);font_menu_dispose(fonts);
 fonts=font_family_menu(6,&chosen);assert(fonts&&CountMItems(fonts)==2&&chosen==2);assert(!memcmp(fonts->items[1],all.items[2],all.items[2][0]+1));font_menu_dispose(fonts);
 MenuHandle sizes=font_size_menu(4,11,&chosen);assert(sizes&&CountMItems(sizes)==3&&font_menu_size(sizes,chosen)==12&&states[0]==0x60);
 assert(sizes->items[chosen-1][0]==2&&!memcmp(sizes->items[chosen-1]+1,"12",2));font_menu_dispose(sizes);
 sizes=font_size_menu(5,11,&chosen);assert(!sizes&&states[1]==0x40);
 sizes=font_size_menu(7,11,&chosen);assert(!sizes);
 short id=7;unsigned long bits;assert(font_native_selection(&id,11,&bits)==9&&id==4);font_view_sizes(bits);assert(enabled[4]&&enabled[5]&&!enabled[6]);
 mixed=1;sizes=font_size_menu(6,15,&chosen);assert(sizes&&CountMItems(sizes)==2&&font_menu_size(sizes,chosen)==12);font_menu_dispose(sizes);mixed=0;
 missing_bitmap=1;id=4;assert(!font_native_selection(&id,11,0));sizes=font_size_menu(4,11,&chosen);assert(!sizes);missing_bitmap=0;
 for(int fail=1;fail<11;fail++){attempt=0;fail_at=fail;fonts=font_family_menu(5,&chosen);font_menu_dispose(fonts);assert(!live);}
 for(int fail=1;fail<11;fail++){attempt=0;fail_at=fail;sizes=font_size_menu(4,11,&chosen);font_menu_dispose(sizes);assert(!live);}
 fail_at=0;for(int i=0;i<100;i++){fonts=font_family_menu(4,&chosen);sizes=font_size_menu(4,11,&chosen);font_dialog_dispose(0,fonts,sizes);assert(!live);}
 assert(port.txFont==4&&port.txSize==11&&!port.txFace);
 puts("PASS actual native helpers: monospaced-only, third-party literal family, zero-width rejection, bitmap-only/absent resource, literal names, scaled migration, selected size, allocation failures, lock preservation, 100 clean repeats");
}
'''
p=out/'native-host.c';p.write_text(head+source+main)
subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-multichar','-fsanitize=address,undefined','-Isrc',str(p),'-o',str(out/'native-host')],cwd=root,check=True)
subprocess.run([str(out/'native-host')],check=True)
