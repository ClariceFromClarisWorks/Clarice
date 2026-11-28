"""Differential tests against the unmodified Clarice port (same regex/libc)."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

root = Path.cwd()
before = (root/'work/sed-qual/original-host').resolve()
after = (root/'work/sed-host/sed').resolve()
base_env = dict(os.environ, LC_ALL='C', CLARICE_TEST_STATS='1')
checks = 0
def compare(args, data, env=None):
    global checks
    outcomes = []
    for exe in (before, after):
        with tempfile.TemporaryDirectory() as tmp:
            result = subprocess.run(['sed', *args], executable=exe, cwd=tmp, input=data, capture_output=True,
                                    env={**base_env, **(env or {})}, timeout=30)
            assert not re.search(b'AddressSanitizer|runtime error:',result.stderr),result.stderr
            assert b'remaining=0' in result.stderr,(args,result.stderr)
            errors = re.sub(rb'PORT_STATS peak=\d+ remaining=0\n', b'', result.stderr)
            side = {p.name:p.read_bytes() for p in Path(tmp).iterdir()}
            outcomes.append((result.returncode,result.stdout,errors,side))
    assert outcomes[0]==outcomes[1],(args, data[:30],[(x[0],x[1][:90],x[2][:100]) for x in outcomes])
    checks+=1
    return outcomes[0][0]

data=b'aba aba aba\nA123z\n\n:-.\n\xc3\xa9aba\naba\xffaba\n'
for ere in ([], ['-E'], ['-r']):
    for pattern in ('aba','A123z','a.c','[ab]','^','$','a*',r'\.',r'\$','[[:digit:]]','a+','a?','a|b','a{1,2}',r'a\{1,2\}'):
        for flag in ('','g','2'):
            compare([*ere,'s#'+pattern+'#<&>#'+flag],data)
for n in (1,14,15,16,17):
    p='a'*n
    for count in (0,1,2,14):
        compare(['s/'+p+'/B/g'],(p*count+'\n').encode())
for n in (0,1,250,251,252,255,256,257,258,1023,4096,65536):
    for body in (b'a'*n+b'aba',b'aba'+b'z'*n,b'z'*n+b'\xffaba',b'\x00aba'+b'z'*n):
        compare(['s/aba/Q/g'],body+b'\n')
for args in ([r's!a\!b!X!g'],[r's/\(a\)b/\1-/g'],['s/aba/Q/;s//<&>/g'],['/aba/s//Q/'],
             ['-n','1,4!s/aba/Z/gp'],['-n','1h;2{G;s/aba/Z/g;p;}'],['N;s/aba/Z/g;P;D'],
             ['-e','s/aba/a/','-e','t yes','-e','d','-e',':yes','-e','p'],
             ['-n','s/aba/Z/w written'],['s/aba/X/\ns//Z/'],['s/aba/t\\\nu/g'],['s//Q/'],
             [r's/aba/\2/'],['s/a/Z/bad'],['s/[a/X/'],['/aba/s/a/b/;s//Y/g']):
    compare(args,data+b'a!b\na.b\n')
for mode in ('CLARICE_FAIL_READ','CLARICE_FAIL_WRITE'):
    assert compare(['s/aba/Q/g'],data,{mode:'1'})!=0
for budget in (5000,10000,16000,32000):
    compare([r's/\(aba\)/X/g'],data,{'CLARICE_TEST_ALLOC_BUDGET':str(budget)})
for budget in (5000,10000,24000):
    assert compare(['s/x/Y/g'],b'x'*65536+b'\n',{'CLARICE_TEST_ALLOC_BUDGET':str(budget)})!=0
for expr,body in [('s/aba/Q/g',b'aba '*50+b'\n'),('s/z/Q/g',b'x'*32768+b'\n')]:
    for stop in (20,60,120):
        # Partial output depends on where the poll is delivered.
        for exe in (before,after):
            p=subprocess.run(['sed',expr],executable=exe,input=body*128,capture_output=True,
                             env={**base_env,'CLARICE_CANCEL_AFTER':str(stop)},timeout=30)
            assert p.returncode==130 and b'remaining=0' in p.stderr
print(checks,'matched cases including errors and side files; 12 deterministic cancellations')
