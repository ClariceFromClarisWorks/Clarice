/* Disposable guest measurement only; never a managed utility. */
#include <Memory.h>
#include <Files.h>
#include <stdio.h>
#include <string.h>
extern void say(const char *);
int clarice_main(int argc,char **argv){
 if(argc==2&&!strcmp(argv[1],"--flush"))return FlushVol(0,0)!=0;
 THz app=GetZone();long free=FreeMem(),largest=MaxBlock();
 SetZone(*(THz volatile *)0x02a6);long system=FreeMem(),system_largest=MaxBlock();SetZone(app);
 char line[180];snprintf(line,sizeof line,"HEAP application=%ld largest=%ld system=%ld system-largest=%ld\n",free,largest,system,system_largest);say(line);return 0;
}
