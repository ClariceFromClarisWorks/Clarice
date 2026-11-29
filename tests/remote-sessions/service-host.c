#include "../../src/commands/remote/telnetd.c"
#include <assert.h>
static int cancel_auth,fail_listen,fail_register,release_fail,startup_pauses;static unsigned allocations,execs,session_opens,indicator_ons;static int fail_memory;static int alive,abort_delay,hang_send;static TCPiopb *pending_open,*pending_send;
static char incoming[2048],wire[262144];static unsigned in_count,wire_count;static unsigned long ticks=1;
Ptr NewPtrSys(unsigned long n){if(fail_memory)return NULL;Ptr p=malloc(n);if(p)allocations++;return p;}
Ptr NewPtrSysClear(unsigned long n){Ptr p=NewPtrSys(n);if(p)memset(p,0,n);return p;}
void DisposePtr(Ptr p){assert(p);assert(p!=(Ptr)driver||!alive);allocations--;free(p);}
void *cli_alloc(unsigned long n){return NewPtrSys(n);}void cli_free(void *p){DisposePtr(p);}
short MemError(void){return -108;}unsigned long TickCount(void){return ticks++;}
short OpenDriver(ConstStringPtr p,short *r){(void)p;*r=-1;return 0;}
short PBControlSync(ParmBlkPtr p0){TCPiopb *p=p0;switch(p->csCode){
case TCPCreate:assert(!alive);alive=1;p->tcpStream=(Ptr)1;break;
case TCPAbort:if(abort_delay)return 0;if(pending_open){pending_open->ioResult=-1;pending_open=0;}if(pending_send){pending_send->ioResult=-1;pending_send=0;}break;
case TCPRelease:assert(!pending_open&&!pending_send);if(release_fail){release_fail--;return -36;}alive=0;in_count=0;break;
case TCPStatus:p->csParam.status.amtUnreadData=in_count;p->csParam.status.connectionState=8;break;
case TCPRcv:{unsigned n=p->csParam.receive.rcvBuffLen;if(n>in_count)n=in_count;memcpy(p->csParam.receive.rcvBuff,incoming,n);memmove(incoming,incoming+n,in_count-n);in_count-=n;p->csParam.receive.rcvBuffLen=n;break;}
default:break;}return 0;}
short PBControlAsync(ParmBlkPtr p0){TCPiopb *p=p0;p->ioResult=1;if(p->csCode==TCPPassiveOpen){if(fail_listen){p->ioResult=-36;return -36;}assert(!p->csParam.open.remoteHost&&!p->csParam.open.remotePort);pending_open=p;}else if(p->csCode==TCPClose){p->ioResult=0;}else if(p->csCode==TCPSend){assert(!pending_send);pending_send=p;if(!hang_send){assert(wire_count+driver->wds.length<=sizeof wire);memcpy(wire+wire_count,driver->send,driver->wds.length);wire_count+=driver->wds.length;p->ioResult=0;pending_send=0;}}return 0;}
long cli_write(int fd,const void *p,unsigned long n){(void)fd;(void)p;return n;}
int cli_service_register_slot(int slot,const ClariceService *p){assert(slot==0);assert(p->poll==poll_service&&p->stop==stop);return fail_register;}
int cli_service_register_status_slot(int slot,const ClariceService *s,int (*status)(void)){assert(status==listener_status);return cli_service_register_slot(slot,s);}
void *cli_session_open(const ClariceSessionIO *p){assert(p->read&&p->write&&p->cancelled);session_opens++;return (void*)1;}
int cli_session_close(void *p){assert(p==(void*)1);return 0;}
void cli_session_prompt(void *p,char *out,unsigned long cap){(void)p;snprintf(out,cap,"/ > ");}
int cli_session_run(void *p,const char *cmd){assert(p==(void*)1);assert(!strcmp(cmd,"echo good"));execs++;return 0;}
int app_yield(void){pump();return cancel_auth;}
int cli_pause_ticks(unsigned long n){assert(n==1);startup_pauses++;ticks++;if(abort_delay)abort_delay--;assert(driver&&alive&&allocations);return cancel_auth;}
static void feed_bytes(const char *p,unsigned n){in_count=n;assert(in_count<sizeof incoming);memcpy(incoming,p,in_count);while(in_count||received_count||used)pump();}
static void feed(const char *p){feed_bytes(p,strlen(p));}
/* Configuration native boundary: independently exercised in Snow. */
static char config_fixture[256],saved_config[256];static int save_config,settings_mode;
int cli_file_open(const char *p,const char *m){(void)p;(void)m;return config_fixture[0]?1:-1;}
long cli_file_read(int f,void *p,unsigned long n){(void)f;size_t size=strlen(config_fixture);if(size>n)size=n;memcpy(p,config_fixture,size);return size;}
long cli_file_write(int f,const void *p,unsigned long n){(void)f;if(save_config){assert(n<sizeof saved_config);memcpy(saved_config,p,n);saved_config[n]=0;}return n;}
int cli_file_close(int f){(void)f;return 0;}
void *cli_replace_begin(const char *p,char *q,unsigned long n){(void)p;if(save_config){snprintf(q,n,"/tmp/auth-test");return (void*)1;}return 0;}
int cli_replace_commit(void *p){(void)p;return save_config?0:-1;}
void cli_replace_abort(void *p){(void)p;}
unsigned long cli_mac_time(void){return 1;}
int cli_service_stop_slot(int slot){assert(slot==0);if(settings_mode){assert(!driver);return 0;}return stop();}
int cli_service_enabled_slot(int slot){assert(slot==0);return driver!=0;}
int app_remote_settings(ClariceRemoteSettings *p){if(!settings_mode)return 0;p->enabled=0;if(settings_mode==2)strcpy(p->password,"password");return 1;}
void app_remote_indicator(int slot,int on){(void)slot;if(on)indicator_ons++;}
int app_serial_remote_settings(ClariceRemoteSettings *p){(void)p;return 0;}
int cli_session_set_wire(void *s,ClariceSessionWire w){assert(s==(void*)1&&w==session_wire);return 0;}
/* Native completion returns the actual remote address, not the listen wildcard. */
static void complete_open(unsigned long address){assert(pending_open);pending_open->csParam.open.remoteHost=address;pending_open->ioResult=0;pending_open=0;poll_service(0);}
int main(void){char *av[]={"telnetd","--no-password","--peer","10.0.0.1",0};
 /* Failure before service registration must retain the image until detached. */
 fail_listen=1;release_fail=3;assert(clarice_main(4,av)==1&&!driver&&!alive&&!allocations&&startup_pauses>=18);fail_listen=0;
 fail_register=1;release_fail=3;abort_delay=3;startup_pauses=0;cancel_auth=1;
 assert(clarice_main(4,av)==1&&!driver&&!alive&&!allocations&&!pending_open&&startup_pauses>=24);
 fail_register=cancel_auth=0;
 fail_memory=1;assert(clarice_main(4,av)==1&&!allocations&&!alive);fail_memory=0;
 assert(!clarice_main(4,av));assert(alive&&pending_open);
 /* Reject before negotiation, password handling, session creation or indicator.
    Repeated rejection must release the stream and rearm without leaking. */
 for(unsigned i=0;i<12;i++){
  protected_login=i&1;
  complete_open(i==11?0:peer+1);
  assert(alive&&pending_open&&!connected&&!session&&!engine);
  assert(allocations==1&&!wire_count&&!used&&!ready_used&&!auth_pending);
  assert(!session_opens&&!indicator_ons&&!execs);
 }
 protected_login=0;complete_open(peer);assert(session&&engine&&session_opens==1&&indicator_ons==1);
 feed("\377\375\001");pump();unsigned before=wire_count;feed("x");pump();assert(wire_count>before);feed("\025");pump();
 feed("\377\376\001");pump();before=wire_count;feed("x");pump();assert(wire_count==before);feed("\025");
 /* Cursor edits must change the submitted bytes, with state reset on CR. */
 feed("\377\375\001");feed("echo AC\033[DB");assert(line_used==8&&line_cursor==7&&!memcmp(line,"echo ABC",8));
 feed("\033[C\010");assert(line_used==7&&line_cursor==7&&!memcmp(line,"echo AB",7));
 feed("\033[H\033[F\025");assert(!line_used&&!line_cursor);
 feed("echo bad\033[D\003");assert(!line_used&&!line_cursor&&!escape);
 feed("echo\tgood\033[D\033[C\025");assert(!line_used&&!line_cursor);
 feed("\033[123456789~");assert(!line_used&&!escape);

 /* A valid paste into a long line amplifies echo; hold a native send while
    the bounded receive batch waits, then release it without losing input. */
 char tail[701],paste[301];memset(tail,'t',700);tail[700]=0;memset(paste,'p',300);paste[300]=0;
 for(unsigned cycle=0;cycle<5;cycle++){
  feed(tail);feed("\033[H");hang_send=1;text("held");pump();assert(pending_send);
  memcpy(incoming,paste,300);in_count=300;pump();assert(!failed&&used<=QUEUE);
  unsigned held_at=received_at;for(unsigned k=0;k<8;k++)pump();assert(!failed&&received_at==held_at);
  pending_send->ioResult=0;pending_send=0;hang_send=0;
  while(in_count||received_count||used)pump();
  assert(!failed&&line_used==1000&&line_cursor==300&&!memcmp(line,paste,300)&&!memcmp(line+300,tail,700));
  feed("\010\033[C\033[D");assert(line_used==999&&line_cursor==299);
  feed("\025");assert(!line_used&&!line_cursor&&!failed);
 }
 /* Largest history replacement including bytes doubled by Telnet IAC. */
 memset(previous,255,LINE-1);previous[LINE-1]=0;feed(tail);feed("\033[A");
 assert(line_used==LINE-1&&line_cursor==LINE-1&&!failed);feed("\033[B");assert(!line_used&&!failed);previous[0]=0;
 puts("PASS bounded echo: five 1000-byte mid-line paste cycles, stalled sends, cursor/backspace, 1023-byte IAC history; no disconnect or lost bytes");
 feed("echo good\r\n");assert(!execs);poll_service(1);assert(execs==1);
 char longline[1500];memset(longline,'x',sizeof longline-1);longline[sizeof longline-1]=0;feed(longline);feed("\r");poll_service(1);assert(execs==1&&!ready_used);
 feed("echo good\r\n");poll_service(1);assert(execs==2);
 feed("echo good\r\necho good\r\n");poll_service(1);poll_service(1);assert(execs==4);
 /* read consumed a complete line, leaving a queued command. */
 feed("do-not-execute\r\necho good\r\n");char consumed[15];
 assert(read_session(0,consumed,15)==15);poll_service(1);assert(execs==5&&!ready_used);
 /* Eight-bit negotiation must not turn ordinary shell LF into stair-step text. */
 feed_bytes("\377\375\000",3);pump();assert(clarice_telnet_enabled(engine,TELNET_TELOPT_BINARY,1));
 before=used;terminal_text("a\nb",3);assert(used==before+4&&!memcmp(output+before,"a\r\nb",4));
 before=used;telnet_send(engine,"a\nb",3);assert(used==before+3&&!memcmp(output+before,"a\nb",3));
 /* Cancellation observed on the last output slice must reach the caller. */
 cancel_auth=1;assert(write_session(0,1,"x",1)==-1);cancel_auth=interrupted=0;
 /* Hold a native send, fill the software queue, then cancel the wait.
    Neither the text writer nor the binary writer may append another byte. */
 hang_send=1;text("hold");pump();assert(pending_send);
 used=QUEUE-511;memset(output,'x',used);cancel_auth=1;
 assert(write_session(0,1,"z",1)==-1&&used==QUEUE-511);
 interrupted=0;binary_input=cli_alloc(QUEUE);
 assert(session_wire(3,"z",1)==-1&&used==QUEUE-511);
 session_wire(4,0,0);cancel_auth=interrupted=0;
 hang_send=0;pending_send->ioResult=0;pending_send=0;pump();
 /* Logout must drain both the queue and pending native write before close. */
 before=wire_count;
 text("LOGOUT_LAST");closing=1;pump();pump();pump();assert(failed);
 assert(wire_count-before==sizeof("LOGOUT_LAST")-1);
 assert(!memcmp(wire+before,"LOGOUT_LAST",wire_count-before));
 poll_service(0);assert(pending_open);complete_open(peer);
 feed("bad\003");assert(!line_used&&!ready_used&&!interrupted);
 hang_send=1;text("pending");pump();assert(pending_send);abort_delay=1;assert(stop());assert(driver&&alive&&pending_send);abort_delay=0;assert(!stop());assert(!allocations&&!alive&&!pending_send);

 /* A registered listener can fail/retry; never call that state listening. */
 failed=used=closing=retry_tick=0;hang_send=0;assert(!clarice_main(4,av));assert(listener_status()==0);
 complete_open(peer);assert(listener_status()==1);failed=1;fail_listen=1;poll_service(0);
 assert(failed&&listener_status()==-36&&driver&&alive);unsigned long retry=retry_tick;
 poll_service(0);assert(retry_tick==retry);fail_listen=0;ticks=retry;poll_service(0);
 assert(!failed&&pending_open&&listener_status()==0&&!session);assert(!stop()&&!allocations&&!alive);
 puts("PASS listener: listening/connected/native-failure/retry/recovery; failed listener retries throttled to one second");
 /* Reconnection resets both command state and native buffer ownership. */
 failed=used=line_used=ready_used=ready_at=0;hang_send=0;assert(!clarice_main(4,av));complete_open(peer);failed=1;poll_service(0);assert(pending_open&&!session&&!engine);assert(!stop());assert(!allocations&&!alive);

 /* PBKDF2 known answer, no shell before auth, no echoed secret, pipelined
    pre-auth command discarded, rejection cooldown, cancellation and cleanup. */
 unsigned char result[32];auth_rounds=1000;memset(salt,0,sizeof salt);assert(!derive("password",result));
 char encoded[65];hex(encoded,result,32);
 assert(!strcmp(encoded,"7460518eb1741d7be7b2914828b97011abdb01f2e6e94ff954490a5c74be5554"));
 auth_rounds=AUTH_ROUNDS;assert(AUTH_ROUNDS==32);assert(!derive("password",result));hex(encoded,result,32);
 assert(!strcmp(encoded,"6707be99121454d1d42e7a1d6e3bc7405a4c8652c4b76a8b8c73821de954b48d"));
 cancel_auth=1;assert(derive("password",result)==-1);cancel_auth=0;assert(!derive("password",result));
 memcpy(verifier,result,32);protected_login=1;failed=closing=used=auth_retry=0;
 assert(!clarice_main(4,av));complete_open(peer);assert(!session);
 feed("wrong\r\necho good\r\n");assert(auth_pending&&!session&&!ready_used);poll_service(1);assert(closing&&!session);assert(auth_retry>ticks&&auth_retry-ticks>=299);assert(!stop());
 failed=closing=used=0;auth_pending=auth_length=auth_overflow=0;auth_retry=0;memcpy(verifier,result,32);
 assert(!clarice_main(4,av));complete_open(peer);assert(!session);
 feed("password\r\necho good\r\n");unsigned old_execs=execs;poll_service(1);assert(session&&!ready_used&&execs==old_execs);assert(!password[0]);
 feed("echo good\r\n");poll_service(1);assert(execs==old_execs+1);assert(!stop());assert(!allocations);

 ClariceRemoteSettings settings;char sh[33],vh[65];hex(sh,salt,16);hex(vh,result,32);
 snprintf(config_fixture,sizeof config_fixture,"CLARICE-TELNET-1 10.0.0.1 2323 1000 %s %s\n",sh,vh);assert(!config_load(&settings));assert(settings.port==2323&&!strcmp(settings.peer,"10.0.0.1"));
 assert(auth_rounds==1000);save_config=1;assert(!config_save(&settings));assert(strstr(saved_config," 2323 1000 "));assert(!strcmp(saved_config,config_fixture));
 settings_mode=1;assert(!configure());assert(strstr(saved_config," 2323 1000 "));assert(!strcmp(saved_config,config_fixture));
 settings_mode=2;assert(!configure());assert(auth_rounds==32&&strstr(saved_config," 2323 32 "));
 strcpy(config_fixture,saved_config);assert(!config_load(&settings)&&auth_rounds==32);assert(!derive("password",result));assert(!memcmp(result,verifier,32));
 settings_mode=0;save_config=0;
 for(unsigned i=0;i<4;i++){unsigned bad[]={0,1,31,1001};snprintf(config_fixture,sizeof config_fixture,"CLARICE-TELNET-1 10.0.0.1 2323 %u %s %s\n",bad[i],sh,vh);assert(config_load(&settings));}
 snprintf(config_fixture,sizeof config_fixture,"CLARICE-TELNET-1 10.0.0.1 2323 32 %s %s\n",sh,vh);assert(!config_load(&settings));
 puts("PASS private-LAN 32-round answer, legacy 1000-round load/save, password re-entry migration, unsupported costs rejected, 300-tick failure delay unchanged");
 strcat(config_fixture,"extra");assert(config_load(&settings));strcpy(config_fixture,"CLARICE-TELNET-1 10.0.0.1 2323 1000 broken");assert(config_load(&settings));config_fixture[0]=0;assert(config_load(&settings));
 puts("PASS wildcard listen: twelve unapproved-peer completions rejected before bytes/auth/session/indicator; stream rearmed, allowed peer accepted, no retained allocations");
 puts("PASS authentication: upstream PBKDF2 known answer; no pre-auth shell or pipelined execution; wrong/right password, wiped input, strict missing/malformed config; zero retained allocations");
 puts("PASS service: allocation failure, graceful logout drain, negotiated echo, idle dispatch, CRLF, overlong input rejection/recovery, interrupt, delayed abort retains buffers, reconnect and zero retained allocations");
}
