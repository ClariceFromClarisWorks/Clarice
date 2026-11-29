from pathlib import Path as P
import subprocess as sp,os,tempfile
p=P('src/vendor/mrsh/parser/word.c');s=p.read_text();a='calloc(1, sizeof(*literal) + literal_len + 1)'
assert a in s
p2=P('work/rollup-packed/word-oom.c');p2.write_text(s.replace(a,'(getenv("P5_OOM") ? NULL : '+a+')'))
line=P('scripts/test-shell.sh').read_text().splitlines()[4].split()
line.insert(1,'-DCLARICE_SHELL_CHECKPOINTS')
line.insert(1,'-Isrc/vendor/mrsh/parser')
line[line.index(str(p))]=str(p2);line[-1]='work/rollup-packed/packed-host'
sp.run(line,check=True)
exe=P(line[-1]).resolve()
with tempfile.TemporaryDirectory() as d:
 for fault in (False,True):
  env=dict(os.environ);env['CLARICE_SHELL_ALLOC_STATS']='1'
  if fault:env['P5_OOM']='1'
  r=sp.run([exe,'f() { echo "a b" c\\ d literal; }; f; f'],env=env,cwd=d,capture_output=True)
  assert r.returncode==(2 if fault else 0) and b'remaining=0' in r.stderr and b'Sanitizer' not in r.stderr and (r.stdout==b'' if fault else r.stdout==b'a b c d literal\na b c d literal\n'),(r.returncode,r.stdout,r.stderr)
  print('forced packed-node OOM' if fault else 'copied function and escaped/quoted literals',r.returncode,r.stderr.decode().strip())
