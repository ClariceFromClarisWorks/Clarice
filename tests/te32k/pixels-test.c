#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "pixels.h"
static unsigned char a[21888],b[21888];
static uint32_t state=13;
static unsigned next(void){state=state*1664525u+1013904223u;return state;}
int main(void){
 for(unsigned i=0;i<sizeof a;i++)a[i]=b[i]=(unsigned char)next();
 for(int n=0;n<20000;n++){
  int x=next()%512,y=next()%342,w=1+next()%(512-x),h=1+next()%(342-y);
  int fx=n&1?x+next()%w:next()%512,fy=n&1?y+next()%h:next()%342;
  int offset=fy*64+fx/8;unsigned char mask=128>>(fx%8);
  assert(bench_same_pixels(a,b,x,y,w,h));b[offset]^=mask;
  assert(bench_same_pixels(a,b,x,y,w,h)==!(fx>=x&&fx<x+w&&fy>=y&&fy<y+h));
  b[offset]^=mask;
 }
 puts("20,000 rectangle/edge/inside/outside pixel checks passed");return 0;
}
