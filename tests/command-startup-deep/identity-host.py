"""Exercise real identity helper: bound volume, mismatches and native failures."""
from pathlib import Path
import subprocess,tempfile
s=Path('src/clx-record.inc').read_text();a=s.index('static int clx_identity(');b=s.index('\n#endif',a)
pre=r'''
#include <assert.h>
#include <string.h>
#include <stdio.h>
typedef struct {short ioRefNum,ioFCBVRefNum;long ioFCBFlNm,ioFCBParID,ioFCBEOF;} FCBPBRec;
typedef struct {struct {short ioVRefNum;long ioDirID,ioFlParID,ioFlLgLen,ioFlCrDat,ioFlMdDat,ioFlRLgLen;int ioFlAttrib;} hFileInfo;} CInfoPBRec;
typedef struct {struct {short ioVRefNum;long ioVCrDate;} volumeParam;} HParamBlockRec;
static int fail, mismatch,calls;
static int PBGetFCBInfoSync(FCBPBRec *p){if(fail==1)return -36;assert(p->ioRefNum==7);p->ioFCBVRefNum=-2;p->ioFCBFlNm=12;p->ioFCBParID=9;p->ioFCBEOF=100;return 0;}
static int info(const char *n,CInfoPBRec *p){assert(!strcmp(n,"Other:bin:tool"));if(fail==2)return -36;memset(p,0,sizeof *p);p->hFileInfo.ioVRefNum=mismatch==1?-1:-2;p->hFileInfo.ioDirID=mismatch==2?13:12;p->hFileInfo.ioFlParID=mismatch==3?10:9;p->hFileInfo.ioFlLgLen=mismatch==4?101:100;p->hFileInfo.ioFlCrDat=34;p->hFileInfo.ioFlMdDat=56;p->hFileInfo.ioFlRLgLen=78;p->hFileInfo.ioFlAttrib=1;return 0;}
static int PBHGetVInfoSync(HParamBlockRec *p){calls++;assert(p->volumeParam.ioVRefNum==-2);if(fail==3)return -36;p->volumeParam.ioVCrDate=22;return 0;}
static void clx_put32(unsigned char *p,unsigned long n){p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;}
'''
main=r'''
int main(void){unsigned char out[32],expected[32]={0};unsigned long values[]={22,12,9,34,56,100,78,1};for(int i=0;i<8;i++)clx_put32(expected+4*i,values[i]);assert(clx_identity(7,"Other:bin:tool",out));assert(!memcmp(out,expected,32)&&calls==1);for(mismatch=1;mismatch<=4;mismatch++){calls=0;assert(!clx_identity(7,"Other:bin:tool",out)&&!calls);}mismatch=0;for(fail=1;fail<=3;fail++)assert(!clx_identity(7,"Other:bin:tool",out));puts("PASS identity: bound volume, exact receipt bytes, four identity mismatches, three native failures");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'check.c').write_text(pre+s[a:b]+main);subprocess.run(['cc','-fsanitize=address,undefined',str(p/'check.c'),'-o',str(p/'check')],check=True);subprocess.run([str(p/'check')],check=True)
