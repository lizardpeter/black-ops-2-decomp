#!/usr/bin/env python3
"""The unreleased Zombies maps, from the community PC port's files to files the enhanced Store build loads.

    zombies_dlc5.py <t6mp_msstore exe> <port folder> <output folder> [map...]

The port's folder holds PLUTO_T6 and BO2 as its "Beta 2" installs them. The output folder is laid out as the game's:
copy what is in it over the game's folder, or give the game's folder itself. Without map names every map in the port's
folder is done. Needs pycryptodome. Files already there are written again.

    PLUTO_T6/mods/dlc5/mod_load.ff            -> zone/all/dlc5_load_zm.ff     (converted, x86_to_store.py)
    PLUTO_T6/usermaps/<map>/<map>.ff          -> zone/all/<map>.ff            (converted)
    PLUTO_T6/usermaps/<map>/en_<map>.ff       -> zone/english/en_<map>.ff     (converted)
    BO2/zone/all/mod_load.ipak, <map>.ipak    -> zone/all/                    (copied)
    BO2/sound/*                               -> sound/                       (copied, all maps')

The port's loose scripts (usermaps/<map>/scripts, raw) are left out: the game has nothing that loads them yet.
docs/enhanced-build.md, "The unreleased Zombies maps", has the rest.
"""
import multiprocessing
import shutil
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent / d) for d in ('.', 'loaders')]
import load  # noqa: E402
import x86_to_store  # noqa: E402

PACK, PACK_ZONE = 'mod_load', 'dlc5_load_zm'


def plan(port, maps):
    """[(source, target)] of the zones to convert and of the files to copy."""
    pluto, game = port / 'PLUTO_T6', port / 'BO2'
    zones = [(pluto / 'mods' / 'dlc5' / f'{PACK}.ff', f'zone/all/{PACK_ZONE}.ff')]
    copies = [(game / 'zone' / 'all' / f'{PACK}.ipak', f'zone/all/{PACK}.ipak')]
    for name in maps:
        zones += [(pluto / 'usermaps' / name / f'{name}.ff', f'zone/all/{name}.ff'),
                  (pluto / 'usermaps' / name / f'en_{name}.ff', f'zone/english/en_{name}.ff')]
        copies.append((game / 'zone' / 'all' / f'{name}.ipak', f'zone/all/{name}.ipak'))
    copies += [(f, f'sound/{f.name}') for f in sorted((game / 'sound').glob('*')) if f.suffix in ('.sabl', '.sabs')]
    return zones, copies


def convert(exe, source, target):
    zone = x86_to_store.convert(source.read_bytes(), source.stem, load.image(exe))
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(x86_to_store.write_fastfile(zone))


def main(argv):
    if len(argv) < 4:
        print(__doc__, file=sys.stderr)
        return 2
    exe, port, out = argv[1], Path(argv[2]), Path(argv[3])
    maps = argv[4:] or sorted(d.name for d in (port / 'PLUTO_T6' / 'usermaps').glob('zm_*'))
    zones, copies = plan(port, maps)
    missing = [str(f) for f, _ in zones + copies if not f.is_file()]
    if missing or not maps:
        print('not found:', *(missing or [port / 'PLUTO_T6' / 'usermaps' / 'zm_*']), sep='\n  ', file=sys.stderr)
        return 1
    for source, target in zones:
        # a process for each, since a map takes a few GB that Python does not give back
        job = multiprocessing.get_context('spawn').Process(target=convert, args=(exe, source, out / target))
        job.start()
        job.join()
        if job.exitcode:
            print(f'{source} was not converted', file=sys.stderr)
            return 1
        print(f'{target}: converted', flush=True)
    for source, target in copies:
        (out / target).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, out / target)
        print(f'{target}: copied', flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
