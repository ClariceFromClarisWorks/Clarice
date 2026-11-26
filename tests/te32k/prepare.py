"""Prepare private clones; never mount media in a running Snow session."""
from pathlib import Path
import os, shutil, subprocess, sys, re
root=Path.cwd()
external=Path(os.environ['TE32K_RESEARCH']).resolve()
base=Path(os.environ['TE32K_BOOT_IMAGE']).resolve()
suffix=os.environ.get('BENCH_MEDIA_SUFFIX','')
assert re.fullmatch(r'[-a-z0-9]*',suffix)
image='ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c'
for engine in sys.argv[1:] or ['te','core']:
    assert engine in ('te','core')
    disk=root/'work/te32k'/f'{engine}{suffix}.hda'
    r=subprocess.run(['lsof','-F','f',str(disk)],capture_output=True)
    assert r.returncode in (0,1) and not re.search(rb'^f[^\n]*[uw]$',r.stdout,re.M), 'Stop private Snow before replacing media'
    shutil.copyfile(base,disk)
    binary='/research/build/TEBench.bin' if engine=='te' else '/src/work/te32k/core/Clarice.bin'
    commands=f'hmount /src/work/te32k/{engine}{suffix}.hda\nhcopy -m {binary} :Clarice\nhumount'
    subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(root)+':/src','-v',str(external)+':/research',image,'sh','-ec',commands],check=True)
