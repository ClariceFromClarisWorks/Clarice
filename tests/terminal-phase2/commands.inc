/* Posted Return through the ordinary dispatcher and execution path. Native
   command output timing excludes the earlier echo of the submitted command. */
extern void shell_dispatch_stats(unsigned long *);
static void p2_commands(void){
 char report[640];EventRecord ev;
#ifndef CLARICE_PHASE2_FIRST_COMMAND
 shell_run("echo phase-two-output >/tmp/p2-text");
#endif
 for(int kind=0;kind<2;kind++)for(int pass=0;pass<3;pass++){
#ifdef CLARICE_PHASE2_FIRST_COMMAND
  /* Keep the real startup scene for the very first submitted command. The
     cat fixture is supplied on the disk, so no preparatory shell command runs. */
  if(!kind&&!pass){usability_reset();force_draw=dirty=1;draw();}else response_history(5,0);
#else
  response_history(5,0);
#endif
  strcpy(input,kind?"cat /tmp/p2-text":"echo phase-two-output");cursor=strlen(input);
  dirty=1;draw();while(GetNextEvent(updateMask,&ev))handle(&ev);if(dirty)draw();
#ifndef CLARICE_PHASE2_FIRST_COMMAND
  if(!pass){glyph_planes_dispose();native_glyph_valid=0;}
#endif
  p2_reset();p2_command=1;p2_shell_begin=p2_shell_end=p2_output=p2_output_frame=0;
  unsigned long submitted=TickCount();int err=performance_post(13),got=GetNextEvent(keyDownMask,&ev);
  unsigned long dispatch=TickCount();if(!err&&got)handle(&ev);if(dirty)draw();
  unsigned long end=TickCount(),stats[4];p2_command=0;shell_dispatch_stats(stats);
  snprintf(report,sizeof report,"COMMAND %s pass=%d event-to-frame=%lu queue=%lu dispatch-to-frame=%lu pre-shell=%lu shell=%lu first-output=%lu output-to-frame=%lu paint=%lu layout=%lu compose=%lu glyph-init=%lu planes=%lu clx-load=%lu clx-total=%lu status=%d\n",
   kind?"cat":"echo",pass,end-submitted,dispatch-submitted,end-dispatch,p2_shell_begin-dispatch,p2_shell_end-p2_shell_begin,
   p2_output-p2_shell_begin,p2_output_frame-p2_output,p2_ticks[P2Paint],p2_ticks[P2Layout],p2_ticks[P2Compose],p2_ticks[P2GlyphInit],p2_ticks[P2Planes],kind?stats[2]:0,kind?stats[3]:0,shell_status);
  long n=strlen(report);FSWrite(usability_ref,&n,report);
  usability_record("posted command and first output observed",!err&&got&&p2_output&&p2_output_frame&&shell_status==0&&!input[0]);
  int found=0;for(long line=oldest_line;line<=current_line;line++)if(!strcmp(text[line%ROWS],"phase-two-output"))found=1;
  usability_record("first command output exact",found);response_oracle("first command pixels");
 }
}
