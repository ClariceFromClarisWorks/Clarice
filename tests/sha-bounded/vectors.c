#include <stdio.h>
#include <string.h>
#include <stdint.h>
static int polls,cancel_at;
static int auth_yield(void){return ++polls==cancel_at;}
static void wipe(void *p,size_t n){volatile unsigned char *v=p;while(n--)*v++=0;}
#include "../../src/commands/remote/pbkdf2.inc"
#include "vectors.h"
static int equal(const unsigned char *p,const char *h){const char *d="0123456789abcdef";for(int i=0;i<32;i++)if(d[p[i]>>4]!=h[2*i]||d[p[i]&15]!=h[2*i+1])return 0;return 1;}
extern long cli_write(int,const void*,unsigned long);
static int check(void){
 unsigned char pw[130],saltbuf[68],out[35],msg[132];int failures=0,checks=0;
 for(int offset=0;offset<2;offset++){
  for(unsigned j=0;j<sizeof vectors/sizeof vectors[0];j++){
   for(int i=0;i<vectors[j].p;i++)pw[i+offset]=(i*7+3)%256;
   for(int i=0;i<vectors[j].s;i++)saltbuf[i+offset]=(i*11+9)%256;
   memset(out,0xa5,sizeof out);polls=cancel_at=0;
   pbkdf2_sha256(pw+offset,vectors[j].p,saltbuf+offset,vectors[j].s,vectors[j].r,out+1,32);
   if(!equal(out+1,vectors[j].hex)||out[0]!=0xa5||out[33]!=0xa5)failures++;
   if(polls!=(vectors[j].r-1)/16)failures++;checks++;
  }
  for(unsigned j=0;j<sizeof hashes/sizeof hashes[0];j++){
   for(int i=0;i<hashes[j].n;i++)msg[i+offset]=(i*13+5)%256;
   struct sha256 h;sha256_init(&h);sha256_update(&h,msg+offset,hashes[j].n);sha256_sum(&h,out+1);
   if(!equal(out+1,hashes[j].hex))failures++;checks++;
  }
 }
 polls=0;cancel_at=1;memset(out,0,sizeof out);pbkdf2_sha256((unsigned char*)"password",8,(unsigned char*)"salt",4,1000,out,32);if(polls!=1)failures++;
 char summary[100];snprintf(summary,sizeof summary,"SHA/PBKDF2 vectors: %d checks, %d failures; cancellation polls=%d\n",checks,failures,polls);

#ifdef __m68k__
 cli_write(1,summary,strlen(summary));
#else
 fputs(summary,stdout);
#endif
 return failures?1:0;
}
#ifdef __m68k__
int clarice_main(int argc,char **argv){(void)argc;(void)argv;return check();}
#else
int main(void){return check();}
#endif
