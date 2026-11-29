"""Independent hashlib answers for portable host and real big-endian 68000 tests."""
import hashlib
from pathlib import Path
out=Path('work/sha-bounded/vectors.h')
rows=[]
for p,s,r in [(0,0,1),(1,16,2),(24,16,1000),(63,55,17),(64,64,16),(65,16,1000),(127,16,2)]:
 pw=bytes((i*7+3)%256 for i in range(p));salt=bytes((i*11+9)%256 for i in range(s))
 rows.append('{%d,%d,%d,"%s"}'%(p,s,r,hashlib.pbkdf2_hmac('sha256',pw,salt,r).hex()))
sha=[]
for n in (0,1,55,56,63,64,65,127,128,129):
 b=bytes((i*13+5)%256 for i in range(n));sha.append('{%d,"%s"}'%(n,hashlib.sha256(b).hexdigest()))
out.write_text('static const struct {int p,s,r; const char *hex;} vectors[]={'+','.join(rows)+'};\nstatic const struct {int n; const char *hex;} hashes[]={'+','.join(sha)+'};\n')
