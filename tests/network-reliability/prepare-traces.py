"""Generate timing-only copies; baseline and candidate require separate empty directories."""
import sys
from pathlib import Path

output = Path(sys.argv[1])
output.mkdir(exist_ok=False, parents=True)
remote = Path('src/commands/remote')

def insert_once(source, original, replacement):
    if source.count(original) != 1:
        raise ValueError('unexpected source at ' + original)
    return source.replace(original, replacement)


source = (remote / 'telnetd.c').read_text()
source = insert_once(source, '#include "auth.inc"', 'static unsigned long stage[12],yc,yt;static int report,mark;\n#include "auth.inc"')
source = insert_once(source, 'connected=1;app_remote_indicator','memset(stage,0,sizeof stage);yc=yt=report=mark=0;stage[0]=TickCount();connected=1;app_remote_indicator')
source = insert_once(source, 'text("Password: ");','stage[1]=TickCount();text("Password: ");')
source = insert_once(source, 'switch(e->type){','if(!session&&(e->type==TELNET_EV_DO||e->type==TELNET_EV_WILL))stage[2]=TickCount();\n switch(e->type){')
source = insert_once(source, 'if(auth_pending)return;', 'if(auth_pending)return;if(!stage[3])stage[3]=TickCount();')
source = insert_once(source, 'password[auth_length]=0;auth_pending=1;', 'stage[4]=TickCount();password[auth_length]=0;auth_pending=1;')
source = insert_once(source, 'unsigned char result[32];int e=derive(password,result);','stage[5]=TickCount();unsigned char result[32];int e=derive(password,result);stage[6]=TickCount();')
source = insert_once(source, 'cli_session_set_wire(session,session_wire);text("\\n");prompt();','cli_session_set_wire(session,session_wire);stage[7]=TickCount();report=1;text("\\n");prompt();')
source = insert_once(source, 'terminal_text(p,strlen(p));prompt_pending=0;', 'terminal_text(p,strlen(p));if(report&&!stage[8]){stage[8]=TickCount();mark=1;}prompt_pending=0;')
source = insert_once(source, 'send_pending=1;send_tick=TickCount();','send_pending=1;send_tick=TickCount();if(mark==1){stage[9]=send_tick;mark=2;}')
source = insert_once(source, 'send_pending=0;if(driver->sending.ioResult)','send_pending=0;if(mark==2){stage[10]=TickCount();mark=0;}if(driver->sending.ioResult)')
source = insert_once(source, 'strcpy(previous,command);','if(report){char b[80];text("PROFILE ");for(int i=0;i<=10;i++){snprintf(b,sizeof b,"%lu ",stage[i]);text(b);}snprintf(b,sizeof b,"%lu %lu\\n",yc,yt);text(b);report=0;}\n  strcpy(previous,command);')
(output / 'login.c').write_text(source)

source = insert_once((remote / 'auth.inc').read_text(), 'if(app_yield())auth_cancel=1;', 'unsigned long t=TickCount();yc++;if(app_yield())auth_cancel=1;yt+=TickCount()-t;')
(output / 'auth.inc').write_text(source)

source = Path('src/commands/vendor/mactcp/nettcp.c').read_text()
source = insert_once(source, 'err = PBControlSync((ParmBlkPtr)&pb);\n\tif (err != noErr)\n\t\treturn err;\n\t/* Drain','err = PBControlSync((ParmBlkPtr)&pb);\n if(err || (!pb.csParam.status.amtUnreadData && pb.csParam.status.connectionState!=8)){char b[92];int n=snprintf(b,sizeof b,"TCPStatus err=%d state=%u unread=%lu\\n",err,pb.csParam.status.connectionState,(unsigned long)pb.csParam.status.amtUnreadData);cli_write(2,b,n);}\n\tif (err != noErr)\n\t\treturn err;\n\t/* Drain')
(output / 'nettcp.c').write_text('#include <stdio.h>\n' + source)
