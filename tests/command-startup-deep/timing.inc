enum {CP_SHELL,CP_PARSE,CP_PATH,CP_OPEN,CP_HEADER,CP_RECORD,CP_PREPARE,CP_READ,CP_VERIFY,CP_IMPORT,CP_RELOC,CP_RUNTIME,CP_UTILITY,CP_PORT_CLEAN,CP_UNLOAD,CP_OUTPUT,CP_PAINT,CP_EVENTS,CP_CONTEXT,CP_COUNT};
static unsigned long cp_stage_ticks[CP_COUNT],cp_native[CP_COUNT],cp_alloc_ticks[CP_COUNT],cp_calls[16],cp_stamp,cp_frame;
static unsigned long cp_new_count,cp_dispose_count,cp_malloc_count,cp_free_count;
static int cp_stage;
static __attribute__((unused)) void cp_begin(void){cp_first=cp_frame=0;memset(cp_stage_ticks,0,sizeof cp_stage_ticks);memset(cp_native,0,sizeof cp_native);memset(cp_alloc_ticks,0,sizeof cp_alloc_ticks);memset(cp_calls,0,sizeof cp_calls);cp_new_count=cp_dispose_count=cp_malloc_count=cp_free_count=0;cp_stage=CP_SHELL;cp_start=cp_stamp=TickCount();cp_active=1;}
static __attribute__((unused)) void cp_report_time(int);
static int cp_switch(int next){int old=cp_stage;unsigned long now=TickCount();if(cp_active)cp_stage_ticks[old]+=now-cp_stamp;cp_stamp=now;cp_stage=next;return old;}
void shell_startup_paint(int begin){static int saved;if(begin)saved=cp_switch(CP_PAINT);else{if(cp_active&&cp_first&&!cp_frame)cp_frame=TickCount()-cp_start+1;cp_switch(saved);}}
static pascal OSErr cp_HOpen(short v,long d,ConstStr255Param n,SignedByte m,short *ref){unsigned long t=TickCount();OSErr rc=HOpen(v,d,n,m,ref);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[0]++;}return rc;}
static pascal OSErr cp_FSRead(short r,long *n,void *b){unsigned long t=TickCount();OSErr rc=FSRead(r,n,b);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[1]++;}return rc;}
static pascal OSErr cp_FSClose(short r){unsigned long t=TickCount();OSErr rc=FSClose(r);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[2]++;}return rc;}
static pascal OSErr cp_GetEOF(short r,long *n){unsigned long t=TickCount();OSErr rc=GetEOF(r,n);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[3]++;}return rc;}
static pascal OSErr cp_PBGetCatInfoSync(CInfoPBPtr p){unsigned long t=TickCount();OSErr rc=PBGetCatInfoSync(p);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[4]++;}return rc;}
static pascal OSErr cp_PBHGetVInfoSync(HParmBlkPtr p){unsigned long t=TickCount();OSErr rc=PBHGetVInfoSync(p);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[5]++;}return rc;}
static pascal OSErr cp_PBGetFCBInfoSync(FCBPBPtr p){unsigned long t=TickCount();OSErr rc=PBGetFCBInfoSync(p);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[6]++;}return rc;}
static pascal OSErr cp_FSWrite(short r,long *n,const void *b){unsigned long t=TickCount();OSErr rc=FSWrite(r,n,b);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[7]++;}return rc;}
static pascal OSErr cp_FlushVol(ConstStr255Param n,short v){unsigned long t=TickCount();OSErr rc=FlushVol(n,v);if(cp_active){cp_native[cp_stage]+=TickCount()-t;cp_calls[8]++;}return rc;}
static pascal OSErr cp_HCreate(short v,long d,ConstStr255Param n,OSType c,OSType t){unsigned long t0=TickCount();OSErr rc=HCreate(v,d,n,c,t);if(cp_active){cp_native[cp_stage]+=TickCount()-t0;cp_calls[9]++;}return rc;}
static pascal OSErr cp_HDelete(short v,long d,ConstStr255Param n){unsigned long t0=TickCount();OSErr rc=HDelete(v,d,n);if(cp_active){cp_native[cp_stage]+=TickCount()-t0;cp_calls[10]++;}return rc;}
static pascal OSErr cp_SetFPos(short r,short m,long n){unsigned long t0=TickCount();OSErr rc=SetFPos(r,m,n);if(cp_active){cp_native[cp_stage]+=TickCount()-t0;cp_calls[11]++;}return rc;}
static pascal OSErr cp_SetEOF(short r,long n){unsigned long t0=TickCount();OSErr rc=SetEOF(r,n);if(cp_active){cp_native[cp_stage]+=TickCount()-t0;cp_calls[12]++;}return rc;}
static Ptr cp_NewPtr(Size n){unsigned long t=TickCount();Ptr rc=NewPtr(n);if(cp_active){cp_alloc_ticks[cp_stage]+=TickCount()-t;cp_new_count++;}return rc;}
static void cp_DisposePtr(Ptr p){unsigned long t=TickCount();DisposePtr(p);if(cp_active){cp_alloc_ticks[cp_stage]+=TickCount()-t;cp_dispose_count++;}}
static void * cp_malloc(size_t n){unsigned long t=TickCount();void * rc=malloc(n);if(cp_active){cp_alloc_ticks[cp_stage]+=TickCount()-t;cp_malloc_count++;}return rc;}
static void * cp_calloc(size_t n,size_t z){unsigned long t=TickCount();void * rc=calloc(n,z);if(cp_active){cp_alloc_ticks[cp_stage]+=TickCount()-t;cp_malloc_count++;}return rc;}
static void cp_free(void *p){unsigned long t=TickCount();free(p);if(cp_active){cp_alloc_ticks[cp_stage]+=TickCount()-t;cp_free_count++;}}
static int cp_yield(void){int old=cp_switch(CP_EVENTS);int rc=app_yield();cp_switch(old);return rc;}
#define HOpen cp_HOpen
#define FSRead cp_FSRead
#define FSClose cp_FSClose
#define GetEOF cp_GetEOF
#define PBGetCatInfoSync cp_PBGetCatInfoSync
#define PBHGetVInfoSync cp_PBHGetVInfoSync
#define PBGetFCBInfoSync cp_PBGetFCBInfoSync
#define FSWrite cp_FSWrite
#define FlushVol cp_FlushVol
#define NewPtr cp_NewPtr
#define DisposePtr cp_DisposePtr
#define malloc cp_malloc
#define calloc cp_calloc
#define free cp_free
#define app_yield cp_yield
#define HCreate cp_HCreate
#define HDelete cp_HDelete
#define SetFPos cp_SetFPos
#define SetEOF cp_SetEOF
