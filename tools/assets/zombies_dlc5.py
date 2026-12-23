#!/usr/bin/env python3
"""The unreleased Zombies maps, from the community PC port's files to files the enhanced Store build loads.

    zombies_dlc5.py <game folder> <port folder> [map...] [--out <folder>]

The game's folder is the Store build's, with t6mp.exe (whose loaders do the converting) and, in zone/all, patch_zm.ff,
zm_transit.ff and so_zclassic_zm_transit.ff. The port's folder holds PLUTO_T6 and BO2 as its "Beta 2" installs them.
Without map names every map in the port's folder is done. The files go into the game's folder, or with --out into another one laid out the same. None of the game's own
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
import struct
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent / d) for d in ('.', 'loaders')]
import fastfile  # noqa: E402
import load  # noqa: E402
import store_assets  # noqa: E402
import x86_to_store  # noqa: E402
import zombies_dlc5_scripts  # noqa: E402

PACK, PACK_ZONE = 'mod_load', 'dlc5_load_zm'
IMAGE_LIST_BLOCK = 5            # XFILE_BLOCK_VIRTUAL
# Assets the maps expect in the zones that are always loaded, where Steam's common_zm has them, and the Store zone that
# has them (store_assets.py). Without them the maps' light rays, flares and zombies' eyes are plain white.
SHARED = {
    'zm_transit': [
        ('techset', 'effect_737e1je4'), ('image', 'fxt_light_flare2'), ('image', 'fxt_fx_distortion_heat'),
        ('material', 'gfx_fxt_fx_distortion_heat'), ('material', 'mc/mtl_weapon_camo_zmb_dlc4_alt_3')],
    'so_zclassic_zm_transit': [
        ('material', 'gfx_fxt_light_flare2_eo2'), ('fx', 'env/dirt/fx_dust_impact_plume_small')],
}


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


def hash_key(text):
    """The game's hash of a KeyValuePairs' key or zone name."""
    total = sum((0x77 + i) * ord(c) for i, c in enumerate(text.lower()))
    return total ^ (total ^ total >> 10) >> 10


def rename_images(zone):
    """The list of image files the pack's x86 zone names (a KeyValuePairs, its last asset) under the name the game loads
    the zone by, since it looks the list up by that. The files keep their names."""
    old, new = PACK.encode() + b'\0', PACK_ZONE.encode() + b'\0'
    at = zone.index(struct.pack('<I', 0xFFFFFFFF) + old)        # the list's last pointer, "in place", then its name
    count = struct.unpack_from('<I', zone, at - 4)[0]
    pairs = at + 4 + len(old)
    end = pairs + 12 * count
    if end + count * len(old) != len(zone):
        raise ValueError(f'the list of image files is not what the zone ends with: {end:X}, {len(zone):X}')
    out = bytearray(zone[:at + 4] + new + zone[pairs:])
    for i in range(count):
        entry = at + 4 + len(new) + 12 * i + 4
        assert struct.unpack_from('<I', out, entry)[0] == hash_key(PACK)
        struct.pack_into('<I', out, entry, hash_key(PACK_ZONE))
    grown = (len(new) + 3 & ~3) - (len(old) + 3 & ~3)
    for field, more in ((0, len(new) - len(old)), (8 + 4 * IMAGE_LIST_BLOCK, grown)):       # XFile: size, blockSize[8]
        struct.pack_into('<I', out, field, struct.unpack_from('<I', out, field)[0] + more)
    return bytes(out)


def shared_assets(game, backing):
    """What x86_to_store.Converter's `copies` takes: SHARED, from the game's zones."""
    out = []
    for name, assets in SHARED.items():
        with (game / 'zone' / 'all' / f'{name}.ff').open('rb') as file:
            source = store_assets.Source(bytes(fastfile.read_zone(file)[1]), backing).run()
        out += [(kind, asset, source) for kind, asset in assets]
    return out


def convert(game, port, source, target):
    edits = added = change = None
    copies, backing = (), load.image(game / 't6mp.exe')
    if source.stem.startswith('zm_'):
        patch = game / 'zone' / 'all' / zombies_dlc5_scripts.PATCH
        scripts = zombies_dlc5_scripts.MapScripts(port, source.stem, source, patch)
        edits, added = scripts.edits, scripts.added
        print(f'{source.stem}: {len(scripts.compiled)} scripts compiled', flush=True)
    elif source.stem == PACK:
        edits = zombies_dlc5_scripts.pack_edits(source, game / 'zone' / 'all' / zombies_dlc5_scripts.PATCH)
        copies, change = shared_assets(game, backing), rename_images
    zone = x86_to_store.convert(source.read_bytes(), source.stem, backing, edits, added, copies, change)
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
    needed = [game / 't6mp.exe'] + [game / 'zone' / 'all' / f'{n}.ff' for n in ('patch_zm', *SHARED)]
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
