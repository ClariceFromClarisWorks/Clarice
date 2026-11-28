from pathlib import Path
import os,json,hashlib
r=Path.cwd();src=next((r/'work/font-integration-1982/distribution/kit').glob('*Source.tar.gz'));dest=Path('/Volumes/Private/Macintosh Exchange/Clarice/stage-1982/Source-1982.tar.gz');tmp=dest.with_name('.source1982-good');b=src.read_bytes();bad=dest.read_bytes();sha=lambda x:hashlib.sha256(x).hexdigest()
with tmp.open('xb') as f:
 for i in range(0,len(b),65536):f.write(b[i:i+65536])
 f.flush();os.fsync(f.fileno())
assert tmp.read_bytes()==b,'fresh source temporary file failed verification'
os.replace(tmp,dest);assert dest.read_bytes()==b
(r/'outputs/font-integration-1982/afp-source-retry.json').write_text(json.dumps({'expected_sha256':sha(b),'first_copy_sha256':sha(bad),'bytes':len(b),'temporary_readback_equal':True,'replacement_readback_equal':True,'root_index_changed':False},indent=2)+'\n')
print('PASS fresh AFP source copy verified before and after replacement')
