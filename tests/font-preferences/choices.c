#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "font-choices.h"
static void word(unsigned char *p,unsigned n){p[0]=n>>8;p[1]=n;}
int main(void){unsigned char fond[96]={0};unsigned long sizes;int fixed=0;
 word(fond,0x8000);word(fond+52,5);
 unsigned records[][2]={{9,0},{12,0},{12,0},{14,1},{0,0},{36,0}};
 for(int i=0;i<6;i++){word(fond+54+6*i,records[i][0]);word(fond+56+6*i,records[i][1]);}
 assert(font_fond_choices(fond,90,&sizes,&fixed)&&fixed&&sizes==((1UL<<3)|(1UL<<6)));
 for(unsigned n=0;n<90;n++){sizes=123;assert(!font_fond_choices(fond,n,&sizes,&fixed)&&!sizes);}
 word(fond+52,65535);assert(!font_fond_choices(fond,sizeof fond,&sizes,&fixed));word(fond+52,5);
 word(fond,0);assert(font_fond_choices(fond,90,&sizes,&fixed)&&!fixed);
 assert(font_nearest_size(sizes,9)==9&&font_nearest_size(sizes,11)==12&&font_nearest_size(sizes,24)==12);
 assert(font_nearest_size((1UL<<0)|(1UL<<18),15)==6);
 assert(font_nearest_size(0,11)==11); /* explicit scaled fallback */
 word(fond+54,6);word(fond+60,24);word(fond+66,5);
 assert(font_fond_choices(fond,90,&sizes,&fixed)&&sizes==((1UL<<0)|(1UL<<18)));
 puts("PASS bounded FOND: all truncations, count overflow, fixed/proportional, plain bitmap strikes, duplicates, range, nearest and scaled fallback");
}
