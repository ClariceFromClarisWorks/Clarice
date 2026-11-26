#ifndef TE32K_BENCH_PIXELS_H
#define TE32K_BENCH_PIXELS_H
#include <string.h>
/* Compare a bounded monochrome rectangle without including neighbouring bits. */
static int bench_same_pixels(const unsigned char *old,const unsigned char *now,
                             int px,int py,int width,int height){
 int first=px>>3,last=(px+width-1)>>3;
 unsigned char leftmask=255>>(px&7),rightmask=255<<(7-((px+width-1)&7));
 for(int y=0;y<height;y++){
  const unsigned char *a=old+(py+y)*64,*b=now+(py+y)*64;
  if(first==last){if((a[first]^b[first])&(leftmask&rightmask))return 0;}
  else if(((a[first]^b[first])&leftmask)||((a[last]^b[last])&rightmask)||
          (last>first+1&&memcmp(a+first+1,b+first+1,last-first-1)))return 0;
 }
 return 1;
}
#endif
