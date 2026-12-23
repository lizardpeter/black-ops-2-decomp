#!/usr/bin/env python3
"""tools/assets/zombies_dlc5.py: the pack's list of image files under the zone's new name, on a made-up zone.

    python tests/assets/test_zombies_dlc5.py
"""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools' / 'assets'))
import zombies_dlc5 as Z  # noqa: E402

IN_PLACE = 0xFFFFFFFF
FILES = ['mod_load', 'map_load']
KEY = 0x1234567


def zone(name, key, body=b'other assets'):
    """A zone that ends with a KeyValuePairs: its name, count and pairs (key, zone name's hash, value), all in place."""
    text = name.encode() + b'\0'
    pairs = b''.join(struct.pack('<IIQ', KEY + i, key, IN_PLACE) for i in range(len(FILES)))
    rest = body + struct.pack('<QIIQ', IN_PLACE, len(FILES), 0, IN_PLACE) + text + pairs + b''.join(
        f.encode() + b'\0' for f in FILES)
    blocks = [0, 7, 0, 0, 0, 100 + (len(text) + 3 & ~3), 9, 0]
    return struct.pack('<II8I', len(rest), 5, *blocks) + rest


def main():
    # by hand: 'a' is 0x77 * 0x61 = 0x2D17, and 0x2D17 ^ (0x2D17 ^ 0xB) >> 10 = 0x2D1C
    assert Z.hash_key('a') == 0x2D1C and Z.hash_key('MOD_LOAD') == Z.hash_key('mod_load')
    old, new = zone('mod_load', Z.hash_key('mod_load')), zone('dlc5_load_zm', Z.hash_key('dlc5_load_zm'))
    assert Z.rename_images(old) == new
    try:
        Z.rename_images(old + b'more')
    except ValueError:
        pass
    else:
        raise AssertionError('a zone with something after the list was accepted')
    print('zombies_dlc5: the image list gets the zone\'s name')


if __name__ == '__main__':
    main()
