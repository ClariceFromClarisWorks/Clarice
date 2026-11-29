/* Compare native volume and parent witnesses without flushing between mutations. */
static int catalog_witness(void){
 CInfoPBRec cat;short vol,ref=-1;long folder;char msg[200];unsigned char a[]={7,'w','i','t','n','e','s','A'},b[]={7,'w','i','t','n','e','s','B'};
 unsigned char *owned=NULL;
 if(directory("/tmp/completion",&vol,&folder))return 1;
 unsigned long count[9],date[9];int vals[9],err=0;
 for(int i=0;i<9;i++){
  if(i==2||i==6||i==7){unsigned long start=TickCount();while(TickCount()-start<100){if(app_yield())goto failed;}}
  if(i==1){err=HCreate(vol,folder,a,'CLRC','TEXT');if(!err)owned=a;}
  if(i==2){err=HRename(vol,folder,a,b);if(!err)owned=b;}
  if(i==3)err=HOpen(vol,folder,b,fsWrPerm,&ref);
  if(i==4){long n=1;err=FSWrite(ref,&n,"x");}
  if(i==5){err=FSClose(ref);ref=-1;}
  if(i==6){CInfoPBRec item;memset(&item,0,sizeof item);item.hFileInfo.ioNamePtr=b;item.hFileInfo.ioVRefNum=vol;item.hFileInfo.ioDirID=folder;err=PBGetCatInfoSync(&item);if(!err){item.hFileInfo.ioFlFndrInfo.fdFlags|=0x4000;item.hFileInfo.ioDirID=folder;err=PBSetCatInfoSync(&item);}}
  if(i==7){err=HDelete(vol,folder,b);if(!err)owned=NULL;}
  if(i==8)err=FlushVol(0,vol);
  HParamBlockRec pb;memset(&pb,0,sizeof pb);pb.volumeParam.ioVRefNum=vol;
  if(err||PBHGetVInfoSync(&pb))goto failed;
  memset(&cat,0,sizeof cat);cat.dirInfo.ioVRefNum=vol;cat.dirInfo.ioDrDirID=folder;cat.dirInfo.ioFDirIndex=-1;
  if(PBGetCatInfoSync(&cat))goto failed;
  count[i]=pb.volumeParam.ioVWrCnt;date[i]=cat.dirInfo.ioDrMdDat;vals[i]=cat.dirInfo.ioDrNmFls;
 }
 for(int i=0;i<9;i++){snprintf(msg,sizeof msg,"witness %d writes=%lu dir_mod=%lu count=%d\n",i,count[i],date[i],vals[i]);say(msg);}
 return 0;
failed:
 if(ref>=0)FSClose(ref);
 if(owned)HDelete(vol,folder,owned);
 return 1;
}
/* Opt in on disposable media containing the Q1 completion fixture. */
static void catalog_queries(void){
 char line[LINE_CAP],report[256];
 static const char *const input[]={"gre","sor","cat /bin/gr","cat /tmp/completion/n100/e","cat /tmp/completion/n1000/z","cat /tmp/completion/n1000/e0000","cat /tmp/completion/n1000/e000","cat /tmp/completion/n1000/absent","cat /tmp/completion/n1000/e0999"};
 for(int r=0;r<3;r++)for(unsigned i=0;i<sizeof input/sizeof *input;i++){
  strcpy(line,input[i]);int pos=strlen(line);shell_completion_reset();unsigned long start=TickCount();int n=shell_complete(line,&pos);
  snprintf(report,sizeof report,"query=%d matches=%d ticks=%lu line=%.100s\n",i,n,TickCount()-start,line);say(report);
 }
 {short vol;long dir;int err=directory("/tmp/completion/n1000",&vol,&dir);
  for(int stride=1;!err&&stride<=1024;stride*=4){unsigned long began=TickCount(),worst=0;int hits=0;
   for(int i=1;;){CInfoPBRec p;unsigned char leaf[256];memset(&p,0,sizeof p);p.hFileInfo.ioNamePtr=leaf;p.hFileInfo.ioVRefNum=vol;p.hFileInfo.ioDirID=dir;p.hFileInfo.ioFDirIndex=i;
    unsigned long start=TickCount();err=PBGetCatInfoSync(&p);unsigned long cost=TickCount()-start;if(cost>worst)worst=cost;
    if(err)break;hits++;if(i==1000)break;i+=stride;if(i>1000)i=1000;if(app_yield())return;}
   snprintf(report,sizeof report,"stride=%d records=%d ticks=%lu worst_call=%lu err=%d\n",stride,hits,TickCount()-began,worst,err);say(report);
  }}
}
