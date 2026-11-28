"""Guest-tick cancellation, layout control and normal local interrupt keys."""
from pathlib import Path
import hashlib,json,os,re,runpy,shutil,subprocess,sys,time,uuid

root=Path.cwd()
base=Path(os.environ.get('BASE', root.parent/'Clarice-Main-SelfUpdate-Merge'))
pins=json.loads(Path('outputs/terminal-layout-share/provenance.json').read_text())['environment']
label='sedkey-'+uuid.uuid4().hex[:6]
d=root/'work/terminal-phase2'/label
d.mkdir()
out=root/'outputs/sed-literal'
tmp=':System Folder:Clarice Data:tmp:'
loc='/src/'+str(d.relative_to(root))
hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs']
subprocess.run(['cp','-c',pins['event_seed']['path'],d/'system.hda'],check=True)
seed=base/'work/terminal-phase2/combined-1981-utilities'
shutil.copyfile(seed/'other.hda',d/'other.hda')
shutil.copyfile(seed/'heap-probe',d/'heap')
for n,p in [('core.bin','core.bin'),('old','original'),('pad','padded'),('lat','latency')]:
    shutil.copyfile(root/'work/sed-qual'/p,d/n)
shutil.copyfile(root/'work/build/sed.clx',d/'new')
(d/'bulk').write_bytes(b'alpha 12 beta 3\n'*16384)
(d/'long').write_bytes((b'a'*8190+b'az\n')*32)
(d/'sample').write_bytes(b'alpha 12 beta 3\n'*512)
(d/'grep-input').write_bytes(b'alpha\nBeta\nalphabet\n123\nword word\nlast\n')
shutil.copyfile('tests/ports/sed-guest.sh',d/'original-suite')
script=['prefs control option','/tmp/heap']
for v in ('old','pad','new'):
    script+= [f'echo layout {v}',f"""/tmp/{v} 's/\\(alpha\\) 12/\\1 34/' /tmp/sample >/dev/null""",'status runtime']
for shape in ('long','bulk'):
    for delay in (1,4,8):
        for v in ('old','new'):
            expr = "s/az/Q/" if shape=="long" else "s/alpha/Q/g"
            cmd=f"/tmp/{v} '{expr}' /tmp/{shape}"
            script += [f'echo trial {shape} {delay} {v}',f'/tmp/lat "{cmd}" {delay}', 'echo probe=$?']
script += ['PATH=/tmp/qualbin:/bin sh /tmp/original-suite','/tmp/heap',f"echo DONE '{label}'",'/tmp/heap --flush']
(d/'suite').write_text('\n'.join(script)+'\n')
(d/'profile').write_text('sh /tmp/suite >/tmp/diag 2>&1\n')
(d/'qo').write_text("/tmp/old 's/a/Q/g' /tmp/long >/dev/null\n")
(d/'qn').write_text("/tmp/new 's/a/Q/g' /tmp/long >/dev/null\n")
(d/'bo').write_text("/tmp/old 's/a/Q/g' /tmp/bulk >/dev/null\n")
(d/'bn').write_text("/tmp/new 's/a/Q/g' /tmp/bulk >/dev/null\n")
names='old pad new heap lat bulk long sample grep-input original-suite suite qo qn bo bn'.split()
hfs(d/'system.hda',[f'hcopy -m {loc}/core.bin :Clarice',f'hmkdir "{tmp}qualbin"',f'hcopy -r {loc}/new "{tmp}qualbin:sed"']+[f'hcopy -r {loc}/{n} "{tmp}{n}"' for n in names]+[f'hcopy -r {loc}/profile ":System Folder:Clarice Data:etc:profile"'])
os.environ['P2_SNOW_CONTROLS']=pins['P2_SNOW_CONTROLS']['path']
sys.argv=['events',label]; c=runpy.run_path('tests/terminal-phase2/events.py')
send,chord,g=[c[x] for x in ('send','chord','g')]
codes={'s':1,'h':4,'t':17,'m':46,'p':35,'/':44,' ':49,'k':40,'q':12,'o':31,'n':45,'b':11,'e':14,'c':8,'y':16,'\n':36}
def type_line(line):
    for key in line:
        if key=='$': chord(56,21)
        elif key=='?': chord(56,44)
        elif key=='>': chord(56,47)
        else: send('key '+str(codes[key]))
def frame():
    send('frame '+str(d/'frame.ppm'))
    pixels=(d/'frame.ppm').read_bytes().split(b'\n',3)[3]
    return b''.join(pixels[(512*y+4)*3:(512*y+420)*3:3] for y in range(42,301))
keys=[]
try:
    time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast')
    limit=time.monotonic()+500
    while f'DONE {label}\n'.encode() not in (d/'system.hda').read_bytes():
        assert time.monotonic()<limit and g.poll() is None
        time.sleep(.5)
    time.sleep(1)
    send('speed video')
    for cmd,modifier,key in [('qo',58,8),('qn',58,8),('bo',55,47),('bn',55,47)]:
        type_line('sh /tmp/'+cmd+'\n')
        time.sleep(4)
        running=frame()
        shutil.copyfile(d/'frame.ppm',d/(cmd+'-running.ppm'))
        send('down '+str(modifier))
        start=time.monotonic()
        send('key '+str(key));send('up '+str(modifier))
        snaps=[]
        for _ in range(12):
            img=frame()
            snaps.append((round((time.monotonic()-start)*1000),img))
        time.sleep(1)
        final=frame()
        shutil.copyfile(d/'frame.ppm',d/(cmd+'-after.ppm'))
        stable=snaps[-1][1]
        mask=[i for i,(a,b,z) in enumerate(zip(running,final,stable)) if a!=b and b==z]
        matched=[ms for ms,img in snaps if mask and sum(img[i]==final[i] for i in mask)>=len(mask)*.99]
        keys.append(dict(command=cmd,key='Ctrl+C (Plus Option mapping)' if modifier==58 else 'Command-period',changed_pixels=len(mask),first_matching_frame_ms=min(matched) if matched else None))
        send('key 51')
        type_line('echo $? >/tmp/key'+cmd+'\n')
        time.sleep(1)
        frame()
        shutil.copyfile(d/'frame.ppm',d/(cmd+'-saved.ppm'))
    chord(55,12);time.sleep(2)
finally:
    if g.poll() is None:send('quit');g.wait(timeout=8)
(out/'keyboard.json').write_text(json.dumps(keys,indent=2)+'\n')
for n in ('diag','keyqo','keyqn','keybo','keybn'):
    hfs(d/'system.hda',[f'hcopy -r "{tmp}{n}" {loc}/{n}'])
    shutil.copyfile(d/n,out/(n+'.txt'))
print(keys)
diag=(d/'diag').read_text()
assert diag.count('probe=0\n')==12 and diag.count('rc=130 armed=1')==12
for line in ('SED-END','substitution:0','pipeline:0','write:0','invalid:1'):
    assert line+'\n' in diag,line
for trial in keys:
    assert (d/('key'+trial['command'])).read_bytes()==b'130\n',trial
