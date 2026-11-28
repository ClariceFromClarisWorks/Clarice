"""Record exact artifacts and prove diagnostic additions leave normal code alone."""
from pathlib import Path
import hashlib,json,subprocess
root=Path.cwd();out=root/'outputs/command-startup-deep'
ns={};exec((root/'tests/terminal-phase2/size.py').read_text().split('\nresult={};objects={}')[0],ns)
resources=ns['resources'];sha=lambda b:hashlib.sha256(b).hexdigest()
builds=['startup-before-normal','startup-normal','startup-deep-accepted-normal',
        'startup-deep-normal','startup-deep-before-fixed','startup-deep-after',
        'startup-deep-runtime','startup-deep-scoped','startup-deep-time']
result={};objects={}
for name in builds:
 p=root/'work'/name/'Clarice.bin';b,fork,rs=resources(p);objects[name]=rs
 result[name]={'path':str(p.relative_to(root)),'sha256':sha(b),'bytes':len(b),
               'resource_bytes':len(fork),'resource_sha256':sha(fork),
               'CODE1_bytes':len(rs['CODE:1']),'CODE1_sha256':sha(rs['CODE:1']),
               'SIZE':rs['SIZE:-1'].hex()}
assert objects['startup-deep-normal']==objects['startup-deep-accepted-normal']
old=json.loads((root/'outputs/command-startup/build-identities.json').read_text())
assert result['startup-before-normal']['sha256']==old['before']['sha256']
assert result['startup-normal']['sha256']==old['after']['sha256']
for name in ['startup-before-normal','startup-normal']:
 assert objects[name].keys()==objects['startup-deep-normal'].keys()
 assert [k for k in objects[name] if objects[name][k]!=objects['startup-deep-normal'][k]]==['CODE:1']
result['normal_resources_equal_tested_candidate']=True
result['delta_vs_2a5240a']={k:result['startup-deep-normal'][k]-result['startup-normal'][k] for k in ['bytes','resource_bytes','CODE1_bytes']}
result['delta_vs_original']={k:result['startup-deep-normal'][k]-result['startup-before-normal'][k] for k in ['bytes','resource_bytes','CODE1_bytes']}
(out/'build-identities.json').write_text(json.dumps(result,indent=2)+'\n')
p=out/'provenance.json';prov=json.loads(p.read_text())
prov.setdefault('source_sha256_at_initial_profile_record',prov['source_sha256'])
prov['source_sha256']={str(f):sha(f.read_bytes()) for f in [*[Path(k) for k in prov['source_sha256']],Path('tests/command-startup-deep/run.py'),Path('tests/command-startup-deep/analyze.py')]}
tags=subprocess.check_output(['git','show-ref','--tags'],text=True)
assert tags==prov['tag_refs'],'release tags changed outside this investigation; review before reporting preservation'
prov['main_at_completion']=subprocess.check_output(['git','rev-parse','main'],text=True).strip()
prov['main_note']='Other authorized chats advanced main during this isolated task; this task neither checked out nor modified main.'
prov['baseline']=subprocess.check_output(['git','rev-parse','2a5240a'],text=True).strip()
prov['original']=subprocess.check_output(['git','rev-parse','15f6d41'],text=True).strip()
p.write_text(json.dumps(prov,indent=2)+'\n')
print('PASS final normal resources exactly match tested candidate; only CODE:1 differs from both baselines; release tag refs preserved')
print(json.dumps({k:result[k] for k in ['delta_vs_2a5240a','delta_vs_original']},indent=2))
