from pathlib import Path
import sys,subprocess,struct,runpy,time,os
r=Path.cwd();m=r.parent/'Clarice-Main-SelfUpdate-Merge';name=sys.argv[1];build=sys.argv[2];w=r/'work';d=w/name;d.mkdir();out=r/'outputs/performance-rollup-1984';media=runpy.run_path('tests/terminal-phase2/media.py');hfs=media['hfs'];loc='/src/work/'+name+'/'
def clone(source,dest):subprocess.run(['cp','-c',source,dest],check=True)
clone(m/'work/managed-1983/base.hda',d/'system.hda')
clone(m/'work/managed-1983/newB.hda',d/'other.hda')
subprocess.run(['docker','run','--rm','--platform','linux/amd64','--network','none','-v',str(r)+':/src',media['IMAGE'],'hformat','-l','Macintosh SE',loc+'other.hda','1'],check=True)
(d/'verify').write_bytes((r/'tests/performance-rollup-1984/verify').read_bytes())
hfs(d/'other.hda',['hmkdir ":SE Startup AB"',f'hcopy -r {loc}verify ":SE Startup AB:verify"'])
(d/'co8').write_bytes(b'alpha 12 beta 3\n'*512);(d/'co64').write_bytes((d/'co8').read_bytes()*8)
(d/'cowrites').write_text("echo begin >/tmp/cofile\n"+"echo alpha >>/tmp/cofile\n"*100)
(d/'sed').write_bytes((m/'work/build/sed.clx').read_bytes());(d/'empty').write_text('')
(d/'keycase').write_text('sh "/mnt/Macintosh SE/SE Startup AB/verify" >/tmp/cancelout 2>&1\n')

hfs(d/'system.hda',[f'hcopy -m /src/work/{build}/Clarice.bin :Clarice',f'hcopy -r {loc}sed ":System Folder:Clarice Data:bin:sed"',f'hcopy -r {loc}empty ":System Folder:Clarice Data:etc:profile"','hmkdir ":System Folder:Clarice Data:tmp:ctdir"','hmkdir ":System Folder:Clarice Data:tmp:csab"',*[f'hcopy -r {loc}{n} ":System Folder:Clarice Data:tmp:{n}"' for n in ('cowrites','co8','co64','keycase')]])
if 'single' in name:
 b=bytearray((d/'system.hda').read_bytes());i=96*512+0x5a;assert b[i:i+12]==b'\x0bMultiFinder';b[i:i+16]=struct.pack('16p',b'Finder');(d/'system.hda').write_bytes(b)
g=subprocess.Popen([str(m/'work/managed-1983/net'),'/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM',str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'))
def cmd(s):g.stdin.write(s+'\n');g.stdin.flush();g.stdout.readline()
def shot():cmd('frame '+str(d/'screen.ppm'));subprocess.run(['sips','-s','format','png',d/'screen.ppm','--out',d/'screen.png'],stdout=subprocess.DEVNULL)
try:
 time.sleep(5);shot()
 for x in ['speed video','click 365 107 1','down 55','down 31','up 31','up 55','speed fast']:cmd(x)
 time.sleep(2)
 codes=dict(zip('abcdefghijklmnopqrstuvwxyz',[0,11,8,2,14,3,5,4,34,38,40,37,46,45,31,35,12,15,1,17,32,9,13,7,16,6]));codes.update({' ':49,'/':44,'8':28,'-':27,'\n':36})
 def line(t):
  for c in t+'\n':
   if c in '$?>':
    cmd('down 56');cmd('key '+str({'$':21,'?':44,'>':47}[c]));cmd('up 56')
   else:cmd('key '+str(codes[c]))
 # Use the source prompt in a known normal guest screenshot as a fixed bitmap.
 prompt=[bytes.fromhex(x) for x in ['222222222222222222222222222222222222', '22222222ee22222222222222222222222222', '22222222ee2222222222222222ee22222222', '222222ee22222222222222222222ee222222', '222222ee2222222222222222222222ee2222', '2222ee2222222222222222222222ee222222', '2222ee22222222222222222222ee22222222', '22ee22222222222222222222222222222222', '22ee22222222222222222222222222222222']]
 for mod,key in [(58,8),(55,47)]:
  cmd('speed video');line('sh /tmp/keycase');time.sleep(1.0)
  cmd('down '+str(mod));cmd('key '+str(key));cmd('up '+str(mod));cmd('speed fast')
  # Compare the guest's idle prompt glyphs directly, excluding its blinking caret.
  end=time.monotonic()+180
  while True:
   time.sleep(1);cmd('frame '+str(d/'screen.ppm'));rgb=(d/'screen.ppm').read_bytes().split(b'\n',3)[3]
   def line_pixels(y,x0,x1):return rgb[(512*y+x0)*3:(512*y+x1)*3:3]
   idle=False
   for y in range(100,325):
    if all(line_pixels(y+j,7,25)==prompt[j] for j in range(9)) and all(max(line_pixels(y+j,40,170))<130 for j in range(9)):
     # An old idle line above the submitted command cannot acknowledge this run.
     if all(max(line_pixels(yy,5,165))<130 for yy in range(y+10,324)):idle=True;break
   if idle:break
   if time.monotonic()>end:raise RuntimeError('idle prompt not observed after interrupt')
  shot()
  subprocess.run(['cp',d/'screen.png',out/(name+'-cancel-'+str(mod)+'.png')])
  cmd('speed video');line('echo $? >>/tmp/keyrc');line('echo ok >>/tmp/keyok')
 cmd('speed video');line('vi /tmp/co8');cmd('speed fast');time.sleep(3);shot();subprocess.run(['cp',d/'screen.png',out/(name+'-vi.png')])
 cmd('speed video');cmd('down 38');time.sleep(.5);cmd('up 38');cmd('key 53');cmd('down 56');cmd('key 41');cmd('up 56');cmd('key 12 36');time.sleep(1);line('echo ok >>/tmp/vi-recovered')
 cmd('speed fast');time.sleep(4);shot()
 cmd('down 55');cmd('down 12');cmd('up 12');cmd('up 55');time.sleep(1)
finally:cmd('quit');g.wait()
hfs(d/'system.hda',[f'hcopy -r ":System Folder:Clarice Data:tmp:{n}" {loc}{n}' for n in ('keyrc','keyok','co8','vi-recovered')])
assert (d/'vi-recovered').read_text()=='ok\n'
assert (d/'keyrc').read_text()=='130\n130\n' and (d/'keyok').read_text()=='ok\nok\n' and (d/'co8').read_bytes()==b'alpha 12 beta 3\n'*512
(out/(name+'-keys.txt')).write_text((d/'keyrc').read_text()+(d/'keyok').read_text())
