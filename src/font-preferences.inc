#include "font-choices.h"
/* Menus belong to the open Preferences dialog, never to the font renderer.
   The existing renderer deliberately gives proportional fonts fixed cells. */
static void font_measure_fixed(short id,int size,int *fixed){
 GrafPtr port;GetPort(&port);short oldfont=port->txFont,oldsize=port->txSize;Style oldface=port->txFace;
 TextFont(id);TextSize(size);TextFace(0);int width=CharWidth('M');*fixed=1;
 for(int c=32;c<127;c++)if(CharWidth(c)!=width){*fixed=0;break;}
 TextFont(oldfont);TextSize(oldsize);TextFace(oldface);
}
static unsigned long native_font_choices(short id,int *fixed,int strikes){
 unsigned long sizes=0;Handle h=GetResource('FOND',id);int valid=0,locked=0;signed char state=0;
 if(h){LoadResource(h);if(*h){state=HGetState(h);HLock(h);locked=1;valid=font_fond_choices((const unsigned char*)*h,GetHandleSize(h),&sizes,fixed);}}
 if(valid){
  /* Older FONDs can omit the fixed-width flag. Classify the actual plain
     bitmap metrics using the same printable range as the terminal renderer. */
  if(!*fixed)font_measure_fixed(id,font_nearest_size(sizes,font_size),fixed);
  if(!strikes){HSetState(h,state);return 0;}
  /* A stale association is not an installed bitmap. Check only the selected
     family's supported plain strikes, not every font in the category list. */
  unsigned long present=0;
  for(unsigned long i=0;i<(unsigned long)font_word((unsigned char*)*h+52)+1;i++){
   unsigned char *entry=(unsigned char*)*h+54+i*6;int size=font_word(entry);short resource=(short)font_word(entry+4);
   if(size<6||size>24||font_word(entry+2))continue;
   if(GetResource('NFNT',resource)||GetResource('FONT',resource))present|=1UL<<(size-6);
  }
  HSetState(h,state);return present;
 }
 if(locked)HSetState(h,state);
 /* Original FONT resources predate FOND. RealFont alone is not a bitmap test
    on outline-capable systems, so require the legacy resource as well. */
 if(strikes&&id>=0&&id<=255)for(int size=6;size<=24;size++)if(GetResource('FONT',id*128+size)&&RealFont(id,size))sizes|=1UL<<(size-6);
 font_measure_fixed(id,font_nearest_size(sizes,font_size),fixed);return sizes;
}

static int font_menu_append(MenuHandle menu,const unsigned char *name){
 int count=CountMItems(menu);AppendMenu(menu,(const unsigned char*)"\p ");
 if(CountMItems(menu)!=count+1)return 0;SetMenuItemText(menu,count+1,name);return MemError()==noErr;
}
static void font_menu_dispose(MenuHandle menu){if(menu)DisposeMenu(menu);}
static MenuHandle font_family_menu(int category,short current,int *chosen){
 MenuHandle all=GetMenuHandle(132),menu=NewMenu(210,(const unsigned char*)"\pFont");if(!menu)return 0;
 *chosen=1;
 for(int i=1;i<=CountMItems(all);i++){
  unsigned char name[256];short id;int fixed;GetMenuItemText(all,i,name);if(!installed_font(name,&id))continue;
  native_font_choices(id,&fixed,0);if(category!=(fixed?1:2))continue;
  if(!font_menu_append(menu,name)){font_menu_dispose(menu);return 0;}if(id==current)*chosen=CountMItems(menu);
 }
 if(!CountMItems(menu)){font_menu_dispose(menu);return 0;}return menu;
}
static MenuHandle font_size_menu(short id,int old,int preserve,int *chosen){
 int fixed;unsigned long sizes=native_font_choices(id,&fixed,1);
 int selected=preserve?old:font_nearest_size(sizes,old);
 MenuHandle menu=NewMenu(211,(const unsigned char*)"\pSize");if(!menu)return 0;*chosen=1;
 for(int size=6;size<=24;size++){
  int native=(sizes&(1UL<<(size-6)))!=0;if(!native&&size!=selected)continue;
  char text[32];unsigned char name[32];snprintf(text,sizeof text,native?"%d":"%d (scaled)",size);pstr(name,text);
  if(!font_menu_append(menu,name)){font_menu_dispose(menu);return 0;}if(size==selected)*chosen=CountMItems(menu);
 }
 return menu;
}
static int font_menu_size(MenuHandle menu,int item){unsigned char text[256];GetMenuItemText(menu,item,text);int n=0;for(int i=1;i<=text[0]&&text[i]>='0'&&text[i]<='9';i++)n=n*10+text[i]-'0';return n;}
static void font_dialog_dispose(DialogPtr d,MenuHandle fonts,MenuHandle sizes,MenuHandle categories){
 /* Remove only our inserted menu handles; never dispose the installed-font list. */
 DeleteMenu(210);DeleteMenu(211);DeleteMenu(212);
 font_menu_dispose(fonts);font_menu_dispose(sizes);font_menu_dispose(categories);
 memset(pref_popup_menus,0,sizeof pref_popup_menus);DisposeDialog(d);SetPort(win);
}
