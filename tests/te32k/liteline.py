"""Inspect publicly distributed Liteline 1.1 CODE without redistributing it.

Input: MacBinary produced by hfsutils hcopy -m from the official floppy image.
MacsBug routine names and direct JSR/JMP sites provide bounded binary evidence;
this is not source recovery and does not infer unobserved indirect calls.
"""
from pathlib import Path
import argparse,hashlib,json,re,struct
p=argparse.ArgumentParser();p.add_argument('binary',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
b=a.binary.read_bytes();dl,rl=struct.unpack_from('>II',b,83);r=b[128+(dl+127)//128*128:][:rl]
do,mo,_,_=struct.unpack_from('>4I',r);to,no=struct.unpack_from('>HH',r,mo+24)
resources=[];code=None
for i in range(struct.unpack_from('>H',r,mo+to)[0]+1):
    typ,count,refs=struct.unpack_from('>4sHH',r,mo+to+2+i*8)
    for j in range(count+1):
        at=mo+to+refs+j*12;rid=struct.unpack_from('>h',r,at)[0]
        off=int.from_bytes(r[at+5:at+8],'big');n=struct.unpack_from('>I',r,do+off)[0]
        payload=r[do+off+4:do+off+4+n]
        item={'type':typ.decode('mac_roman'),'id':rid,'bytes':n}
        if typ==b'vers':item['hex']=payload.hex()
        resources.append(item)
        if typ==b'CODE' and rid==1:code=payload
assert code is not None
tags=[]
for at in range(8,len(code)-64):
    n=code[at]-128
    if 1<n<64 and code[at-2:at]==b'Nu' and re.fullmatch(rb'[a-zA-Z_][a-zA-Z_0-9.]*',code[at+1:at+1+n]):
        tags.append((at,((at+1+n+3)//2)*2,code[at+1:at+1+n].decode()))
calls=[]
for i,t in enumerate(tags):
    if not t[2].startswith('TE32K'):continue
    start=tags[i-1][1];sites=[]
    for op in (b'\x4e\xb9',b'\x4e\xf9'):
        pattern=op+struct.pack('>I',start-4) # CODE 1 has a four-byte header.
        at=code.find(pattern)
        while at>=0:
            sites.append({'resource_offset':hex(at),'caller':next((q[2] for q in tags if q[0]>=at),'unknown'),'opcode':op.hex()})
            at=code.find(pattern,at+1)
    calls.append({'name':t[2],'file_start':hex(start),'direct_sites':sites})
a.out.write_text(json.dumps({'binary_sha256':hashlib.sha256(b).hexdigest(),'resources':resources,'te32k_calls':calls},indent=2)+'\n')
