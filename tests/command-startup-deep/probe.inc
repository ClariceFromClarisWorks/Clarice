/* Exact ordinary-script context. Report I/O is outside the exclusive total;
   the following human-readable time line includes it and is not benchmark data. */
static void cp_report_time(int rc){
 static unsigned serial;const char *names[]={"shell","parse","path","open","header","record","prepare","read","verify","imports","reloc","runtime","utility","portclean","unload","output","paint","events","context"};
 cp_switch(CP_SHELL);unsigned long total=cp_stamp-cp_start;cp_active=0;
 char b[300];snprintf(b,sizeof b,"TIMEPROFILE %u\ntotal=%lu first=%ld frame=%ld status=%d heap=%ld largest=%ld peak=%lu remaining=%lu new=%lu dispose=%lu malloc=%lu free=%lu\n",serial++,total,cp_first?(long)cp_first-1:-1L,cp_frame?(long)cp_frame-1:-1L,rc,FreeMem(),MaxBlock(),port_peak,port_remaining,cp_new_count,cp_dispose_count,cp_malloc_count,cp_free_count);errsay(b);
 for(int i=0;i<CP_COUNT;i++){snprintf(b,sizeof b,"%s=%lu native=%lu alloc=%lu\n",names[i],cp_stage_ticks[i],cp_native[i],cp_alloc_ticks[i]);errsay(b);}
 snprintf(b,sizeof b,"calls open=%lu read=%lu close=%lu eof=%lu catalog=%lu volume=%lu fcb=%lu write=%lu flush=%lu\n",cp_calls[0],cp_calls[1],cp_calls[2],cp_calls[3],cp_calls[4],cp_calls[5],cp_calls[6],cp_calls[7],cp_calls[8]);errsay(b);
 snprintf(b,sizeof b,"extra create=%lu delete=%lu seek=%lu seteof=%lu\n",cp_calls[9],cp_calls[10],cp_calls[11],cp_calls[12]);errsay(b);
}
static int command_startup_probe(void){
 const char *cases[]={":","pwd","basename /tmp/example","ls /tmp/p2-text","cat /tmp/p2-text","awk 'BEGIN {print 1}'","basename /tmp/example | cat","for i in 1 2 3 4 5; do basename /tmp/example; done","for i in 1 2 3 4 5; do :; done","sh -c \":\"","sh -c \"for i in 1 2 3 4 5 6 7 8 9 10; do :; done\"","sh -c \"for i in 1 2 3 4 5 6 7 8 9 10; do basename /tmp/example; done\""};
 short log=output_ref;int oldhist=history_enabled,failed=0;history_enabled=0;
 const char *names[]={"shell","parse","path","open","header","record","prepare","read","verify","imports","reloc","runtime","utility","portclean","unload","output","paint","events","context"};
 for(unsigned c=0;c<sizeof cases/sizeof cases[0];c++)for(int run=0;run<4;run++){
  if(*env_get("STARTUP_SCOPED_ONLY")&&c<9&&c!=6)continue;
  if(!*env_get("STARTUP_SCOPED_ONLY")&&c>=9)continue;
  if(*env_get("STARTUP_RUNTIME_ONLY")&&c!=2&&c!=5&&c!=7)continue;
  output_ref=-1;app_clear();term_present();cp_first=cp_frame=0;
  memset(cp_stage_ticks,0,sizeof cp_stage_ticks);memset(cp_native,0,sizeof cp_native);memset(cp_alloc_ticks,0,sizeof cp_alloc_ticks);memset(cp_calls,0,sizeof cp_calls);cp_new_count=cp_dispose_count=cp_malloc_count=cp_free_count=0;
  cp_stage=CP_SHELL;cp_start=cp_stamp=TickCount();cp_active=1;int rc=sh_source(cases[c]);term_present();cp_switch(CP_SHELL);unsigned long total=cp_stamp-cp_start;cp_active=0;output_ref=log;
  char b[300];snprintf(b,sizeof b,"CASE %u %d %s\ntotal=%lu first=%ld frame=%ld status=%d heap=%ld largest=%ld peak=%lu remaining=%lu new=%lu dispose=%lu malloc=%lu free=%lu\n",c,run,cases[c],total,cp_first?(long)cp_first-1:-1L,cp_frame?(long)cp_frame-1:-1L,rc,FreeMem(),MaxBlock(),port_peak,port_remaining,cp_new_count,cp_dispose_count,cp_malloc_count,cp_free_count);say(b);
  for(int i=0;i<CP_COUNT;i++){snprintf(b,sizeof b,"%s=%lu native=%lu alloc=%lu\n",names[i],cp_stage_ticks[i],cp_native[i],cp_alloc_ticks[i]);say(b);}
  snprintf(b,sizeof b,"calls open=%lu read=%lu close=%lu eof=%lu catalog=%lu volume=%lu fcb=%lu write=%lu flush=%lu\n",cp_calls[0],cp_calls[1],cp_calls[2],cp_calls[3],cp_calls[4],cp_calls[5],cp_calls[6],cp_calls[7],cp_calls[8]);say(b);snprintf(b,sizeof b,"extra create=%lu delete=%lu seek=%lu seteof=%lu\n",cp_calls[9],cp_calls[10],cp_calls[11],cp_calls[12]);say(b);if(rc)failed++;
 }history_enabled=oldhist;say("STARTUP DONE\n");return failed?1:0;
}
