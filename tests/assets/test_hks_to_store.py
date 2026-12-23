#!/usr/bin/env python3
"""tools/assets/hks_to_store.py on every compiled menu script that Steam's zones below and the Store's both hold.

    python tests/assets/test_hks_to_store.py <download dir>

A converted script must be the Store's byte for byte. The ones counted as changed are menus the Store build has a
newer version of (the options, the main menu...)."""
import io
import struct
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[2] / 'tools' / 'assets')]
import fastfile  # noqa: E402
import fastfile_encrypted  # noqa: E402
import hks_to_store as H  # noqa: E402
from test_script_to_store import fetch  # noqa: E402

# zone: sha256 of Steam's and the Store's file, scripts that are equal, scripts whose source changed
ZONES = {
    'patch_zm': (
        'f5a27345a61de5fabd735f45f05b127e95ad9a488619bd7fbc96ac14c5ab4d47',
        'b481885be2492c0753c42df1a1e315ce0845f9cdd488b66c9b4a8c6a8c352b6a', 288, 8),
    'patch_mp': (
        '459077cda8e4a1457f7ee7d8f6c5e0abf30f41767a21ff6744df6a4307cbce1e',
        '959e0651e39f1d9f10fde973ef2c724a24430c99553caceaa5fcb036f2961ec3', 321, 5),
    'patch_ui_zm': (
        'afae792355a5a8e54c273645c418712223e37a945daaa3136f27c03131b780dd',
        '921b5c773496979d82605152d2ed5263d77001b66e6a659a959eb9a95c64617d', 41, 7),
}


def scripts(zone, pointer):
    """name -> compiled Lua. In a zone each follows its name, and that its RawFile."""
    out, at = {}, zone.find(H.MAGIC)
    while at >= 0:
        name = zone.rindex(b'\xff', 0, at) + pointer - 3     # the pointer before it is FFFFFFFF, "in place"
        length = struct.unpack_from('<I', zone, name - 2 * pointer)[0]
        assert length > len(H.HEADER), f'no RawFile in front of the script at {at:X}'
        out[zone[name:at - 1].decode('ascii')] = zone[at:at + length]
        at = zone.find(H.MAGIC, at + length)
    return out


def main(folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    total = 0
    for name, (steam_sha, store_sha, expected, changed) in ZONES.items():
        steam = fetch(f'zone/all/{name}.ff', steam_sha, folder / f'steam_{name}.ff')
        store = fetch(f'DUMP/zone/all/{name}.ff', store_sha, folder / f'store_{name}.ff')
        ours = scripts(fastfile_encrypted.read_zone(steam, name)['data'], 4)
        theirs = scripts(bytes(fastfile.read_zone(io.BytesIO(store))[1]), 8)
        different = [path for path, data in ours.items() if path in theirs and H.convert(data) != theirs[path]]
        equal = sum(path in theirs for path in ours) - len(different)
        print(f'{name}: {equal} scripts equal, {len(different)} changed')
        assert (equal, len(different)) == (expected, changed), different
        total += equal
    print(f'menu Lua to Store: {total} scripts equal to the Store\'s')


if __name__ == '__main__':
    main(sys.argv[1])
