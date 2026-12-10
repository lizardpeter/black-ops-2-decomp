#!/usr/bin/env python3
"""Images from the CI zones against base.ipak (docs/assets/images.md):

- every image the zones link has a known source (image.kind), every streamed one's part is in the pack's index and
  every in-zone one's load def holds exactly its mips (image.in_zone);
- a fixed sample of parts (a 1/16 of them by key, the smallest and the largest), decoded (ipak.decode_part, which
  checks each chunk's output offset and the part's end) and laid out (iwi.parse, which checks the layout fills the
  IWI exactly), has the size its GfxImage gives and is a cube map exactly when the image is (mapType 5);
- with --rust, `t6zone images` gives every image the same source and key, and `t6zone part` decodes the same parts
  to the same bytes (CRC-32) and the same layout.

    python3 tests/assets/test_images.py <t6mp_msstore exe> <zone dir> [--rust <t6zone binary>]

base.ipak is read from R2 by range (its 371 KiB index, then the sampled parts).
"""
import collections
import concurrent.futures
import json
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'assets'))
sys.path.insert(0, str(ROOT / 'tools' / 'assets' / 'loaders'))
sys.path.insert(0, str(ROOT / 'tests' / 'assets'))
import fastfile  # noqa: E402
import image  # noqa: E402
import ipak  # noqa: E402
import iwi  # noqa: E402
import load  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402
from view import View  # noqa: E402

PACK = 'https://r2.houseofkublai.com/bo2/DUMP/zone/all/base.ipak'
BUDGET = 48 << 20      # bytes of parts the sample may read


def main():
    args = sys.argv[1:]
    rust = None
    if '--rust' in args:
        i = args.index('--rust')
        rust = args[i + 1]
        del args[i:i + 2]
    exe, dest = args[0], Path(args[1])
    backing = load.image(exe)
    pak = ipak.IPak(PACK)
    failed = 0
    parts = {}          # key -> (image name, width, height, depth, mapType)
    for key, sha in ZONES.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        v = View(load.ZoneLoad(data, backing).run())
        kinds, missing, bad_in_zone = collections.Counter(), [], []
        for name, hs in v.images_by_name().items():
            d = v.asset('image', hs[0], 2)
            ld = v.load_def(hs[0])
            k = image.kind(d, ld)
            kinds[k] += 1
            if k == 'in-zone':
                try:
                    image.in_zone(d, ld)
                except image.ImageError as e:
                    bad_in_zone.append(str(e))
            if k == 'streamed':
                pk = ipak.IPak.key(d['hash'], d['streamedParts'][0]['hash'])
                if d['streamedPartCount'] != 1 or pk not in pak.index:
                    missing.append(name)
                parts[pk] = (name, d['width'], d['height'], d['depth'], d['mapType'])
        bad = bool(missing) or bool(bad_in_zone) or kinds['none'] > 0
        if rust:
            out = subprocess.run([rust, 'images', exe, str(path)], capture_output=True, text=True)
            want = []
            for name in sorted(v.images_by_name()):
                h = v.images_by_name()[name][0]
                d, ld = v.asset('image', h, 2), v.load_def(h)
                k = image.kind(d, ld)
                key = (f'{ipak.IPak.key(d["hash"], d["streamedParts"][0]["hash"]):016X}' if k == 'streamed'
                       else f'{ld["format"]:02X} {ld["resource_size"]} {zlib.crc32(ld["data"]):08X}' if k == 'in-zone'
                       else '')
                want.append(f'{name}\t{k}\t{key}')
            if out.returncode or out.stdout.splitlines() != want:
                print(f'FAIL {path.name}: t6zone images differs from image.py {out.stderr.strip()[-200:]}')
                bad = True
        print(f'{"FAIL" if bad else "ok  "} {path.name}: {dict(kinds)}'
              + (f'; parts not in the pack: {missing[:5]}' if missing else '')
              + (f'; in-zone images that do not fit: {bad_in_zone[:5]}' if bad_in_zone else ''))
        failed += bad
    # the sample: a fixed 1/16 of the parts by key (Fibonacci hashing), the 16 smallest and the largest
    by_size = sorted(parts, key=lambda k: pak.index[k][1] & 0xFFFFFFF)
    sample = sorted(set(by_size[:16] + by_size[-1:] +
                        [k for k in parts if ((k * 0x9E3779B97F4A7C15) & 0xFFFFFFFFFFFFFFFF) >> 60 == 0]))
    spent = sum(pak.index[k][1] & 0xFFFFFFF for k in sample)
    if spent > BUDGET:
        print(f'FAIL the sample is {spent >> 20} MiB, over the {BUDGET >> 20} MiB budget')
        sys.exit(1)
    with concurrent.futures.ThreadPoolExecutor(8) as ex:
        raws = dict(zip(sample, ex.map(pak.raw_part, sample)))
    results, seen_kind = {}, collections.Counter()
    for k in sample:
        name, w, h, d, map_type = parts[k]
        raw = raws[k]
        try:
            data = ipak.decode_part(raw)
            info = iwi.parse(data)
            if (info['width'], info['height'], info['depth']) != (w, h, d):
                raise ValueError(f'IWI {info["width"]}x{info["height"]}x{info["depth"]}, image {w}x{h}x{d}')
            if (info['faces'] == 6) != (map_type == 5):
                raise ValueError(f'{info["faces"]} faces, mapType {map_type}')
            results[k] = (zlib.crc32(data), len(data), info)
            seen_kind[(iwi.DXGI_NAMES[info['dxgi']], info['faces'], f'{info["flags"]:#x}')] += 1
        except (ValueError, ipak.IPakError) as e:
            print(f'FAIL {name} ({k:016X}): {e}')
            failed += 1
    print(f'sample: {len(sample)} parts, {spent >> 20} MiB; {len(seen_kind)} kinds (format, faces, flags)')
    if rust:
        with tempfile.TemporaryDirectory() as tmp:
            files = []
            for k in results:
                p = Path(tmp) / f'{k:016X}.part'
                p.write_bytes(raws[k])
                files.append(str(p))
            out = subprocess.run([rust, 'part', *files], capture_output=True, text=True)
            bad = 0
            for line in out.stdout.splitlines():
                r = json.loads(line)
                k = int(Path(r['file']).stem, 16)
                crc, size, info = results[k]
                want = [[m['level'], m['face'], m['width'], m['height'], m['offset'], m['size']] for m in info['mips']]
                if 'error' in r or r['crc'] != crc or r['size'] != size or r['mips'] != want:
                    bad += 1
                    print(f'FAIL Rust {parts[k][0]}: {r.get("error") or "differs"}')
            if out.returncode or len(out.stdout.splitlines()) != len(results):
                bad += 1
                print(f'FAIL t6zone part: {out.stderr.strip()[-300:]}')
            print(f'{"FAIL" if bad else "ok  "} Rust: {len(results)} parts' + ('' if bad else ' identical'))
            failed += bad > 0
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
