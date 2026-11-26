"""Prepare/extract only private, stopped Snow disks for Phase 2."""
from pathlib import Path
import os, re, shutil, subprocess, sys

ROOT = Path.cwd()
IMAGE = 'ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c'

def hfs(disk, commands):
    state = subprocess.run(['lsof', '-F', 'f', str(disk)], capture_output=True)
    assert state.returncode in (0, 1) and not re.search(rb'^f[^\n]*[uw]$', state.stdout, re.M), 'Stop Snow before mounting media'
    local = '/src/' + str(disk.relative_to(ROOT))
    subprocess.run(['docker', 'run', '--rm', '--pull', 'never', '--platform', 'linux/amd64', '--network', 'none', '-v', str(ROOT)+':/src', IMAGE, 'sh', '-ec', '\n'.join(['hmount '+local, *commands, 'humount'])], check=True)

if __name__ == '__main__':
    action, label = sys.argv[1:3]
    assert re.fullmatch(r'[a-z0-9-]+', label)
    disk = ROOT/'work/terminal-phase2'/label/'system.hda'
    if action in ('prepare', 'prepare-events'):
        assert not disk.exists(), 'Use a new label; never overwrite a live or evidence disk'
        disk.parent.mkdir(parents=True)
        shutil.copyfile(os.environ['P2_BOOT_IMAGE'], disk)
        hfs(disk, ['hcopy -m /src/work/'+sys.argv[3]+'/Clarice.bin :Clarice'])
        if action == 'prepare-events':
            empty = disk.parent/'empty'; empty.write_text('')
            local = '/src/'+str(empty.relative_to(ROOT))
            hfs(disk, ['hcopy -r '+local+' ":System Folder:Clarice Data:etc:profile"', 'hcopy -r '+local+' ":System Folder:Clarice Data:tmp:response-gestures"'])
            fixture=disk.parent/'p2-text';fixture.write_text('phase-two-output\n')
            hfs(disk, ['hcopy -r /src/'+str(fixture.relative_to(ROOT))+' ":System Folder:Clarice Data:tmp:p2-text"'])
            other = disk.parent/'other.hda'
            other.write_bytes(bytes(1024*1024))
            subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(ROOT)+':/src',IMAGE,'hformat','-l','Phase2','/src/'+str(other.relative_to(ROOT))],check=True)
    elif action == 'bench-extract':
        out = ROOT/os.environ.get('P2_EVIDENCE_ROOT','outputs/terminal-phase2/evidence')/label
        out.mkdir(parents=True, exist_ok=True)
        dest = '/src/'+str(out.relative_to(ROOT))
        names=[] if os.environ.get('P2_RESULTS_ONLY') else ['initial24', 'append100_paint_each', 'selection', 'resize_reflow']
        hfs(disk, ['hcopy -r :Core-results.txt '+dest+'/results.txt'] + ['hcopy -r :Core-'+name+'.pbm '+dest+'/'+name+'.pbm' for name in names])
    else:
        raise ValueError(action)
