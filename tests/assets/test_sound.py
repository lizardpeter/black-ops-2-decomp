#!/usr/bin/env python3
"""Every alias bank in the test zones read by tools/assets/sound.py must satisfy the rules in docs/assets/sound.md:
the alias table (analysis/CoDMPServer_PC/sound/alias_fields.tsv) what the server exe's SND_ALIAS_FIELDS gives;
alias ids the hash of their names and asset ids the hash of their file names (SND_HashName); every alias reachable
through aliasIndex; no flag bit outside the table's columns; the .sabl / .sabs files each bank links carrying the
checksum the zone expects; every alias's asset id an entry of the asset bank its Storage names, in the zone's own
file or one of the .sabs file's dependencies. The asset bank files are read by range from the bucket (header and
entry table); mp_hijacked's two are read whole, and every entry's data must match its MD5, PCM its frame count, FLAC
its STREAMINFO.

    python3 tests/assets/test_sound.py <t6mp_msstore exe> <CoDMPServer_PC exe> <zone dir> [--rust <t6zone binary>]

With --rust, `t6zone sound` must give the same banks and `t6zone sab` the same asset bank files and audio, value
for value and byte for byte (tools/assets/rust/t6zone, src/sound.rs).
"""
import collections
import hashlib
import json
import subprocess
import sys
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'assets'))
sys.path.insert(0, str(ROOT / 'tools' / 'assets' / 'loaders'))
sys.path.insert(0, str(ROOT / 'tests' / 'assets'))
import fastfile  # noqa: E402
import load  # noqa: E402
import snd_fields  # noqa: E402
import sound  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402
from view import View  # noqa: E402
from views_check import diff  # noqa: E402

BUCKET = 'https://r2.houseofkublai.com/'
SOUND = 'bo2/DUMP/sound/'
EXTRA = {
    'bo2/DUMP/zone/all/common_mp.ff': 'acabaef2c60f2df6d601cec67bf097281b340d1d7092affad5878933b524783d',
    'bo2/DUMP/zone/all/patch_mp.ff': '959e0651e39f1d9f10fde973ef2c724a24430c99553caceaa5fcb036f2961ec3',
}
GLOBALS = 'bo2/DUMP/zone/all/code_post_gfx_mp.ff'
# asset bank files read whole
WHOLE = [SOUND + 'mpl_hijacked.all.sabl', SOUND + 'mpl_hijacked.all.sabs']


def ranged(key):
    def read(offset, size):
        r = urllib.request.Request(BUCKET + key, headers={'User-Agent': 'Mozilla/5.0',
                                                          'Range': f'bytes={offset}-{offset + size - 1}'})
        with urllib.request.urlopen(r) as f:
            return f.read()
    return read


def whole(key, dest):
    out = dest / Path(key).name
    if not out.exists():
        r = urllib.request.Request(BUCKET + key, headers={'User-Agent': 'Mozilla/5.0'})
        with urllib.request.urlopen(r) as f, open(out, 'wb') as o:
            while chunk := f.read(1 << 20):
                o.write(chunk)
    return out


def main():
    args = sys.argv[1:]
    rust = None
    if '--rust' in args:
        i = args.index('--rust')
        rust = args[i + 1]
        del args[i:i + 2]
    exe, server, dest = args[0], args[1], Path(args[2])
    failed = 0
    if snd_fields.text(server) != snd_fields.OUT.read_text():
        print(f'FAIL {snd_fields.OUT.relative_to(ROOT)} is not what {server} gives (tools/assets/snd_fields.py)')
        failed += 1
    backing = load.image(exe)

    def view(path):
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        return View(load.ZoneLoad(data, backing).run())
    zones = {**ZONES, **EXTRA}
    gpath = fetch(GLOBALS, zones[GLOBALS], dest)
    names = sound.Names(view(gpath))
    asset_banks = {}

    def asset_bank(name):
        if name not in asset_banks:
            key = SOUND + name
            try:
                asset_banks[name] = (sound.AssetBank.open(whole(key, dest)) if key in WHOLE
                                     else sound.AssetBank(ranged(key), name))
            except urllib.error.HTTPError:
                asset_banks[name] = None
        return asset_banks[name]

    for key, sha in zones.items():
        path = fetch(key, sha, dest)
        v = view(path)
        banks = list(v.assets('sound'))
        if not banks:
            continue
        reads = []
        for _, name, h, _ in banks:
            b = sound.Bank(v, h, names)
            r = b.read()
            reads.append(r)
            problems = collections.Counter(p for p, _ in b.check(r))
            stats = collections.Counter()
            for al in r['aliases']:
                stats['aliases'] += 1
                for x in al['variants']:
                    stats['variants'] += 1
                    stats[x['Storage']] += 1
                    for k in ('flags0_other', 'flags1_other'):
                        if k in x:
                            problems[f'{k} set'] += 1
            # the files the bank links, their checksums, and every asset in them or their dependencies
            linked = {}
            for ext, f in r['files'].items():
                ab = asset_bank(f['file'])
                if ab is None:
                    stats[f'no {ext} file'] += 1
                    continue
                if ab.checksum != f['checksum']:
                    problems[f'{f["file"]} checksum differs from the zone\'s'] += 1
                linked[f['file']] = ab
            sabs = linked.get(r['files']['sabs']['file'])
            for dep in (sabs.dependencies if sabs else []):
                for ext in ('sabl', 'sabs'):
                    dname = dep[:-4] + ext
                    if dname not in linked and asset_bank(dname):
                        linked[dname] = asset_bank(dname)
            for storage, n in sound.resolve(r, linked).items():
                problems[f'{storage} assets in no linked file'] += n
            bad = sum(problems.values())
            print(f'{"FAIL" if bad else "ok  "} {path.name}: {name}: ' + ', '.join(f'{n} {k}' for k, n in stats.items())
                  + f'; {len(linked)} asset bank files' + (f'; {dict(problems)}' if bad else ''))
            failed += bool(bad)
        if rust:
            out = subprocess.run([rust, 'sound', exe, str(path), '--globals', str(gpath)], capture_output=True,
                                 text=True)
            rs = [json.loads(ln) for ln in out.stdout.splitlines()] if not out.returncode else None
            for r in reads:
                r['aliases'] = [{**a, 'variants': [{k: x for k, x in var.items() if k != 'bank'}
                                                   for var in a['variants']]} for a in r['aliases']]
            d = 'failed: ' + out.stderr[-300:] if rs is None else diff(json.loads(json.dumps(reads)), rs)
            print(f'{"FAIL" if d else "ok  "} {path.name}: t6zone sound ' + (f'differs at {d}' if d else 'identical'))
            failed += bool(d)
    # the asset bank files read whole: every entry's data, and the Rust reader's summary and audio
    for key in WHOLE:
        p = whole(key, dest)
        ab = sound.AssetBank.open(p)
        problems = ab.check()
        formats = collections.Counter(e['format'] for e in ab.entries)
        line = f'{p.name}: {len(ab.entries)} entries {dict(formats)}, dependencies {ab.dependencies}'
        if rust:
            out_dir = dest / (p.name + '.rust')
            out = subprocess.run([rust, 'sab', str(p), '--extract', str(out_dir)], capture_output=True, text=True)
            d = diff(json.loads(json.dumps(ab.summary())), json.loads(out.stdout)) if not out.returncode else 'failed'
            if d:
                problems.append(('t6zone sab differs', d))
            for e in ab.entries:
                ext, data = ab.audio(e)
                f = out_dir / f'{e["id"]:08X}.{ext}'
                if not f.exists() or hashlib.md5(f.read_bytes()).digest() != hashlib.md5(data).digest():
                    problems.append(('t6zone sab audio differs', f.name))
            line += '; Rust identical' if not problems else ''
        print(('FAIL ' if problems else 'ok   ') + line + (f'; {problems[:5]}' if problems else ''))
        failed += bool(problems)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
