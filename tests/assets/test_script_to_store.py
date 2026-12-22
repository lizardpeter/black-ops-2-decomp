#!/usr/bin/env python3
"""tools/assets/script_to_store.py on every compiled script that Steam's zones below and the Store's both hold.

    python tests/assets/test_script_to_store.py <download dir>

A converted script must be the Store's byte for byte, but for two things: the source checksum, which is new in every
build of the game, and the padding between operands and functions, where the compiler left what was in its memory.
Function checksums cover the padding inside a function, so the Store's script is written again with empty padding
first, and that must change nothing else. The scripts counted as changed are ones whose source changed."""
import hashlib
import io
import struct
import sys
import urllib.request
import zlib
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parents[2] / 'tools' / 'assets')]
import fastfile  # noqa: E402
import fastfile_encrypted  # noqa: E402
import script_to_store as S  # noqa: E402

R2 = 'https://r2.houseofkublai.com/bo2/'
# zone: sha256 of Steam's and the Store's file, scripts that are equal, scripts whose source changed
ZONES = {
    'so_zclassic_zm_transit': (
        '71caae49a03d72812563063b3921252d1618cb4ff55b0337a5e5918c88847040',
        'dc38b70e7a0162bbfe65c6f320fef09d53182e2cb28b31f9d3a5323778b18070', 39, 0),
    'zm_transit_patch': (
        '71668a58dd0aa278f6cf47a5a579588c92279b6d98e7d61dbc345c0dde1f4d5b',
        'c996173a4f7cc73b49fd2a3185183f6322b303130ad6c52d2134304e0245f111', 95, 0),
    'patch_zm': (
        'f5a27345a61de5fabd735f45f05b127e95ad9a488619bd7fbc96ac14c5ab4d47',
        'b481885be2492c0753c42df1a1e315ce0845f9cdd488b66c9b4a8c6a8c352b6a', 197, 2),
    'patch_mp': (
        '459077cda8e4a1457f7ee7d8f6c5e0abf30f41767a21ff6744df6a4307cbce1e',
        '959e0651e39f1d9f10fde973ef2c724a24430c99553caceaa5fcb036f2961ec3', 272, 1),
}


def fetch(key, sha, path):
    if not path.exists():
        request = urllib.request.Request(R2 + key, headers={'User-Agent': 'black-ops-2-decomp/test'})
        with urllib.request.urlopen(request) as r:
            path.write_bytes(r.read())
    data = path.read_bytes()
    assert hashlib.sha256(data).hexdigest() == sha, f'{key}: sha256 {hashlib.sha256(data).hexdigest()}'
    return data


def scripts(zone, pointer):
    """name -> compiled script. In a zone each follows its name, and that its ScriptParseTree."""
    out, at = {}, zone.find(S.MAGIC)
    while at >= 0:
        name = zone.rindex(b'\xff', 0, at) + pointer - 3     # the pointer before it is FFFFFFFF, "in place"
        length = struct.unpack_from('<I', zone, name - 2 * pointer)[0]
        assert length >= S.HEADER.size, f'no ScriptParseTree in front of the script at {at:X}'
        out[zone[name:at - 1].decode('ascii')] = zone[at:at + length]
        at = zone.find(S.MAGIC, at + length)
    return out


def without_padding(data):
    """A Store script with empty padding, and proof that only padding and checksums differ from what it was."""
    clean = S.convert(data, 'store', 'store')
    script = S.Script(data)
    kept = bytearray(b'\1' * len(data))
    kept[script.cseg_offset:script.cseg_offset + script.cseg_size] = bytes(script.cseg_size)
    for i in range(script.exports_count):
        kept[script.exports_offset + 12 * i:script.exports_offset + 12 * i + 4] = bytes(4)
    sizes = {'byte': 1, 'short': 2, 'jump': 2, 'word': 4, 'switch': 4, 'vector': 12, 'address': 8}
    for _, code in S.functions(script, 8):
        for at, kind, operands, _ in code:
            spans = [(at, 1)]
            if kind in sizes:
                spans.append((operands[0], sizes[kind]))
            elif kind:
                first, rest = {'call': (1, 8), 'locals': (1, 2), 'cases': (4, 8)}[kind]
                spans += [(operands[0], first)] + [(o, rest) for o in operands[1:]]
            for start, size in spans:
                kept[start:start + size] = b'\1' * size
    assert len(clean) == len(data)
    assert all(a == b for a, b, k in zip(clean, data, kept) if k), 'more than padding changed'
    return clean


def main(folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    total = functions = 0
    for name, (steam_sha, store_sha, expected, changed) in ZONES.items():
        steam = fetch(f'zone/all/{name}.ff', steam_sha, folder / f'steam_{name}.ff')
        store = fetch(f'DUMP/zone/all/{name}.ff', store_sha, folder / f'store_{name}.ff')
        ours = scripts(fastfile_encrypted.read_zone(steam, name)['data'], 4)
        theirs = scripts(fastfile.read_zone(io.BytesIO(store))[1], 8)
        equal, different = 0, []
        for path, data in ours.items():
            checksums = {address: checksum for checksum, address, *_ in S.Script(data).exports}
            for start, code in S.functions(S.Script(data), 4):
                assert zlib.crc32(data[start:code[-1][3]]) == checksums[start], f'{path}: function at {start:X}'
                functions += 1
            if path not in theirs:
                continue
            a, b = S.convert(data), without_padding(theirs[path])
            if a[:8] + a[12:] == b[:8] + b[12:]:
                equal += 1
            else:
                different.append(path)
        print(f'{name}: {equal} scripts equal, {len(different)} changed: {", ".join(different) or "none"}')
        assert (equal, len(different)) == (expected, changed)
        total += equal
    print(f'scripts to Store: {total} equal to the Store\'s; {functions} functions end where their checksums say')


if __name__ == '__main__':
    main(sys.argv[1])
