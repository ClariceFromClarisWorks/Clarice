from pathlib import Path
import json,hashlib,struct,subprocess
r=Path.cwd();m=r.parent/'Clarice-Main-SelfUpdate-Merge';ns={};exec((r/'tests/terminal-phase2/size.py').read_text().split('\nresult={};objects={}')[0],ns)
old=json.loads((m/'work/release/sealed.json').read_text());new=json.loads((r/'work/release/sealed.json').read_text());assert new['build']==2026111986
b0,f0,v0=ns['resources'](m/'work/build/Clarice.bin');b1,f1,v1=ns['resources'](r/'work/build/Clarice.bin')
assert v0['SIZE:-1']==v1['SIZE:-1']
assert v0['CODE:1'].count(struct.pack('>I',2026111985))==1
assert v0['CODE:1'].replace(struct.pack('>I',2026111985),struct.pack('>I',2026111986))==v1['CODE:1']
a={x['name']:x['sha256'] for x in old['commands']};b={x['name']:x['sha256'] for x in new['commands']}
changed=[name for name in a if a[name]!=b[name]];assert changed==['wc','tr','telnet'],changed
assert b['telnet']=='ab3866ae7bd9bc4e9157f69efe99a257b90f17481556650661de079c4d57afca'
server=r/'work/remote-sessions/telnetd.clx'
assert hashlib.sha256(server.read_bytes()).hexdigest()=='49eee5469b5581524ad446dc84aecbeabf1c2b7cea09de3078aea775fff7b288'
report={'build':2026111986,'baseline':'f86fdb4d03364295d846f61491e29d86dafaeddd','product':'137a1ff','seal_identity':new['identity'],'core':new['core'],'core_resource_bytes':len(f1),'CODE1_bytes':len(v1['CODE:1']),'BSS_bytes':41464,'partition_bytes':786432,'core_CODE_equal_to_1985_except_build_stamp':True,'core_size_delta':len(b1)-len(b0),'changed_managed_payloads_since_1985':changed,'managed_commands':50,'telnetd':{'bytes':server.stat().st_size,'sha256':hashlib.sha256(server.read_bytes()).hexdigest()},'runtime_abi_unchanged':True,'wc_tr_note':'Cleanly rebuilt current help formatter; upstream applet objects and entry execution code unchanged; wc -272B, tr -224B versus retained1985 binaries.'}
(r/'outputs/development-1986/identities.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
