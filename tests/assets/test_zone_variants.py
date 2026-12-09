#!/usr/bin/env python3
"""Checks the EmblemSet layout (tools/assets/layout.py, ZONE_VARIANTS) against the Store's own loader.

No uploaded Store zone holds an EmblemSet (docs/assets.md), so instead of reading one, this reads the committed
pseudocode of the Store's EmblemSet struct loader (140209040) and requires that the layout agrees with every read it
makes:
  - the header is loaded as one Load_Stream of the layout's size;
  - each pointer the loader follows is a pointer field at that offset;
  - the count that sizes it is the count field just before that pointer (except the one known quirk, B0050:
    bgCategories is sized by iconTypeCount, in the Store as in the server's Load_EmblemSet);
  - the bytes it loads per element are the element struct's size in the layout.

    python3 tests/assets/test_zone_variants.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'assets'))
from layout import Layouts  # noqa: E402

PSEUDO = ROOT / 'analysis' / 't6mp_msstore' / 'pseudocode' / '_unattributed' / '14020000.c'
LOADER = '140209040'
HDR = 'DAT_140e64228'
QUIRKS = {'bgCategories': 'iconTypeCount'}   # records/bugs.tsv B0050


def loader_body():
    text = PSEUDO.read_text()
    start = text.index(f'// {LOADER} ')
    end = text.index('\n// 1402', start + 10)
    return text[start:end]


def main():
    L = Layouts()
    s = L.struct('EmblemSet')
    by_off = {f.offset: f for f in s.fields}
    body = loader_body()
    failed = 0

    def fail(msg):
        nonlocal failed
        failed += 1
        print('FAIL', msg)

    m = re.search(rf"FUN_140218530\('\\x01',{HDR},0x([0-9a-f]+)\)", body)
    if not m or int(m.group(1), 16) != s.size:
        fail(f'header Load_Stream size {m and m.group(1)} != layout {s.size:#x}')

    # each followed pointer: `if (*(longlong *)(HDR + P) != 0) { <count read> ... Load_Stream(<count> * N | << 4) }`
    blocks = re.split(rf'if \(\*\(longlong \*\)\({HDR} \+ ', body)[1:]
    seen = 0
    for blk in blocks:
        mp = re.match(r'0x([0-9a-f]+)\) != 0\)', blk) or re.match(r'(8)\) != 0\)', blk)
        ptr = int(mp.group(1), 16)
        mc = re.search(rf'\((?:uint|int) \*\)\({HDR} \+ (0x[0-9a-f]+|\d+)\)', blk)
        count = int(mc.group(1), 0)
        ml = re.search(r"FUN_140218530\('\\x01',\w+,"
                       r"(?:\w+ \* 0x([0-9a-f]+)|\w+ << (\d+)|\*piVar1 \* (0x[0-9a-f]+|\d+))\)", blk)
        if ml.group(1):
            elem = int(ml.group(1), 16)
        elif ml.group(2):
            elem = 1 << int(ml.group(2))
        else:
            elem = int(ml.group(3), 0)
        f, c = by_off.get(ptr), by_off.get(count)
        if f is None or f.type[0] != 'ptr':
            fail(f'loader follows +{ptr:#x}; layout has {f}')
            continue
        want = QUIRKS.get(f.name) or s.fields[s.fields.index(f) - 1].name
        if c is None or c.name != want:
            fail(f'{f.name}: sized by +{count:#x} ({c and c.name}), expected {want}')
        size = L.sizeof(f.type[1])
        if size != elem:
            fail(f'{f.name}: loader loads {elem:#x} per element, layout {f.type[1]} is {size:#x}')
        seen += 1
    ptrs = [f for f in s.fields if f.type[0] == 'ptr']
    if seen != len(ptrs):
        fail(f'loader follows {seen} pointers, layout has {len(ptrs)}')
    print(f'EmblemSet {s.size:#x}: {seen} pointers, counts and element sizes agree with {LOADER}'
          if not failed else f'{failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
