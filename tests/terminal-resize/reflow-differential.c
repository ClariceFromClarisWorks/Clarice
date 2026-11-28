/* Compare the resize correction with the accepted bytewise implementation.
   Whole-result comparison includes unused cells, ring eviction and anchors. */
#include "reflow.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
void original_terminal_reflow(TerminalReflow *,const char [TERM_ROWS][TERM_COLS],const unsigned char *,long,long,long,int,int);
static TerminalReflow source,expected,actual;
static unsigned long state=12345;
static unsigned next(void){state=(state*1664525UL+1013904223UL)&0xffffffffUL;return (unsigned)(state>>8);}
int main(void){
 for(int test=0;test<20000;test++){
  memset(&source,0,sizeof source);
  int width=1+next()%130,retained=1+next()%128,count=1+next()%128;
  long first=next()%100000,last=first+count-1,anchor=first+next()%(count+2);
  for(long row=first;row<=last;row++){
   unsigned slot=row%128;int n=next()%133;
   if(test%5==0)n=width;if(test%7==0)n=0;if(test%11==0)n=132;
   for(int i=0;i<n;i++)source.lines[slot][i]=1+next()%255;
   source.wraps[slot]=next()%2;
  }
  original_terminal_reflow(&expected,source.lines,source.wraps,first,last,anchor,width,retained);
  terminal_reflow(&actual,source.lines,source.wraps,first,last,anchor,width,retained);
  if(memcmp(&actual,&expected,sizeof actual)){fprintf(stderr,"Mismatch test=%d width=%d retained=%d\n",test,width,retained);return 1;}
 }
 puts("PASS 20000 differential reflows: widths, hard/soft/empty/exact/full rows, ring eviction, anchors, extended bytes");return 0;
}
