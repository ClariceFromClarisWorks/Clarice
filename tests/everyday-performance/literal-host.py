"""Differential literal-assignment behavior, including scoped prefixes."""
from pathlib import Path
import subprocess,os
cases=["a=''; printf '<%s>\\n' \"$a\"", "a='a b * ? [ ~'; printf '<%s>\\n' \"$a\"", "a=first a=second; printf '%s\\n' \"$a\"", "a=outer; a=inner true; printf '%s\\n' \"$a\"", "a=outer; a=inner :; printf '%s\\n' \"$a\"", "a=old; a=\"$a-new\"; printf '%s\\n' \"$a\"", "for a in x yy zzz; do b=literal; printf '%s:%s\\n' \"$a\" \"$b\"; done", "f() { a=literal; printf '%s\\n' \"$a\"; }; f; f"]
for s in cases:
 a=subprocess.run(['work/sh-host',s],capture_output=True,env=dict(os.environ,CLARICE_SHELL_ALLOC_STATS='1'));b=subprocess.run(['/bin/dash','-c',s],capture_output=True)
 assert a.returncode==b.returncode and a.stdout==b.stdout,(s,a,b)
 assert b'remaining=0' in a.stderr and b'Sanitizer' not in a.stderr
print('PASS',len(cases),'literal, empty, quoting, repeated, expanded and scoped-assignment comparisons; zero retained adapter allocations')
