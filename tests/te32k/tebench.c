#include <Multiverse.h>
#include <limits.h>
#include "TE32K.h"
#define BENCH_ENGINE "TE32K"
#define BENCH_RESULT "TE32K-results.txt"
#include "common.h"
static TE32KHandle te;
static WindowRecord record,cover_record;
static ControlHandle bar;
static int top_line,bar_value=-1,bar_max=-1;
static LongRect view;
static void sync_bar(int force){
 int max=(**te).nLines-24;if(max<0)max=0;
 int value=-(**te).destRect.top/bench_lh;
 if(force||max!=bar_max){SetControlMaximum(bar,max);bar_max=max;}
 if(force||value!=bar_value){SetControlValue(bar,value);bar_value=value;}
 if(force)Draw1Control(bar);
}
static void bench_full(void){TE32KUpdate(&view,te);sync_bar(1);}
static void bench_dispose(void){if(te){TE32KDispose(te);te=0;}}
static void bench_prepare(int id){
 bench_sparse=id==B_SPARSEFULL||id==B_SPARSELINE;
 SetPort(bench_win);SizeWindow(bench_win,416,24*bench_lh,0);SizeControl(bar,16,24*bench_lh-14);MoveControl(bar,401,0);
 SetRect(&bench_area,4,0,400,24*bench_lh);RectToLongRect(&bench_area,&view);
 /* TE32K draws one pixel inside its view. Keep its native margin and match
    Core's character origin at x=4; otherwise SelView shifts the text at CR. */
 view.left=3;
 LongRect dest=view;dest.left=3;te=TE32KNew(&dest,&view);(**te).active=0;
 int lines=id==B_INITIAL?0:(id==B_RESIZE?48:((id==B_APPEND1||id==B_APPEND100||id==B_BATCH100)?24:100));
 fixture_len=make_lines(fixture,0,lines,0);append_len=make_lines(appendbuf,24,100,1);top_line=0;
 if(id==B_EDIT){memcpy(fixture,"/ > ",4);for(int i=4;i<44;i++)fixture[i]='A'+i%26;fixture[44]=0;fixture_len=44;}
 TE32KSetText(fixture,fixture_len,te);
 if(id==B_LINE||id==B_PAGE||id==B_PAGES||id==B_SPARSELINE){top_line=20;(**te).destRect.top=-20L*bench_lh;(**te).destRect.bottom=view.bottom-20L*bench_lh;}
 if(id==B_SELECT){(**te).active=1;TE32KSetSelect(10,11,te);}
 if(id==B_EDIT){TE32KSetSelect(24,24,te);TE32KActivate(te);}
 bench_full();ValidRect(&bench_win->portRect);
 if(id==B_INITIAL)fixture_len=make_lines(fixture,0,24,0);
}
/* The historical bulk insert scans CRs from insertion+1 without a length bound.
   Avoid a leading CR through its public return-key API; do not patch the engine. */
static void append_text(char *p,long n){TE32KActivate(te);TE32KKey(13,te);TE32KDeactivate(te);TE32KInsert(p+1,n-1,te);TE32KSelView(te);sync_bar(0);}
static void bench_step(int id,int i){
 switch(id){
 case B_INITIAL:TE32KSetText(fixture,fixture_len,te);bench_full();break;
 case B_APPEND1:case B_APPEND100:append_text(appendbuf+i*63,63);break;
 case B_BATCH100:append_text(appendbuf,append_len);break;
 case B_LINE:case B_PAGE:case B_PAGES:case B_SPARSELINE:{int delta=(i&1)?-1:1;if(id!=B_LINE&&id!=B_SPARSELINE)delta*=23;top_line+=delta;TE32KScroll(0,-delta*bench_lh,te);sync_bar(0);break;}
 case B_EXPOSE:{LongRect damaged;Rect r=(*((WindowPeek)bench_win)->updateRgn)->rgnBBox;Point p={r.top,r.left};GlobalToLocal(&p);OffsetRect(&r,p.h-r.left,p.v-r.top);RectToLongRect(&r,&damaged);BeginUpdate(bench_win);TE32KUpdate(&damaged,te);EndUpdate(bench_win);break;}
 case B_FULL:case B_SPARSEFULL:bench_full();break;
 case B_SELECT:TE32KSetSelect(10,(i&1)?30:50,te);break;
 case B_EDIT:TE32KKey('X',te);if((**te).teLength!=45||(*(**te).hText)[24]!='X')model_errors++;TE32KKey(8,te);break;
 case B_RESIZE:{int width=(i&1)?66:50;SizeWindow(bench_win,20+width*6,24*bench_lh,0);MoveControl(bar,5+width*6,0);view.right=4+width*6;(**te).viewRect=view;(**te).destRect.right=view.right;bench_area.right=view.right;TE32KCalText(te);bench_full();break;}
 }
}
static int bench_model(int id,int steps){
 int lines=id==B_INITIAL?24:(id==B_RESIZE?48:((id==B_APPEND1||id==B_APPEND100||id==B_BATCH100)?24:100));
 if(id==B_APPEND1||id==B_APPEND100)lines+=steps;if(id==B_BATCH100)lines+=100;
 if(id!=B_EDIT)fixture_len=make_lines(fixture,0,lines,0);
 int bad=(**te).teLength!=fixture_len;
 if(!bad)bad=memcmp(*(**te).hText,fixture,fixture_len)!=0;
 if((**te).nLines!=(id==B_EDIT?1:lines))bad++;
 for(long j=0;j<(**te).nLines;j++)if((**te).lineStarts[j]>(**te).lineStarts[j+1]||(**te).lineStarts[j+1]>(**te).teLength)bad++;
 return bad;
}
static long bench_text_bytes(void){return GetHandleSize((**te).hText);}
static long bench_index_bytes(void){return GetHandleSize((Handle)te);}
static void bench_over32k(void){
 long before=FreeMem();Ptr large=NewPtr(640L*63L+1);if(!large){used+=snprintf(report+used,sizeof report-used,"over32k allocation_failed\n");bench_save();return;}
 bench_sparse=0;long n=make_lines(large,0,640,0);bench_prepare(B_INITIAL);
 TE32KSetText(large,n,te);TE32KScroll(0,-616L*bench_lh,te);
 int bad=(**te).teLength!=40319L||(**te).nLines!=640L||(**te).lineStarts[616]!=38808L||memcmp(*(**te).hText,large,n);
 long payload=bench_text_bytes()+bench_index_bytes();reference=NewPtr(21888);int pixel=-1;
 if(reference){pixel=bench_pixels();bench_snapshot_file("over32k");DisposePtr(reference);}
 bench_dispose();DisposePtr(large);
 used+=snprintf(report+used,sizeof report-used,"over32k bytes=%ld rows=640 top=616 model=%d pixel=%d payload=%ld cleanup=%ld (TE32K only, untimed)\n",n,bad,pixel,payload,FreeMem()-before);bench_save();
}
int main(void){
 InitGraf(&qd.thePort);InitFonts();InitWindows();InitMenus();TEInit();InitDialogs(0);InitCursor();
 SetApplLimit(LMGetApplLimit()-65536);MaxApplZone();MoreMasters();
 Rect r;SetRect(&r,3,41,419,305);bench_win=NewWindow(&record,&r,(const unsigned char*)"\pTE32K comparison",1,documentProc,(WindowPtr)-1,1,0);SetPort(bench_win);
 TextFont(4);TextSize(9);TextFace(0);TextMode(srcCopy);FontInfo f;GetFontInfo(&f);bench_lh=f.ascent+f.descent+f.leading;bench_cw=CharWidth('M');
 SetRect(&r,401,0,417,24*bench_lh-14);bar=NewControl(bench_win,&r,(const unsigned char*)"\p",1,0,0,0,scrollBarProc,0);
 SetRect(&r,107,41+6*bench_lh,305,41+18*bench_lh);cover=NewWindow(&cover_record,&r,(const unsigned char*)"\pCover",0,plainDBox,(WindowPtr)-1,0,0);SetPort(bench_win);
 EventRecord ev;WaitNextEvent(0,&ev,0,0);SelectWindow(bench_win);SetPort(bench_win);
 SysEnvRec sys;SysEnvirons(1,&sys);TE32KInit();bench_run(sys.systemVersion);bench_over32k();
 if(TE32KScrpHandle)DisposeHandle(TE32KScrpHandle);DisposeControl(bar);CloseWindow(cover);CloseWindow(bench_win);ExitToShell();return 0;
}
