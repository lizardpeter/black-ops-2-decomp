#!/usr/bin/env python3
"""Compare the defaults and limits of the dvars registered in the server's source files with the Store exe's.

    python3 tools/assets/dvars.py bgame/bg_misc.cpp.c bgame/bg_jump.cpp.c bgame/bg_perks.cpp.c

Reads the published pseudocode: the server's _Dvar_RegisterFloat / _Dvar_RegisterBool calls in the named files
(analysis/CoDMPServer_PC/pseudocode/<file>) and the Store's calls to the same two functions by name (14046C650,
14046C4C0; records/names.tsv), whose float arguments Ghidra prints as their bit patterns. Integer dvars are
registered inline in the Store: the default, minimum and maximum are stored into locals just before Dvar_FindVar
(14046B8B0) looks the name up, and are read from there.
Prints one line per dvar: name, kind, server (default, min, max), Store, SAME / DIFF / - (not compared).
"""
import re,glob,struct,sys
from pathlib import Path
root=str(Path(__file__).resolve().parents[2] / 'analysis') + '/'
def num(tok):
    tok=tok.strip()
    try:
        if tok.startswith('0x'): return struct.unpack('<f',struct.pack('<I',int(tok,16)))[0]
        if re.fullmatch(r'-?\d+',tok):
            v=int(tok); return struct.unpack('<f',struct.pack('<i',v))[0] if v else 0.0
    except Exception: return None
    return None
server={}
files=sys.argv[1:]
for f in files:
    t=open(root+'CoDMPServer_PC/pseudocode/'+f,errors='replace').read()
    for m in re.finditer(r'_Dvar_Register(Float|Bool|Int)\("([^"]+)",([^;]*?)(?:,"(.*?)"\);|\);)',t,re.S):
        args=[a.strip() for a in m.group(3).split(',')]
        server[m.group(2)]=(m.group(1),args,(m.group(4) or '').replace('\n',' '))
store={}
for f in glob.glob(root+'t6mp_msstore/pseudocode/**/*.c',recursive=True):
    t=open(f,errors='replace').read()
    for m in re.finditer(r'FUN_14046c(650|4c0)\("([^"]+)",([^;]*?)\)\s*;',t):
        args=[a.strip() for a in m.group(3).split(',')]
        store[m.group(2)]=(m.group(1),args)
ints={}
INT_RE=re.compile(r'local_\w+\[0\] = (0x[0-9a-f]+|-?\d+);\s*\n\s*local_\w+ = (0x[0-9a-f]+|-?\d+);\s*\n\s*'
                  r'uStack_\w+ = (0x[0-9a-f]+|-?\d+);\s*\n\s*\w+ = FUN_14046b8b0\("([^"]+)"\)')
def as_int(tok):
    v=int(tok,0)
    return v-(1<<32) if v>=1<<31 else v
for f in glob.glob(root+'t6mp_msstore/pseudocode/**/*.c',recursive=True):
    for m in INT_RE.finditer(open(f,errors='replace').read()):
        ints[m.group(4)]=[as_int(x) for x in m.groups()[:3]]
rows=[]
for n,(k,a,desc) in sorted(server.items()):
    s=store.get(n)
    if k=='Float':
        try: sv=[float(x) for x in a[:3]]
        except ValueError: continue
        st=[num(x) for x in s[1][:3]] if s else None
        same= st is not None and all(x is not None and abs(x-y)<1e-6*max(1,abs(y)) for x,y in zip(st,sv))
        rows.append((n,k,sv,st,same,desc))
    elif k=='Bool':
        sv=[a[0]]; st=[('true' if s[1][0] not in ('0','\'\\0\'') else 'false')] if s else None
        rows.append((n,k,sv,st,st==sv if st else False,desc))
    else:
        try:
            sv=[as_int(x) for x in a[:3]]
        except ValueError:
            rows.append((n,k,a[:3],None,None,desc)); continue
        st=ints.get(n)
        rows.append((n,k,sv,st,st==sv if st else False,desc))
for r in rows: print(r[0],r[1],r[2],r[3],'SAME' if r[4] else ('-' if r[4] is None else 'DIFF'))
