"""Adapt an independently obtained TE32K 1.2a tree outside the repository.

No engine algorithms are changed. Extract the cited StuffIt archive first.
This script deliberately neither bundles nor redistributes the historical code.
"""
from pathlib import Path
import argparse

p=argparse.ArgumentParser()
p.add_argument('extracted',type=Path)
p.add_argument('research',type=Path)
a=p.parse_args()
repo=Path(__file__).resolve().parents[2]
research=a.research.resolve()
if research==repo or repo in research.parents:
    p.error('Historical source must remain outside the Clarice repository')
for leaf in ('normalized','prepared','compat'):
    (research/leaf).mkdir(parents=True,exist_ok=True)
for name in ('TE32K.c','TE32K.h','TE32K Documentation','main.c','windows.c'):
    raw=(a.extracted/name).read_bytes()
    normalized=raw.decode('mac_roman').replace('\r\n','\n').replace('\r','\n')
    (research/'normalized'/name).write_text(normalized)
    if name in ('TE32K.c','TE32K.h'):
        # Preserve the original single MacRoman byte in a UTF-8 source file.
        prepared=normalized.replace("DrawChar('¶')",r"DrawChar('\246')")
        (research/'prepared'/name).write_text(prepared)
(research/'compat/Scrap.h').write_text('#include <Multiverse.h>\n')
(research/'compat/compat.h').write_text('''#include <Multiverse.h>
#include <limits.h>
typedef long KeyMap[4];
#define GetKeys(k) GetKeys((unsigned char *)(k))
/* GetCaretTime import is absent in this Multiversal runtime. */
#define GetCaretTime() LMGetCaretTime()
''')
print(research)
