/* Focused, opt-in damaged-window fixtures. Uses the existing Core adapter and
   native QuickDraw full redraw as an independent pixel reference. */
enum { EDense,ESparse,EBlank,EDark,ENarrow,ECold,ENoStage,EPurgedStage,
 EInvalidGlyphs,EPurgedPlanes,ESelection,EExtended,EOutside,ELive,EFont,EHoles,EPending,ECover };
typedef struct {const char *name;int mode,rows;} ExposureCase;
static const ExposureCase exposure_cases[]={
 {"dense1",EDense,1},{"dense2",EDense,2},{"dense4",EDense,4},
 {"dense8",EDense,8},{"dense14",EDense,14},{"dense18",EDense,18},{"dense24",EDense,24},
 {"sparse14",ESparse,14},{"blank14",EBlank,14},{"dark14",EDark,14},
 {"narrow14",ENarrow,14},{"cold14",ECold,14},{"no-stage14",ENoStage,14},
 {"purged-stage14",EPurgedStage,14},{"invalid-glyphs14",EInvalidGlyphs,14},
 {"purged-planes14",EPurgedPlanes,14},{"selection14",ESelection,14},
 {"extended-inside",EExtended,14},{"extended-outside",EOutside,14},
 {"live-input",ELive,14},{"monaco12",EFont,14},{"holes14",EHoles,14},
 {"pending-model",EPending,14},{"quarter-window",ECover,14}
};
static unsigned long exposure_hash(void){
 unsigned long h=2166136261UL;const unsigned char *p=(const unsigned char*)text;
 for(unsigned i=0;i<sizeof text;i++)h=(h^p[i])*16777619UL;
 for(unsigned i=0;i<sizeof wrapped;i++)h=(h^(unsigned char)wrapped[i])*16777619UL;
 for(unsigned i=0;i<sizeof input;i++)h=(h^(unsigned char)input[i])*16777619UL;
 return h^(unsigned long)current_line^(unsigned long)oldest_line^(unsigned long)scrollback^
  ((unsigned long)cursor<<8)^((unsigned long)select_start<<16)^(unsigned long)select_end;
}
static void exposure_prepare(int mode){
 bench_dispose();font_id=4;font_size=9;inverse=mode==EDark;SizeWindow(win,416,264,0);font_layout();
 bench_lh=line_h;bench_cw=cell_w;bench_prepare(mode==ESparse?B_SPARSEFULL:mode==ELive?B_EDIT:B_EXPOSE);
 if(mode==EBlank){for(int r=0;r<ROWS;r++)memset(text[r],0,COLS);bench_full();}
 if(mode==EExtended||mode==EOutside){text[mode==EExtended?10:1][4]=(char)0xa9;bench_full();}
 if(mode==ESelection){selection_begin(7*columns+2);selection_extend(12*columns+40);}
 if(mode==EFont){font_size=12;font_layout();bench_full();}
 SetRect(&bench_area,TEXT_LEFT,TEXT_TOP,TEXT_LEFT+columns*cell_w,TEXT_TOP+(visible+1)*line_h);
 EventRecord ev;while(GetNextEvent(updateMask,&ev))handle(&ev);if(dirty)draw();
}
static void exposure_drop(int mode){
 if(mode==ECold){bench_dispose();}
 if(mode==ENoStage){direct_stage_dispose();}
 if(mode==EPurgedStage&&direct_stage_handle){EmptyHandle(direct_stage_handle);}
 if(mode==EInvalidGlyphs){native_glyph_valid=0;}
 if(mode==EPurgedPlanes&&glyph_planes_handle){EmptyHandle(glyph_planes_handle);}
}
static void exposure_run(unsigned short system){
 reference=NewPtr(21888);if(!reference)return;
 used=snprintf(report,sizeof report,"EXPOSURE system=%04x Monaco9 66x24 Plus68000 4MiB video; guest ticks only\n",system);
 used+=snprintf(report+used,sizeof report-used,"n=6 except quarter-window n=12; reset between trials; drops before every operation; oracle native full redraw outside timing; source allocation counters exclude Toolbox internals\n");
 long heap=FreeMem(),largest=MaxBlock();int protected_errors=0;
 for(unsigned id=0;id<sizeof exposure_cases/sizeof exposure_cases[0];id++)for(int trial=0;trial<3;trial++){
  const ExposureCase *test=&exposure_cases[id];exposure_prepare(test->mode);
  if(FrontWindow()!=win||!region_contains(win->visRgn,&bench_area)){exposure_errors++;}
  unsigned long ticks=0,worst=0,first=0,stage=0,compose=0,present=0,native_rows=0,glyph=0;
  BenchCounts alloc={0};int n=test->mode==ECover?12:6,oldfail=failures,oldmodel=model_errors;
  int before_protected=protected_errors;long ready=FreeMem(),low=ready,block=MaxBlock();
  for(int i=0;i<n;i++){
   exposure_drop(test->mode);
   SetPort(win);ValidRect(&win->portRect);
   int rows=test->rows;if(rows>visible+1)rows=visible+1;int top=(visible+1-rows)/2;
   Rect damage;SetRect(&damage,TEXT_LEFT+columns*cell_w/4,TEXT_TOP+top*line_h,
     TEXT_LEFT+columns*cell_w*3/4,TEXT_TOP+(top+rows)*line_h);
   if(test->mode==ENarrow)damage.right=damage.left+12;
   if(test->mode==EPending){text[0][3]=i&1?'X':'Y';dirty=1;}
   Rect marker;int marked=0,want=0;
   if(test->mode==ECover)bench_cover();
   else if(test->mode==EHoles){
    Rect a=damage,b=damage;a.bottom=a.top+4*line_h;b.top=b.bottom-4*line_h;
    InvertRect(&a);InvertRect(&b);InvalRect(&a);InvalRect(&b);
    SetRect(&marker,damage.left+3,damage.top+6*line_h+2,damage.left+4,damage.top+6*line_h+3);
    InvertRect(&marker);want=GetPixel(marker.left,marker.top);marked=1;
   }else{InvertRect(&damage);InvalRect(&damage);}
   unsigned long model=exposure_hash();
   unsigned long frames=direct_stage_frames,ct=direct_stage_compose_ticks,pt=direct_stage_present_ticks;
   memset(jump_detail,0,sizeof jump_detail);memset(&bench_counts,0,sizeof bench_counts);
   unsigned long t=TickCount();update_window();unsigned long dt=TickCount()-t;
   ticks+=dt;if(!i)first=dt;if(dt>worst)worst=dt;
   stage+=direct_stage_frames-frames;compose+=direct_stage_compose_ticks-ct;present+=direct_stage_present_ticks-pt;
   native_rows+=jump_detail[3];glyph+=jump_detail[2];
   alloc.nh+=bench_counts.nh;alloc.sh+=bench_counts.sh;alloc.dh+=bench_counts.dh;
   alloc.np+=bench_counts.np;alloc.dp+=bench_counts.dp;alloc.nr+=bench_counts.nr;alloc.dr+=bench_counts.dr;
   long free=FreeMem(),space=MaxBlock();if(free<low)low=free;if(space<block)block=space;
   if(model!=exposure_hash())model_errors++;
   if(marked){if(GetPixel(marker.left,marker.top)!=want)protected_errors++;InvertRect(&marker);}
   int enabled=direct_stage_enabled;direct_stage_enabled=0;bench_pixels();direct_stage_enabled=enabled;
  }
  used+=snprintf(report+used,sizeof report-used,"EXPOSE case=%s trial=%d n=%d ticks=%lu first=%lu worst=%lu stage=%lu compose=%lu present=%lu native_rows=%lu native_glyph=%lu pixel=%d model=%d protected=%d heap_ready=%ld heap_low=%ld block_low=%ld alloc=%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
   test->name,trial,n,ticks,first,worst,stage,compose,present,native_rows,glyph,failures-oldfail,model_errors-oldmodel,protected_errors-before_protected,
   ready,low,block,alloc.nh,alloc.sh,alloc.dh,alloc.np,alloc.dp,alloc.nr,alloc.dr);
  bench_save();SystemTask();
 }
 bench_dispose();
 used+=snprintf(report+used,sizeof report-used,"END checks=%d pixel_failures=%d model_errors=%d io_errors=%d exposure_errors=%d protected_errors=%d heap_before=%ld heap_after=%ld largest_before=%ld largest_after=%ld\n",
  checks,failures,model_errors,io_errors,exposure_errors,protected_errors,heap,FreeMem(),largest,MaxBlock());
 bench_save();DisposePtr(reference);
}
