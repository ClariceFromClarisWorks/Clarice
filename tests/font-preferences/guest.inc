
#include <LowMem.h>
/* Opt-in font menu acceptance; never present in normal Core. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
static void font_guest_memory(const char *label){
 THz zone=GetZone();long app=FreeMem(),largest=MaxBlock();SetZone(LMGetSysZone());long system=FreeMem();SetZone(zone);
 char b[160];snprintf(b,sizeof b,"FONT-MEM %s app=%ld largest=%ld system=%ld\n",label,app,largest,system);long n=strlen(b);FSWrite(usability_ref,&n,b);
}
#pragma GCC diagnostic pop
static void font_guest_probe(void){
 font_guest_memory("before");int original_font=font_id,original_size=font_size;
 MenuHandle all=GetMenuHandle(132);
 for(int i=1;i<=CountMItems(all);i++){
  unsigned char name[256];short id;int fixed,chosen;GetMenuItemText(all,i,name);if(!installed_font(name,&id))continue;
  unsigned long ticks=TickCount(),bits=native_font_choices(id,&fixed,1);MenuHandle sizes=font_size_menu(id,11,&chosen);
  usability_record("font size menu agrees with native mono strikes",(sizes!=0)==(bits!=0));
  if(sizes){usability_record("legacy scaled size maps to native",font_menu_size(sizes,chosen)==font_nearest_size(bits,11));for(int item=1;item<=CountMItems(sizes);item++)usability_record("menu contains native sizes only",(bits&(1UL<<(font_menu_size(sizes,item)-6)))!=0);font_menu_dispose(sizes);}
  char b[180];snprintf(b,sizeof b,"FONT family=%.*s id=%d category=%s bitmap=%lx ticks=%lu\n",name[0],name+1,id,fixed?"mono":"prop",bits,TickCount()-ticks);long n=strlen(b);FSWrite(usability_ref,&n,b);
 }
 font_guest_memory("font-manager-warm");
 for(int trial=0;trial<8;trial++){
  performance_reset();unsigned long ticks=TickCount();ux_dialog_action=trial&1?2:1;preferences_window();
  char b[100];snprintf(b,sizeof b,"FONT-DIALOG trial=%d ticks=%lu layouts=%lu saves=%lu\n",trial,TickCount()-ticks,(unsigned long)ux_layouts,(unsigned long)ux_saves);long n=strlen(b);FSWrite(usability_ref,&n,b);
  usability_record("dialog unchanged preserves configuration",font_id==original_font&&font_size==original_size&&!ux_layouts&&!ux_saves);
  EventRecord ev;while(GetNextEvent(updateMask,&ev))handle(&ev);if(dirty)draw();
  font_guest_memory("dialog-repeat");
 }
 for(int theme=0;theme<2;theme++){
  inverse=theme;
  for(int family=0;family<2;family++)for(int point=9;point<=12;point+=3){
   unsigned char name[256];pstr(name,family?"Courier":"Monaco");short id;if(!installed_font(name,&id))continue;
   font_id=id;font_size=point;usability_record("font layout succeeds",font_layout());
   usability_reset();strcpy(input,"iiii WWWW mixed width; cursor and wrapped command ");strcat(input,"iiii WWWW mixed width; cursor and wrapped command");cursor=strlen(input);dirty=force_draw=1;draw();correctness_pixels("font fixed-cell command pixels");
   int opened=app_screen_open();usability_record("editor opens",!opened);
   if(!opened){const char *seq="\033[2J\033[1;1Hiiii WWWW\r\nfixed cells";app_screen_write(seq,strlen(seq));draw();correctness_pixels("font editor cells");app_screen_close();}
   usability_reset();draw();correctness_pixels("font restored prompt pixels");
  }
 }
 font_id=original_font;font_size=original_size;inverse=0;font_layout();usability_reset();draw();font_guest_memory("final");
}
