"""Run the existing ordinary recovery driver after 256 extra CLX invocations.

Reuse its keyboard, cancellation, Finder and extraction checks. Wait for the
finished guest fixture, not a fixed host delay. The exact marker plus newline
appears only in its output file, not in the installed shell script.
"""
from pathlib import Path

root = Path.cwd()
driver = root/'tests/terminal-phase2/normal.py'
source = driver.read_text()
for old,new in [('normal-profile','heap-profile'),('normal-script','heap-script')]:
    needle = '/src/work/terminal-phase2/'+old
    assert source.count(needle) == 1
    source = source.replace(needle,'/src/tests/terminal-layout-share/'+new)
needle = " time.sleep(5);shot('launched');send('speed video')"
assert source.count(needle) == 1
source = source.replace(needle,""" for _ in range(480):
  if b'layout-stress-v1-complete\\n' in (d/'system.hda').read_bytes():break
  if g.poll() is not None:raise RuntimeError('Guest exited before heap stress completed')
  time.sleep(.25)
 else:raise RuntimeError('Heap stress completion timeout')
 time.sleep(.5);shot('launched');send('speed video')""")
exec(compile(source,str(driver),'exec'),{'__name__':'__main__','__file__':str(driver)})
