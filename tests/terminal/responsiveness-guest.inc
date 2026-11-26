/* Invoked by the existing usability probe when draw counters are enabled.
   Keep disk writes, reference redraws and sample preparation outside timing. */
static void response_history(int lines,int dense){
 usability_reset();app_clear();
 for(int i=0;i<lines;i++){
  char row[COLS];int n=dense?columns:18;
  for(int j=0;j<n;j++)row[j]='!'+(i*7+j*11)%90;
  row[n]='\n';row[n+1]=0;term_puts(row);
 }
 force_draw=dirty=1;draw();
}
static void response_oracle(const char *label){
 /* Use the generic full QuickDraw path even in a dense scrolled viewport. */
 int stage=direct_stage_enabled;direct_stage_enabled=0;
 correctness_pixels(label);direct_stage_enabled=stage;
}
enum ResponseCase {REcho,RCursor,RBack,RWrap,RUnwrap,RLine,RPage,RBarPage,RJump,
 RPartial,RFull,RActive,RResize,RSelect,RShortLine,RCount};
static const char *const response_names[]={"echo","cursor","backspace","wrap","unwrap","arrow",
 "key-page","bar-page","thumb-position","partial-expose","full-expose","activate",
 "resize","selection","short-arrow"};
static void response_probe(void){
 EventRecord ev;
 while(GetNextEvent(updateMask,&ev))handle(&ev);
 char b[480],prefix[132];int original_theme=inverse;
 char *cols[]={"prefs","columns","66"},*rows[]={"prefs","rows","24"};
 app_preferences(3,cols);app_preferences(3,rows);
 /* Warm HFS, glyphs and the same resident shell before sampling heap. */
 shell_run("cat /etc/profile >/dev/null");response_history(110,1);
 scrollback=32;dirty=1;draw();scrollback=0;dirty=1;draw();
 long heap=FreeMem(),largest=MaxBlock();
 for(int kind=0;kind<RCount;kind++){
  int dense=kind>=RWrap&&kind<=RJump;
  response_history(dense?110:(kind==RShortLine?32:5),dense);
  for(int trial=0;trial<3;trial++){
   unsigned long ticks=0,worst=0,dispatch=0,queue=0,latency=0;
   const int count=6;
   unsigned long sums[9]={0},fit=0,reflow=0,persist=0;
   for(int i=0;i<count;i++){
    int up=(i&1)==0,n=0,c=0,mods=0;
    if(kind==REcho||kind==RCursor||kind==RBack||kind==RWrap||kind==RUnwrap){
     n=kind==RWrap||kind==RUnwrap?columns*(1+i%3)-prompt_prefix(prefix)-(kind==RWrap):5;
     memset(input,'x',n);input[n]=0;cursor=kind==RCursor?3:n;scrollback=0;dirty=1;
     c=kind==RCursor?28:(kind==RBack||kind==RUnwrap?8:'z');
    }
    if(kind==RLine||kind==RPage||kind==RBarPage||kind==RJump){scrollback=up?24:54;dirty=1;}
    if(kind==RShortLine){scrollback=up?2:5;dirty=1;}
    if(kind==RPage){c=up?30:31;mods=shiftKey;}
    if(kind==RSelect){selection_begin(columns+2);}
    if(kind==RActive){background=1;dirty=1;}
    if(dirty)draw();
    while(GetNextEvent(updateMask,&ev))handle(&ev);
    if(dirty)draw();
    SetPort(win);Rect area=win->portRect;
    if(kind==RPartial)SetRect(&area,TEXT_LEFT+5,line_h+2,TEXT_LEFT+25,2*line_h-1);
    if(kind==RPartial||kind==RFull)InvertRect(&area); /* observable missing damage */
    memset(profile,0,sizeof profile);memset(jump_detail,0,sizeof jump_detail);
    draw_bar_ticks=0;performance_reset();
    unsigned long prev_glyph=direct_stage_compose_ticks,prev_copy=direct_stage_present_ticks;
    unsigned long t=TickCount(),sent=t;
    if(c){
     int err=performance_post(c);int got=GetNextEvent(keyDownMask,&ev);
     if(err||!got||(ev.message&255)!=(unsigned)c){usability_record("posted response key delivered",0);break;}
     ev.modifiers=mods;t=TickCount();queue+=t-sent;handle(&ev);dispatch+=TickCount()-t;
    }else if(kind==RLine||kind==RShortLine||kind==RBarPage){
     scroll_action(history_bar,kind!=RBarPage?(up?inUpButton:inDownButton):(up?inPageUp:inPageDown));
    }else if(kind==RJump){scrollback=up?68:10;dirty=1;}
    else if(kind==RPartial||kind==RFull){InvalRect(&area);update_window();}
    else if(kind==RActive){ev.what=activateEvt;ev.message=(long)win;ev.modifiers=activeFlag;handle(&ev);}
    else if(kind==RResize){
     unsigned long stage=TickCount();grid_window(up?58:66,up?20:24,cell_w,line_h);
     fit+=TickCount()-stage;stage=TickCount();int sized=layout();reflow+=TickCount()-stage;
     if(sized){filled=0;InvalRect(&win->portRect);stage=TickCount();save_preferences();persist+=TickCount()-stage;}
     update_window();
    }
    else if(kind==RSelect)selection_extend(3*columns+4);
    if(dirty)draw();
    unsigned long end=TickCount(),dt=end-t;ticks+=dt;if(dt>worst)worst=dt;
    if(end-sent>latency)latency=end-sent;
    sums[0]+=profile[0];sums[1]+=profile[1];sums[2]+=jump_detail[2]+direct_stage_compose_ticks-prev_glyph;
    sums[3]+=profile[3]+direct_stage_present_ticks-prev_copy;sums[4]+=draw_bar_ticks;
    sums[5]+=ux_rows;sums[6]+=ux_moves;sums[7]+=jump_detail[0];sums[8]+=jump_detail[1];
    if(c&&kind!=RPage)usability_record("exact input/cursor",cursor==(kind==RCursor?2:n+(c==8?-1:1))&&
      (int)strlen(input)==n+(kind==RCursor?0:(c==8?-1:1))&&(c!='z'||input[n]=='z'));
    if(kind==RLine||kind==RShortLine||kind==RBarPage||kind==RPage){
     int delta=kind==RPage?visible:kind==RBarPage?visible-1:1;
     int start=kind==RShortLine?(up?2:5):(up?24:54);
     usability_record("expected scrolled row",scrollback==start+(up?delta:-delta));
    }
    if(kind==RResize)usability_record("geometry after resize",columns==(up?58:66)&&visible+1==(up?20:24));
    response_oracle(response_names[kind]);
    if(kind==RSelect)selection_clear();
   }
   snprintf(b,sizeof b,"RESP %s trial=%d n=%d ticks=%lu worst=%lu dispatch=%lu queue=%lu to_pixels_max=%lu compose=%lu shift=%lu glyph=%lu present=%lu bar=%lu rowblits=%lu moved=%lu plan=%lu prepare=%lu fit=%lu reflow=%lu prefs_io=%lu\n",
    response_names[kind],trial+1,count,ticks,worst,dispatch,queue,latency,sums[0],sums[1],sums[2],sums[3],sums[4],sums[5],sums[6],sums[7],sums[8],fit,reflow,persist);
   long len=strlen(b);FSWrite(usability_ref,&len,b);
  }
 }
 /* Exercise a disconnected update region, pending prompt and both themes.
    A marker in the intervening row must survive the clipped repaint. */
 for(int dark=0;dark<2;dark++){
  inverse=dark;response_history(5,0);selection_begin(2*columns);selection_extend(4*columns+2);
  Rect a,bottom,gap;SetRect(&a,5,1,27,line_h-1);SetRect(&bottom,5,4*line_h+1,27,5*line_h-1);
  SetRect(&gap,9,2*line_h+2,10,2*line_h+3);SetPort(win);
  InvertRect(&a);InvertRect(&bottom);InvertRect(&gap);int marker=GetPixel(gap.left,gap.top);
  InvalRect(&a);InvalRect(&bottom);update_window();usability_record("fragmented exposure respects hole",GetPixel(gap.left,gap.top)==marker);
  InvertRect(&gap);response_oracle("fragmented exposure and selection");selection_clear();
 }
 /* Mixed row lengths must preserve blank padding and reject extended
    characters before using the direct ASCII staging buffer. */
 for(int dark=0;dark<2;dark++){
  inverse=dark;usability_reset();app_clear();
  for(int i=0;i<110;i++){
   char line[COLS];int width=i%5==0?0:(i%5==1?columns-5:columns);
   for(int x=0;x<width;x++)line[x]='!'+(i*7+x*11)%90;
   line[width]='\n';line[width+1]=0;term_puts(line);
  }
  force_draw=dirty=1;draw();unsigned long frames=direct_stage_frames;
  scrollback=40;dirty=1;draw();usability_record("padded dense staging exercised",direct_stage_frames>frames);
  response_oracle("mixed length dense history");
  scrollback=12;long first=viewport_live_first()-scrollback;
  text[(first+2)%ROWS][4]=(char)0xa9;frames=direct_stage_frames;dirty=1;draw();
  usability_record("extended byte retained native fallback",direct_stage_frames==frames);
  response_oracle("extended byte after padded rows");
 }
 inverse=original_theme;response_history(5,0);
 for(int i=0;i<12;i++)shell_run("cat /etc/profile >/dev/null");
 snprintf(b,sizeof b,"RESP heap-start=%ld largest-start=%ld heap-end=%ld largest-end=%ld\n",heap,largest,FreeMem(),MaxBlock());
 long len=strlen(b);FSWrite(usability_ref,&len,b);shell_run("status runtime >/tmp/response-memory");
}

/* Optional real mouse / MultiFinder observation on a disposable guest.
   Perform normal dispatch first and write timings only after the paint.
   A plain q ends the observation. The host never supplies elapsed times. */
static void response_gestures(void){
 char path[PATH_CAP],line[300];unsigned char pn[256];short ref;
 shell_temp_path(path,"response-gestures");pstr(pn,path);
 if(HOpen(0,0,pn,fsRdPerm,&ref))return;FSClose(ref);
 response_history(110,1);
 const char *ready="GESTURE waiting for host\n";long n=strlen(ready);
 FSWrite(usability_ref,&n,ready);FlushVol(0,0);
 unsigned long ready_at=TickCount(),resume=0,last_paint_end=0;int active_seen=0,updates=0;
 while(TickCount()-ready_at<5400){
  EventRecord ev;if(!WaitNextEvent(everyEvent,&ev,1,0)){
   if(resume&&active_seen&&TickCount()-last_paint_end>=2){
    snprintf(line,sizeof line,"RESUME event-to-last-paint=%lu updates=%d\n",last_paint_end-resume,updates);
    n=strlen(line);FSWrite(usability_ref,&n,line);resume=0;
   }
   continue;
  }
  if(ev.what==keyDown&&(ev.message&255)=='q')break;
  short part=0;if(ev.what==mouseDown){
   WindowPtr target=0;if(FindWindow(ev.where,&target)==inContent&&target==win){
    Point pt=ev.where;ControlHandle control=0;SetPort(win);GlobalToLocal(&pt);
    part=FindControl(pt,win,&control);if(control!=history_bar)part=0;
   }
  }
  if(ev.what==osEvt&&(ev.message>>24)==1&&(ev.message&1)){resume=ev.when;active_seen=updates=0;}
  int distance=scrollback;unsigned long t=TickCount();handle(&ev);if(dirty)draw();unsigned long end=TickCount();
  if(resume&&(ev.what==activateEvt||ev.what==osEvt||ev.what==updateEvt)){
   last_paint_end=end;if(ev.what==updateEvt&&(WindowPtr)ev.message==win)updates++;
   if(ev.what==activateEvt&&(WindowPtr)ev.message==win&&(ev.modifiers&activeFlag))active_seen=1;
  }
  if((ev.what==activateEvt&&(WindowPtr)ev.message==win)||ev.what==osEvt||part){
   snprintf(line,sizeof line,"GESTURE event=%d active=%d os=%ld control=%d from=%d to=%d dispatch-paint=%lu event-to-painted=%lu\n",
    ev.what,(ev.modifiers&activeFlag)!=0,(long)ev.message,part,distance,scrollback,end-t,end-ev.when);
   n=strlen(line);FSWrite(usability_ref,&n,line);
   if(part==inThumb){shell_temp_path(path,"drag-profile.txt");pstr(pn,path);if(!HOpen(0,0,pn,fsRdPerm,&ref)){
    n=sizeof line;OSErr e=FSRead(ref,&n,line);if((e==noErr||e==eofErr)&&n>0)FSWrite(usability_ref,&n,line);FSClose(ref);
   }}
  }
 }
 EventRecord pending;while(GetNextEvent(updateMask,&pending))handle(&pending);
 if(FrontWindow()==win){if(dirty)draw();response_oracle("native gesture restoration");}
 snprintf(line,sizeof line,"GESTURE finished failures=%d\n",usability_failures);
 n=strlen(line);FSWrite(usability_ref,&n,line);
}
