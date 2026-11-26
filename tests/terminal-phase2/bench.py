"""Run the existing matched fixture with guest clocks; host time is a timeout only."""
from pathlib import Path
import os, re, subprocess, sys, time

root = Path.cwd()
d = root/'work/terminal-phase2'/sys.argv[1]
rom = os.environ['P2_ROM']
with (d/'snow.log').open('w') as log:
    guest = subprocess.Popen([os.environ['P2_SNOW'], rom, str(d/'system.hda')], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, stderr=log)
    def send(s):
        guest.stdin.write(s+'\n'); guest.stdin.flush()
        reply = guest.stdout.readline().strip()
        assert reply == 'ok' or s == 'quit', s
    try:
        for _ in range(90):
            time.sleep(2)
            send('frame '+str(d/'finder.ppm'))
            pixels = (d/'finder.ppm').read_bytes().split(b'\n', 3)[3]
            band = pixels[(5*512+220)*3:(5*512+460)*3:3]
            if sum(c > 220 for c in band) > 225:
                time.sleep(3)
                send('frame '+str(d/'finder.ppm'))
                break
        else:
            raise RuntimeError('Finder did not finish booting')
        send('click 369 109 2')
        deadline = time.monotonic()+float(os.environ.get('P2_TIMEOUT_SECONDS', '1200'))
        while time.monotonic() < deadline:
            if re.search(rb'END checks=\d+ pixel_failures=\d+', (d/'system.hda').read_bytes()):
                time.sleep(1)
                break
            if guest.poll() is not None:
                raise RuntimeError('Snow exited before completion')
            time.sleep(2)
        else:
            raise RuntimeError('Guest benchmark timeout')
        send('frame '+str(d/'finished.ppm'))
    finally:
        if guest.poll() is None:
            send('quit'); guest.wait(timeout=10)
subprocess.run([sys.executable, 'tests/terminal-phase2/media.py', 'bench-extract', sys.argv[1]], check=True)
print((root/os.environ.get('P2_EVIDENCE_ROOT','outputs/terminal-phase2/evidence')/sys.argv[1]/'results.txt').read_text().splitlines()[-1])
