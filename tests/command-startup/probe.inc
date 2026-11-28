/* Private 68000 diagnostic; no command or storage in ordinary builds. */
static int command_startup_probe(void){
 const char *cases[]={":","pwd","basename /tmp/example","/bin/basename /tmp/example","ls /tmp/p2-text","cat /tmp/p2-text"};
 short log=output_ref;int oldhist=history_enabled,failed=0;history_enabled=0;
 say("case,run,total,parse,path,load,read,record,validate,imports,reloc,prepare,stdio,entry_to_return,teardown,first_write,final_present,peak,remaining,heap,largest,status\n");
 for(unsigned c=0;c<sizeof cases/sizeof cases[0];c++)for(int run=0;run<7;run++){
  output_ref=-1;app_clear();term_present();
  cp_first=cp_parse=cp_path=cp_entry=cp_return=cp_stdio=0;
  module_load_ticks=module_read_ticks=module_record_ticks=module_validate_ticks=module_import_ticks=module_reloc_ticks=module_prepare_ticks=module_ticks=port_peak=port_remaining=0;
  cp_active=1;cp_start=TickCount();int rc=sh_source(cases[c]);unsigned long end=TickCount();term_present();unsigned long presented=TickCount();cp_active=0;
  unsigned long total=presented-cp_start,entry=cp_entry?cp_return-cp_entry:0,tear=cp_return?end-cp_return:0;
  output_ref=log;char b[420];snprintf(b,sizeof b,"%s,%d,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%ld,%lu,%lu,%lu,%ld,%ld,%d\n",cases[c],run,total,cp_parse,cp_path,module_load_ticks,module_read_ticks,module_record_ticks,module_validate_ticks,module_import_ticks,module_reloc_ticks,module_prepare_ticks,cp_stdio,entry,tear,cp_first?(long)cp_first-1:-1L,presented-end,port_peak,port_remaining,FreeMem(),MaxBlock(),rc);say(b);if(rc)failed++;
 }
 history_enabled=oldhist;say("STARTUP DONE\n");return failed?1:0;
}
