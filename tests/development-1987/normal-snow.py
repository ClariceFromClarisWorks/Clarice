"""Focused ordinary 68000 regression, private stopped clones; no hardware endpoint."""
from pathlib import Path
import subprocess as sp,runpy,json,sys,re,time,struct,hashlib
r=Path.cwd();label=sys.argv[1];assert label in ['baseline','candidate']
run=sys.argv[2] if len(sys.argv)>2 else label;assert re.fullmatch('[a-z0-9-]+',run)
d=r/'work/development-1987'/('snow-'+run);d.mkdir(parents=True,exist_ok=False)
out=r/'outputs/development-1987';main=r.parent/'Clarice-Main-SelfUpdate-Merge';old=r.parent/'Clarice-Everyday-Performance'
for name in ['system.hda','other.hda']:
 seed=old/'work/everyday/literals-matrix'/name
 state=sp.run(['lsof','-F','f',str(seed)],capture_output=True);assert state.returncode in [0,1] and not re.search(rb'^f[^\n]*[uw]$',state.stdout,re.M),'Stop seed writer'
 sp.run(['cp','-c',str(seed),str(d/name)],check=True)
core=r/'work/build/Clarice.bin' if label=='candidate' else r.parent/'Clarice-Dev-1986/work/build/Clarice.bin'
(d/'Core.bin').write_bytes(core.read_bytes());seal=json.loads((r/'work/release/sealed.json').read_text())
hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs'];image=runpy.run_path('tests/terminal-phase2/media.py')['IMAGE'];loc='/src/'+str(d.relative_to(r));base=':System Folder:Clarice Data:'
sp.run(['docker','run','--rm','--platform','linux/amd64','--network','none','-v',str(r)+':/src',image,'hformat','-l','Dev1987',loc+'/other.hda','1'],check=True,stdout=sp.DEVNULL)
cases=['equal-50','different-50','builtin-50','expand-50','external-5']
source=r.parent/'Clarice-Everyday-SE-Acceptance/tests/se-shell-acceptance/fixtures'
for name in cases:(d/name).write_bytes((source/name).read_bytes())
(d/'prefs').write_text('control=option\nfont=Monaco\nsize=9\ncolours=light\nscrollback=128\nwidth=500\nheight=296\nx=3\ny=41\nfill=0\n')
(d/'profile').write_text('sh /tmp/dev1987/job >/mnt/Dev1987/results 2>&1\n')
(d/'spin').write_text('while :; do x=alpha; : "$x"; done\n')
(d/'heap').write_bytes((r.parent/'Clarice-Userland-Production/work/userland-acceptance/heap.clx').read_bytes())
(d/'flush').write_bytes((old/'work/everyday/flush.clx').read_bytes())
script='echo INTEGRATION-BEGIN\nremote status\n/tmp/dev1987/heap\n'
script+='for name in '+' '.join(c['name'] for c in seal['commands'])+'; do appinstall check /bin/$name; echo CHECK-$name:$?; done\n'
script+='''x=alpha; x=bravo; test "$x" = bravo; echo EQUAL:$?
x=a; x=longvalue; x=z; test "$x" = z; echo LENGTH:$?
x=""; test -z "$x"; echo EMPTY:$?
x="a b"; x="$x"; test "$x" = "a b"; echo QUOTE:$?
x=outer; sh -c 'x=child'; test "$x" = outer; echo SCOPE:$?
printf 'aa12zz\\n' | sed 's/[0-9][0-9]*/X/' >/tmp/dev1987/regex
printf 'a a\\n' | sed 's/a/b/g' >/tmp/dev1987/literal
printf 'c\\na\\nb\\n' | sort | tr a-z A-Z >/tmp/dev1987/pipeline
printf 'live\\n' >/tmp/dev1987/before
mv /tmp/dev1987/before /tmp/dev1987/after
cat /tmp/dev1987/a* >/tmp/dev1987/live
cp -p /tmp/dev1987/fork-source /tmp/dev1987/fork-copy; echo FORKS:$?
'''
script+='for trial in 1 2 3; do\n for name in '+' '.join(cases)+'; do\n echo CASE-$trial-$name\n time sh /tmp/dev1987/$name >/dev/null\n echo RC:$?\n done\n /tmp/dev1987/heap\n status runtime\ndone\n'
script+='''sh -c 'x=x; for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24; do x="$x$x"; done' >/dev/null
echo PRESSURE:$?
echo recovered
/tmp/dev1987/heap
scrollbench native
echo PIXEL-NATIVE:$?
scrollbench cached
echo PIXEL-CACHED:$?
/tmp/dev1987/flush
echo INTEGRATION-END
'''
(d/'job').write_text(script)
steps=[f'hcopy -m {loc}/Core.bin :Clarice','hmkdir "'+base+'tmp:dev1987"']
steps += [f'hcopy -r /src/work/build/{c["image"]}.clx "{base}bin:{c["name"]}"' for c in seal['commands']]
steps += [f'hcopy -r {loc}/{name} "{base}tmp:dev1987:{name}"' for name in cases+['spin','heap','flush','job']]
steps += [f'hcopy -r {loc}/profile "{base}etc:profile"',f'hcopy -r {loc}/prefs "{base}etc:clarice:clarice.conf"',f'hcopy -m {loc}/Core.bin "{base}tmp:dev1987:fork-source"']
hfs(d/'system.hda',steps)
rom='/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM'
g=sp.Popen([str(main/'work/managed-1983/net'),rom,str(d/'system.hda'),str(d/'other.hda')],stdin=sp.PIPE,stdout=sp.PIPE,text=True,stderr=(d/'snow.log').open('w'))
def send(s):
 g.stdin.write(s+'\n');g.stdin.flush();answer=g.stdout.readline().strip();assert answer=='ok' or s=='quit',(s,answer)
codes=dict(zip('abcdefghijklmnopqrstuvwxyz',[0,11,8,2,14,3,5,4,34,38,40,37,46,45,31,35,12,15,1,17,32,9,13,7,16,6]));codes.update(dict(zip('0123456789',[29,18,19,20,21,23,22,26,28,25])));codes.update({' ':49,'/':44,'-':27,'\n':36})
def line(s):
 s=s.replace('/mnt/Dev1987/','/mnt/dev1987/')
 send('speed video')
 for c in s+'\n':
  if c in '$?>':send('down 56');send('key '+str({'$':21,'?':44,'>':47}[c]));send('up 56')
  else:send('key '+str(codes[c]))
 send('speed fast')
try:
 time.sleep(12);send('speed video');send('click 365 107 2');send('speed fast');start=time.monotonic()
 while b'\nINTEGRATION-END\n' not in (d/'other.hda').read_bytes():
  if g.poll()!=None or time.monotonic()-start>600:raise RuntimeError('normal Snow completion timeout')
  time.sleep(1)
 for i,(modifier,key) in enumerate([(58,8),(55,47)]):
  line('sh /tmp/dev1987/spin');time.sleep(2);send('speed video');send('down '+str(modifier));send('key '+str(key));send('up '+str(modifier));send('speed fast');time.sleep(2)
  line(f'echo $? >/mnt/Dev1987/cancel{i}');line(f'echo recovered >/mnt/Dev1987/recover{i}');line(f'status runtime >/mnt/Dev1987/runtime{i}')
 time.sleep(2);line('/tmp/dev1987/flush');time.sleep(2);send('speed video');send('frame '+str(d/'final.ppm'));send('down 55');send('key 12');send('up 55');time.sleep(2)
finally:
 if g.poll()==None:send('quit');g.wait(timeout=10)
hfs(d/'other.hda',[f'hcopy -r :{name} {loc}/{name}' for name in ['results','cancel0','cancel1','recover0','recover1','runtime0','runtime1']])
hfs(d/'system.hda',[f'hcopy -r "{base}tmp:dev1987:{name}" {loc}/{name}' for name in ['literal','regex','pipeline','live']]+[f'hcopy -r "{base}tmp:{name}-scroll-report.txt" {loc}/{name}-pixels' for name in ['native','cached']]+[f'hcopy -m "{base}tmp:dev1987:fork-{name}" {loc}/fork-{name}.bin' for name in ['source','copy']]+[f'hcopy -r "{base}etc:clarice:clarice.conf" {loc}/saved-prefs'])
sp.run([sys.executable,'tests/development-1987/verify-snow.py',label,run],check=True)
