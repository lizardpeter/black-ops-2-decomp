#!/usr/bin/env python3
"""The unreleased Zombies maps, from the community PC port's files to files the enhanced Store build loads.

    zombies_dlc5.py <game folder> <port folder> [map...] [--out <folder>]

The game's folder is the Store build's, with t6mp.exe (whose loaders do the converting) and zone/all/patch_zm.ff. The
port's folder holds PLUTO_T6 and BO2 as its "Beta 2" installs them. Without map names every map in the port's folder is
done. The files go into the game's folder, or with --out into another one laid out the same. None of the game's own
files is changed. Needs pycryptodome.

    PLUTO_T6/mods/dlc5/mod_load.ff            -> zone/all/dlc5_load_zm.ff     (converted, x86_to_store.py)
    PLUTO_T6/usermaps/<map>/<map>.ff          -> zone/all/<map>.ff            (converted, with the scripts below)
    PLUTO_T6/usermaps/<map>/scripts, raw      -> in it                        (compiled, zombies_dlc5_scripts.py)
    PLUTO_T6/usermaps/<map>/en_<map>.ff       -> zone/english/en_<map>.ff     (converted)
    BO2/zone/all/mod_load.ipak, <map>.ipak    -> zone/all/                    (copied)
    BO2/sound/*                               -> sound/                       (copied, all maps')

The port's two loose menu scripts (raw/ui, raw/ui_mp) are left out. docs/enhanced-build.md, "The unreleased Zombies
maps", has the rest.
"""
import argparse
import multiprocessing
import shutil
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent / d) for d in ('.', 'loaders')]
import load  # noqa: E402
import x86_to_store  # noqa: E402
import zombies_dlc5_scripts  # noqa: E402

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


def convert(game, port, source, target):
    edits = added = None
    if source.stem.startswith('zm_'):
        patch = game / 'zone' / 'all' / zombies_dlc5_scripts.PATCH
        scripts = zombies_dlc5_scripts.MapScripts(port, source.stem, source, patch)
        edits, added = scripts.edits, scripts.added
        print(f'{source.stem}: {len(scripts.compiled)} scripts compiled', flush=True)
    zone = x86_to_store.convert(source.read_bytes(), source.stem, load.image(game / 't6mp.exe'), edits, added)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(x86_to_store.write_fastfile(zone))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('game', type=Path)
    parser.add_argument('port', type=Path)
    parser.add_argument('maps', nargs='*')
    parser.add_argument('--out', type=Path)
    args = parser.parse_args(argv)
    game, port, out = args.game, args.port, args.out or args.game
    maps = args.maps or sorted(d.name for d in (port / 'PLUTO_T6' / 'usermaps').glob('zm_*'))
    zones, copies = plan(port, maps)
    needed = [game / 't6mp.exe', game / 'zone' / 'all' / zombies_dlc5_scripts.PATCH]
    missing = [str(f) for f in needed + [f for f, _ in zones + copies] if not f.is_file()]
    if missing or not maps:
        print('not found:', *(missing or [port / 'PLUTO_T6' / 'usermaps' / 'zm_*']), sep='\n  ', file=sys.stderr)
        return 1
    for source, target in zones:
        # a process for each, since a map takes a few GB that Python does not give back
        job = multiprocessing.get_context('spawn').Process(target=convert, args=(game, port, source, out / target))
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
    sys.exit(main())
