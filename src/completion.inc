/* Streaming completion: first Tab computes a common prefix, second Tab offers
 * bounded pages. No directory entries or executable images are retained. */
#define COMPLETION_PAGE 16
#define COMPLETION_SCAN_BATCH 8
#define COMPLETION_SPAN 24
typedef struct {const char *prefix;char common[PATH_CAP];int count,show,shown,stop,page_count,page_chars;} Completion;
static int completion_prefix(const char *s,const char *p){for(;*p;s++,p++)if(!*s||tolower((unsigned char)*s)!=tolower((unsigned char)*p))return 0;return 1;}
static void completion_item(Completion *c,const char *name){
 if(c->stop||strlen(name)>=PATH_CAP||!completion_prefix(name,c->prefix))return;
 if(!c->count)strcpy(c->common,name);else{int i=0;while(c->common[i]&&name[i]&&tolower((unsigned char)c->common[i])==tolower((unsigned char)name[i]))i++;c->common[i]=0;}
 c->count++;
 if(!c->show){if(c->count>1&&strlen(c->common)<=strlen(c->prefix))c->stop=1;return;}
 if(c->shown&&(c->page_count==COMPLETION_PAGE||c->page_chars+(int)strlen(name)+2>app_columns()*4)){if(!app_completion_more()){c->stop=app_completion_poll()?2:1;return;}c->page_count=c->page_chars=0;}
 if(!c->shown)term_puts("\n");term_puts(name);term_puts("  ");c->shown++;c->page_count++;c->page_chars+=strlen(name)+2;
}
static void complete_functions(Completion *);
static int builtin_name(const char *s){int i;for(i=0;commands[i];i++)if(!strcmp(commands[i],s))return 1;return 0;}
static void complete_directory(const char *dir,Completion *c,int command){
 char native[PATH_CAP],canonical[PATH_CAP],candidate[100],full[PATH_CAP];
 CInfoPBRec pb;unsigned char name[256];int index=1,e,ordered=0;size_t dir_length=strlen(dir);
 if(c->stop)return;
 e=cli_resolve_info(dir,native,canonical,&pb);
 if(e&&(e!=fnfErr||resolve_ex(dir,native,canonical,1)||strcmp(canonical,"/mnt")))return;
 if(!strcmp(canonical,"/mnt")){char volume[32];while(!c->stop&&!volume_name(index++,volume)){if(app_completion_poll()){c->stop=2;break;}if(encode_name(volume,candidate,sizeof candidate))continue;strcat(candidate,"/");completion_item(c,candidate);}return;}
 if(!(pb.hFileInfo.ioFlAttrib&16))return;
 short vol=pb.dirInfo.ioVRefNum;long id=pb.dirInfo.ioDrDirID;
 unsigned items=(unsigned short)pb.dirInfo.ioDrNmFls;
 int next_probe=COMPLETION_SCAN_BATCH+1,preceding=0;
 size_t native_length=strlen(native);if(native_length&&native[native_length-1]!=':')native_length++;
 memset(&pb,0,sizeof pb);
 while(!c->stop){
  if(index>1&&!((index-1)%COMPLETION_SCAN_BATCH)&&app_completion_poll()){c->stop=2;break;}
  if(index==9&&catalog_alnum((unsigned char)c->prefix[0]))ordered=classic_catalog_order(vol);
  /* A forward index jump on classic HFS traverses the intervening records
     inside the File Manager. Limit each jump and poll between them. */
  if(index>32767){c->stop=2;break;}
  if(ordered&&!command&&!c->show&&(preceding||c->count>=2)&&index>=next_probe&&
     items>=4*COMPLETION_SPAN&&index<=32768-COMPLETION_SPAN&&
     (unsigned)index+COMPLETION_SPAN-1<=items&&dir_length+96<sizeof full){
   int last=index+COMPLETION_SPAN-1;
   pb.hFileInfo.ioNamePtr=name;pb.hFileInfo.ioVRefNum=vol;pb.hFileInfo.ioDirID=id;pb.hFileInfo.ioFDirIndex=last;
   e=PBGetCatInfoSync(&pb);if(e&&e!=fnfErr){c->stop=2;break;}
   if(!e&&name[0]>31){c->stop=2;break;}
   if(!e){
    name[name[0]+1]=0;
    /* If even the far end precedes the prefix, none can match. If we've
       already seen two matches, a complete ASCII common prefix on both
       boundaries cannot be shortened by any name sorted between them. */
    int before=catalog_past_prefix((const unsigned char*)c->prefix,(const char*)name+1);
    int inside=c->count>=2&&completion_prefix((char*)name+1,c->common);
    if(inside){for(const char *q=c->common;*q;q++)if(!catalog_alnum((unsigned char)*q)){inside=0;break;}}
    if(before||inside){
     if(inside)c->count+=last-index+1;
     index=last+1;next_probe=index;
     if(app_completion_poll()){c->stop=2;break;}continue;
    }
   }
   next_probe=last+1;
  }
  pb.hFileInfo.ioNamePtr=name;pb.hFileInfo.ioVRefNum=vol;pb.hFileInfo.ioDirID=id;pb.hFileInfo.ioFDirIndex=index++;
  e=PBGetCatInfoSync(&pb);if(e){if(e!=fnfErr)c->stop=2;break;}
  if(name[0]>31){c->stop=2;break;}name[name[0]+1]=0;
  if(ordered&&catalog_past_prefix(name+1,c->prefix))break;
  preceding=ordered&&catalog_past_prefix((const unsigned char*)c->prefix,(const char*)name+1);
  if(encode_name((char*)name+1,candidate,sizeof candidate)||!completion_prefix(candidate,c->prefix))continue;
  size_t length=strlen(candidate);if(dir_length+length+2>=sizeof full)continue;
  int folder=pb.hFileInfo.ioFlAttrib&16,link=is_link(&pb);
  if(link||command>1){memcpy(full,dir,dir_length);full[dir_length]='/';memcpy(full+dir_length+1,candidate,length+1);}
  if(command){
   if(folder||builtin_name(candidate)||(!link&&native_length+name[0]>=255))continue;
   /* The first PATH directory has no earlier executable to shadow this entry.
      Open its catalog leaf directly; Clarice links still use normal resolution. */
   if(!(link?program_kind(full):program_kind_at(candidate,vol,id,name)))continue;
   if(command>1){char selected[PATH_CAP];if(command_path(candidate,selected,0)!=1||strcmp(selected,full))continue;}
  }else{if(link){short v;long d;folder=!directory(full,&v,&d);}if(folder)strcat(candidate,"/");}
  completion_item(c,candidate);
 }
}
static char previous[LINE_CAP];static int previous_cursor=-1;
void shell_completion_reset(void){previous_cursor=-1;}
int shell_complete(char *line,int *cursor){
 Completion c;memset(&c,0,sizeof c);c.show=previous_cursor==*cursor&&!strcmp(previous,line);
 char token[PATH_CAP],dir[PATH_CAP],encoded[LINE_CAP];int start=0,q=0,j=0,i,cmd=1;const char *base;
 for(i=0;i<*cursor;i++){char ch=line[i];if(ch=='\\'&&q!=1){i++;continue;}if(ch=='\''&&q!=2){q=q==1?0:1;continue;}if(ch=='"'&&q!=1){q=q==2?0:2;continue;}if(!q&&(ch==' '||ch=='\t')){start=i+1;cmd=0;}}
 q=0;for(i=start;i<*cursor;i++){char ch=line[i];if(ch=='\''&&q!=2){q=q==1?0:1;continue;}if(ch=='"'&&q!=1){q=q==2?0:2;continue;}if(ch=='\\'&&q!=1&&i+1<*cursor)ch=line[++i];if(j>=PATH_CAP-2){previous_cursor=-1;return 0;}token[j++]=ch;}token[j]=0;
 if(cmd&&!strchr(token,'/')){c.prefix=token;for(i=0;commands[i]&&!c.stop;i++)completion_item(&c,commands[i]);complete_functions(&c);const char *path=env_get("PATH");int position=1;while(!c.stop&&path_entry(&path,dir)){complete_directory(dir,&c,position);position=2;}}
 else{char *slash=strrchr(token,'/');if(slash){size_t n=(size_t)(slash-token)+1;memcpy(dir,token,n);dir[n]=0;base=slash+1;}else{strcpy(dir,".");base=token;}c.prefix=base;complete_directory(dir,&c,0);
  if(c.count&&slash){size_t n=(size_t)(slash-token)+1;if(n+strlen(c.common)>=PATH_CAP){previous_cursor=-1;return 0;}memmove(c.common+n,c.common,strlen(c.common)+1);memcpy(c.common,token,n);}}
 if(c.shown)term_puts("\n");
 if(c.stop==2){previous_cursor=-1;return -1;}if(!c.count){previous_cursor=-1;return 0;}if(c.show)return c.count;
 /* Normalize mixed quoting to safe unquoted escapes. If the cursor is inside
    a quote, retain that quote so the unchanged suffix remains meaningful. */
 j=0;if(q)encoded[j++]=q==1?'\'':'"';
 for(i=0;c.common[i];i++){unsigned char ch=c.common[i];const char *escape=q==2?"\\\"$`":q==1?"":" \t\\'\"$`><&;|()*?[]{}";
  if(j+7>=LINE_CAP){previous_cursor=-1;return 0;}
  if(q==1&&ch=='\''){encoded[j++]='\'';encoded[j++]='\\';encoded[j++]='\'';encoded[j++]='\'';}else{if(strchr(escape,ch))encoded[j++]='\\';encoded[j++]=ch;}}
 int tail=*cursor;
 if(c.count==1&&j&&encoded[j-1]!='/'){
  if(q){encoded[j++]=q==1?'\'':'"';if(line[tail]==encoded[j-1])tail++;}encoded[j++]=' ';
 }
 encoded[j]=0;if(start+j+(int)strlen(line+tail)>=LINE_CAP){previous_cursor=-1;return 0;}
 memmove(line+start+j,line+tail,strlen(line+tail)+1);memcpy(line+start,encoded,j);*cursor=start+j;strcpy(previous,line);previous_cursor=*cursor;return c.count;
}
