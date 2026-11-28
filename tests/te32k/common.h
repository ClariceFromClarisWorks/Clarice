#if defined(CLARICE_LONG_INPUT_BENCH) && !defined(CLARICE_LONG_INPUT_SPACING)
#define CLARICE_LONG_INPUT_SPACING 97
#endif
/* Original, isolated benchmark; no historical TE32K code is distributed here. */
#include <stdio.h>
#include <string.h>
#include "counts.h"
#include "pixels.h"
BenchCounts bench_counts;
enum { B_INITIAL,B_APPEND1,B_APPEND100,B_BATCH100,B_LINE,B_PAGE,B_PAGES,
       B_EXPOSE,B_FULL,B_SELECT,B_EDIT,B_RESIZE,B_SPARSEFULL,B_SPARSELINE,B_CASES };
static const char *bnames[B_CASES]={"initial24","append1","append100_paint_each",
 "append100_paint_once","scroll1","scroll_page","repeated_pages","expose_quarter",
 "full_redraw","selection","insert_delete","resize_reflow","sparse_full","sparse_scroll1"};
static const int bn[B_CASES]={1,1,100,1,24,1,24,12,12,100,100,12,12,24};
static char fixture[9000],appendbuf[6400],report[24000];
static Ptr reference;
static int used,checks,failures,io_errors,model_errors,bench_sparse,exposure_errors;
static short bench_lh,bench_cw;
static Rect bench_area;
static WindowPtr bench_win,cover;
static long fixture_len,append_len;
static int bench_line_length(int row){return bench_sparse?7+(row*11)%50:62;}
#ifdef CLARICE_RESIZE_PROFILE
static unsigned long resize_stage_ticks[3];
#endif
static int bench_selected_case(int id){
#ifdef CLARICE_RESIZE_PROFILE
 return id==B_RESIZE;
#endif
#ifdef CLARICE_EDIT_HISTORY_BENCH
 return id==B_EDIT;
#elif defined(CLARICE_SMALL_UPDATE_BENCH)
 return id==B_LINE||id==B_EDIT||id==B_SPARSELINE;
#elif defined(BENCH_FOCUS)
 return id==B_APPEND1||id==B_APPEND100||id==B_BATCH100||id==B_EXPOSE||id==B_SPARSEFULL||id==B_SPARSELINE;
#else
 (void)id;return 1;
#endif
}
static void bench_prepare(int);
static void bench_step(int,int);
static void bench_full(void);
static void bench_dispose(void);
static int bench_model(int,int);
static long bench_text_bytes(void);
static long bench_index_bytes(void);
static void bench_save(void){
 unsigned char name[64];short f;long n=used;int e;
 name[0]=(unsigned char)strlen(BENCH_RESULT);memcpy(name+1,BENCH_RESULT,name[0]);
 e=HCreate(0,0,name,'CLRC','TEXT');if(e&&e!=dupFNErr){io_errors++;return;}
 e=HOpen(0,0,name,fsWrPerm,&f);if(e){io_errors++;return;}
 if(SetEOF(f,0)||FSWrite(f,&n,report)||n!=used)io_errors++;
 if(FSClose(f))io_errors++;if(FlushVol(0,0))io_errors++;
}
static long make_lines(char *b,int first,int count,int leading){
 long n=0;for(int row=0;row<count;row++){
  if(row||leading)b[n++]='\r';
  for(int col=0;col<bench_line_length(first+row);col++)b[n++]=(char)('A'+((first+row)*7+col*11)%26);
 }b[n]=0;return n;
}
static void bench_snapshot_file(const char *label){
 unsigned char name[64];char leaf[60],head[40];short f;
 snprintf(leaf,sizeof leaf,"%s-%s.pbm",BENCH_ENGINE,label);
 name[0]=(unsigned char)strlen(leaf);memcpy(name+1,leaf,name[0]);
 HCreate(0,0,name,'CLRC','TEXT');if(HOpen(0,0,name,fsWrPerm,&f))return;
 SetEOF(f,0);long n=snprintf(head,sizeof head,"P4\n512 342\n");FSWrite(f,&n,head);
 HideCursor();BlockMove(bench_win->portBits.baseAddr,reference,21888);ShowCursor();
 n=21888;FSWrite(f,&n,reference);FSClose(f);FlushVol(0,0);
}
static int bench_pixels(void){
 HideCursor();BlockMove(bench_win->portBits.baseAddr,reference,21888);ShowCursor();
 bench_full();int px=bench_area.left-bench_win->portBits.bounds.left;
 int py=bench_area.top-bench_win->portBits.bounds.top,failed=0;
 HideCursor();failed=!bench_same_pixels((unsigned char*)reference,(unsigned char*)bench_win->portBits.baseAddr,px,py,
 bench_area.right-bench_area.left,bench_area.bottom-bench_area.top);
 ShowCursor();checks++;failures+=failed;return failed;
}
/* Cover manipulation is outside the timed update: repaint newly exposed area. */
static void bench_cover(void){
 SetPort(bench_win);ValidRect(&bench_win->portRect);ShowWindow(cover);SelectWindow(cover);
 SetPort(cover);PaintRect(&cover->portRect);HideWindow(cover);SelectWindow(bench_win);SetPort(bench_win);
 if(EmptyRgn(((WindowPeek)bench_win)->updateRgn))exposure_errors++;
}
static void bench_run(unsigned short system){
 reference=NewPtr(21888);if(!reference)return;
 used=snprintf(report,sizeof report,"engine=%s system=%04x font=Monaco9 cell=%d line=%d columns=66 rows=24 ticks=60Hz normal-video\n",BENCH_ENGINE,system,bench_cw,bench_lh);
 used+=snprintf(report+used,sizeof report-used,"alloc=NewHandle,SetHandleSize,DisposeHandle,NewPtr,DisposePtr,NewRgn,DisposeRgn; explicit source calls only; first/worst ticks are per operation; allocations exclude setup/oracle; memory includes harness; no internal Toolbox peak estimate\n");
#ifdef CLARICE_EDIT_HISTORY_BENCH
 used+=snprintf(report+used,sizeof report-used,"variant=edit-after-100-completed-lines; separate from accepted TE32K empty-window fixture\n");
#endif
#ifdef CLARICE_LONG_INPUT_BENCH
 used+=snprintf(report+used,sizeof report-used,"input=800-bytes cursor=400 newline-every=%d; separate long-input fixture with configurable explicit newlines\n",CLARICE_LONG_INPUT_SPACING);
#endif
 long overall=FreeMem(),overallblock=MaxBlock();
 if(FrontWindow()!=bench_win){used+=snprintf(report+used,sizeof report-used,"ABORT: benchmark window not frontmost\n");bench_save();DisposePtr(reference);return;}
 for(int pass=0;pass<3;pass++)for(int id=0;id<B_CASES;id++){
  if(!bench_selected_case(id))continue;
  bench_dispose();long before=FreeMem();bench_prepare(id);long ready=FreeMem(),largest=MaxBlock();
  Point tl={bench_area.top,bench_area.left},br={bench_area.bottom-1,bench_area.right-1};
  if(!PtInRgn(tl,bench_win->visRgn)||!PtInRgn(br,bench_win->visRgn)||FrontWindow()!=bench_win){used+=snprintf(report+used,sizeof report-used,"ABORT: hidden viewport pass=%d case=%s\n",pass,bnames[id]);bench_save();return;}
  used+=snprintf(report+used,sizeof report-used,"start pass=%d case=%s\n",pass,bnames[id]);bench_save();
  unsigned long ticks=0,first=0,worst=0;memset(&bench_counts,0,sizeof bench_counts);
#ifdef CLARICE_RESIZE_PROFILE
  memset(resize_stage_ticks,0,sizeof resize_stage_ticks);
#endif
#ifdef CLARICE_PHASE2_PROFILE
  p2_reset();memset(profile,0,sizeof profile);memset(jump_detail,0,sizeof jump_detail);draw_bar_ticks=0;
#endif
  for(int i=0;i<bn[id];i++){
   if(id==B_EXPOSE)bench_cover();
   unsigned long t=TickCount();bench_step(id,i);unsigned long dt=TickCount()-t;
   ticks+=dt;if(!i)first=dt;if(dt>worst)worst=dt;
   if((i+1)%25==0){used+=snprintf(report+used,sizeof report-used,"progress pass=%d case=%s step=%d ticks=%lu\n",pass,bnames[id],i+1,ticks);bench_save();}
  }
#ifdef CLARICE_RESIZE_PROFILE
  used+=snprintf(report+used,sizeof report-used,"RESIZE pass=%d size=%lu layout=%lu paint=%lu prefs=0\n",pass,resize_stage_ticks[0],resize_stage_ticks[1],resize_stage_ticks[2]);
#endif
  BenchCounts counts=bench_counts;long end=FreeMem(),textbytes=bench_text_bytes(),indexbytes=bench_index_bytes();
#ifdef CLARICE_PHASE2_PROFILE
  used+=snprintf(report+used,sizeof report-used,"PROFILE pass=%d case=%s ticks=%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu calls=%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu native=%lu,%lu,%lu,%lu plan=%lu prepare=%lu glyph=%lu rows=%lu bar=%lu\n",pass,bnames[id],
   p2_ticks[0],p2_ticks[1],p2_ticks[2],p2_ticks[3],p2_ticks[4],p2_ticks[5],p2_ticks[6],p2_ticks[7],
   p2_calls[0],p2_calls[1],p2_calls[2],p2_calls[3],p2_calls[4],p2_calls[5],p2_calls[6],p2_calls[7],
   profile[0],profile[1],profile[2],profile[3],jump_detail[0],jump_detail[1],jump_detail[2],jump_detail[3],draw_bar_ticks);
#endif
  int pix=bench_pixels(),model=bench_model(id,bn[id]);model_errors+=model;
  if(!pass&&(id==B_INITIAL||id==B_APPEND100||id==B_SELECT||id==B_RESIZE))bench_snapshot_file(bnames[id]);
  bench_dispose();long clean=FreeMem();
  used+=snprintf(report+used,sizeof report-used,"pass=%d case=%s n=%d ticks=%lu first=%lu worst=%lu pixel=%d model=%d setup=%ld retained=%ld cleanup=%ld largest=%ld textbytes=%ld indexbytes=%ld alloc=%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",pass,bnames[id],bn[id],ticks,first,worst,pix,model,before-ready,before-end,clean-before,largest,textbytes,indexbytes,counts.nh,counts.sh,counts.dh,counts.np,counts.dp,counts.nr,counts.dr);
  bench_save();SystemTask();
 }
 /* Untimed replay checks every intermediate frame, including alternate directions. */
 for(int id=0;id<B_CASES;id++){
  if(!bench_selected_case(id))continue;
  bench_prepare(id);int oldfail=failures;
  for(int i=0;i<bn[id];i++){if(id==B_EXPOSE)bench_cover();bench_step(id,i);bench_pixels();}
  int model=bench_model(id,bn[id]);model_errors+=model;bench_dispose();
  used+=snprintf(report+used,sizeof report-used,"replay=%s frames=%d pixel_failures=%d model=%d\n",bnames[id],bn[id],failures-oldfail,model);bench_save();
 }
 used+=snprintf(report+used,sizeof report-used,"END checks=%d pixel_failures=%d model_errors=%d io_errors=%d exposure_errors=%d heap_before=%ld heap_after=%ld largest_before=%ld largest_after=%ld\n",checks,failures,model_errors,io_errors,exposure_errors,overall,FreeMem(),overallblock,MaxBlock());
 bench_save();DisposePtr(reference);
}
