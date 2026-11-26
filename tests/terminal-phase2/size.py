"""Read actual MacBinary resource identities, independent of ELF section sums."""
from pathlib import Path
import hashlib,json,struct

root=Path.cwd()
def sha(b):return hashlib.sha256(b).hexdigest()
def resources(path):
    b=path.read_bytes();d,n=struct.unpack_from('>II',b,83);offset=128+((d+127)//128)*128
    fork=b[offset:offset+n];data,mapoff,dl,ml=struct.unpack_from('>IIII',fork)
    assert len(fork)==n and data+dl<=n and mapoff+ml<=n
    types=mapoff+struct.unpack_from('>H',fork,mapoff+24)[0]
    count=struct.unpack_from('>H',fork,types)[0]+1;out={}
    for i in range(count):
        kind,entries,refs=struct.unpack_from('>4sHH',fork,types+2+8*i)
        for j in range(entries+1):
            pos=types+refs+12*j;rid=struct.unpack_from('>h',fork,pos)[0]
            loc=data+(struct.unpack_from('>I',fork,pos+4)[0]&0xffffff)
            length=struct.unpack_from('>I',fork,loc)[0];payload=fork[loc+4:loc+4+length]
            assert len(payload)==length
            out[kind.decode()+':'+str(rid)]=payload
    return b,fork,out

result={};objects={}
for label in ['before','after']:
    path=root/'work'/('p2-normal-'+label)/'Clarice.bin';b,fork,rs=resources(path);objects[label]=rs
    result[label]={'MacBinary_bytes':len(b),'MacBinary_sha256':sha(b),'resource_fork_bytes':len(fork),
                   'CODE1_bytes':len(rs['CODE:1']),'CODE1_sha256':sha(rs['CODE:1']),
                   'SIZE_minus1_hex':rs['SIZE:-1'].hex()}
result['changed_resources']=[k for k in objects['before'] if objects['before'][k]!=objects['after'][k]]
assert set(objects['before'])==set(objects['after']) and result['changed_resources']==['CODE:1']
assert result['before']['CODE1_sha256']=='a0ee532658a81d63462b660f1e2de28550feeb362440f2fb0b339ef06bd79830', 'Baseline must reproduce Phase 1'
result['delta']={key:result['after'][key]-result['before'][key] for key in ['MacBinary_bytes','resource_fork_bytes','CODE1_bytes']}
dest=root/'outputs/terminal-phase2/evidence/code-size.json';dest.write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
