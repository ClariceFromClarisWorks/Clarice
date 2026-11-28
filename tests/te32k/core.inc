/* Test-only adapter calls the existing renderer; no algorithm substitutions. */
#define BENCH_ENGINE "Core"
#define BENCH_RESULT "Core-results.txt"
#include "common.h"
static WindowRecord bench_cover_record;
static int bench_top;
#ifdef CLARICE_LONG_INPUT_BENCH
enum { bench_edit_length=800,bench_edit_cursor=400 };
#else
enum { bench_edit_length=40,bench_edit_cursor=20 };
#endif
static char bench_edit_char(int i){
#ifdef CLARICE_LONG_INPUT_BENCH
 if(i%CLARICE_LONG_INPUT_SPACING==CLARICE_LONG_INPUT_SPACING-1)return '\n';
#endif
 return 'A'+(i+4)%26;
}
static void bench_full(void){force_draw=dirty=1;draw();}
static void bench_dispose(void){
 direct_stage_dispose();history_cache_dispose();glyph_planes_dispose();native_glyph_valid=0;
}
static void bench_prepare(int id){
 bench_sparse=id==B_SPARSEFULL||id==B_SPARSELINE;
 SetPort(win);busy=1;background=1;input[0]=0;cursor=0;select_start=select_end=-1;
 app_clear();SizeWindow(win,416,24*line_h,0);layout();
 SetRect(&bench_area,4,0,400,24*line_h);bench_top=0;
 int lines=id==B_INITIAL?0:(id==B_RESIZE?48:((id==B_APPEND1||id==B_APPEND100||id==B_BATCH100)?24:100));
 fixture_len=make_lines(fixture,0,lines,0);append_len=make_lines(appendbuf,24,100,1);
 term_write(fixture,fixture_len);
 if(id==B_LINE||id==B_PAGE||id==B_PAGES||id==B_SPARSELINE)bench_top=20;
 scrollback=viewport_live_first()-bench_top;
 if(id==B_EDIT){
#ifdef CLARICE_EDIT_HISTORY_BENCH
  term_puts("\n");scrollback=0;
#else
  app_clear();
#endif
  busy=0;background=0;for(int i=0;i<bench_edit_length;i++)input[i]=bench_edit_char(i);input[bench_edit_length]=0;cursor=bench_edit_cursor;}
 bench_full();ValidRect(&win->portRect);
 if(id==B_SELECT){selection_begin(10);selection_extend(11);}
 if(id==B_INITIAL)fixture_len=make_lines(fixture,0,24,0);
}
static void bench_step(int id,int i){
 switch(id){
 case B_INITIAL:term_write(fixture,fixture_len);draw();break;
 case B_APPEND1:case B_APPEND100:scrollback=0;term_write(appendbuf+i*63,63);draw();break;
 case B_BATCH100:scrollback=0;term_write(appendbuf,append_len);draw();break;
 case B_LINE:case B_PAGE:case B_PAGES:case B_SPARSELINE:{int delta=(i&1)?-1:1;if(id!=B_LINE&&id!=B_SPARSELINE)delta*=23;bench_top+=delta;scrollback=viewport_live_first()-bench_top;dirty=1;draw();break;}
 case B_EXPOSE:update_window();break;
 case B_FULL:case B_SPARSEFULL:bench_full();break;
 case B_SELECT:selection_extend((i&1)?30:50);break;
 case B_EDIT:key('X',0);draw();if(strlen(input)!=bench_edit_length+1||input[bench_edit_cursor]!='X')model_errors++;key(8,0);draw();break;
 case B_RESIZE:{int width=(i&1)?66:50;
#ifdef CLARICE_RESIZE_PROFILE
  unsigned long stage=TickCount();SizeWindow(win,20+width*6,24*line_h,0);
  resize_stage_ticks[0]+=TickCount()-stage;stage=TickCount();layout();
  resize_stage_ticks[1]+=TickCount()-stage;bench_area.right=4+width*6;stage=TickCount();draw();
  resize_stage_ticks[2]+=TickCount()-stage;
#else
  SizeWindow(win,20+width*6,24*line_h,0);layout();bench_area.right=4+width*6;draw();
#endif
  break;}
 }
}
static int bench_model(int id,int steps){
 int lines=id==B_INITIAL?24:(id==B_RESIZE?48:((id==B_APPEND1||id==B_APPEND100||id==B_BATCH100)?24:100));
 if(id==B_APPEND1||id==B_APPEND100)lines+=steps;if(id==B_BATCH100)lines+=100;
 if(id==B_EDIT){if(strlen(input)!=bench_edit_length||cursor!=bench_edit_cursor)return 1;for(int j=0;j<bench_edit_length;j++)if(input[j]!=bench_edit_char(j))return 1;return 0;}
 int bad=oldest_line!=0||current_line!=lines-1;
 for(int row=0;row<lines;row++){int n=bench_line_length(row);if(strlen(text[row])!=(size_t)n)bad++;for(int col=0;col<n;col++)if(text[row][col]!='A'+(row*7+col*11)%26){bad++;break;}}
 return bad;
}
static long bench_text_bytes(void){return sizeof text;}
static long bench_index_bytes(void){return sizeof wrapped;}
#ifdef CLARICE_EXPOSURE_BENCH
#include "../terminal-exposure/guest.inc"
#endif
static void core_comparison(void){
 SetPort(win);font_id=4;font_size=9;inverse=0;retained=128;render_mode=0;font_layout();
 MoveWindow(win,3,41,1);bench_win=win;bench_lh=line_h;bench_cw=cell_w;
 Rect r;SetRect(&r,107,41+6*line_h,305,41+18*line_h);cover=NewWindow(&bench_cover_record,&r,(const unsigned char*)"\pCover",0,plainDBox,(WindowPtr)-1,0,0);SetPort(win);
 if(0)bench_run(system_info.systemVersion); /* Keep shared helpers referenced. */
#ifdef CLARICE_EXPOSURE_BENCH
 exposure_run(system_info.systemVersion);
#else
 bench_run(system_info.systemVersion);
#endif
 CloseWindow(cover);ExitToShell();
}
