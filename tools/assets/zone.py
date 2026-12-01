#!/usr/bin/env python3
"""Reader for the start of a T6 Store zone (the data inside a fastfile): the XFile header, the XAssetList, its script
strings and the asset entries. docs/assets/zones.md has the layout and where each rule comes from.

The Store build is x64 and so are its zones: pointers take 8 bytes. A pointer the loader fills from the stream is
stored as 0xFFFFFFFF (inline: the data follows) or 0xFFFFFFFE (inline, and recorded for later references), zero-extended
to 64 bits; 0 is null; any other value refers to data already loaded.

Usage:  zone.py ZONE.ff     prints the header counts and the number of assets of each type
"""
import collections
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fastfile  # noqa: E402

# g_assetNames (Store MP 1408E7DE0, server 00D98B98): XAssetType order.
ASSET_TYPES = [
    "xmodelpieces", "physpreset", "physconstraints", "destructibledef", "xanim", "xmodel", "material", "techset",
    "image", "sound", "sound_patch", "col_map_sp", "col_map_mp", "com_map", "game_map_sp", "game_map_mp", "map_ents",
    "gfx_map", "lightdef", "ui_map", "font", "fonticon", "menufile", "menu", "localize", "weapon", "weapondef",
    "weaponvariant", "weaponfull", "attachment", "attachmentunique", "weaponcamo", "snddriverglobals", "fx",
    "impactfx", "aitype", "mptype", "mpbody", "mphead", "character", "xmodelalias", "rawfile", "stringtable",
    "leaderboarddef", "xGlobals", "ddl", "glasses", "emblemset", "scriptparsetree", "keyvaluepairs", "vehicle",
    "memoryblock", "addon_map_ents", "tracer", "skinnedverts", "qdb", "slug", "footsteptable", "footstepfxtable",
    "zbarrier",
]
PTR_INLINE = 0xFFFFFFFF
PTR_INLINE_SHARED = 0xFFFFFFFE
XASSETLIST = struct.Struct("<I4xQI4xQI4xQ")  # stringList {count, strings}, dependCount, depends, assetCount, assets
XASSET = struct.Struct("<I4xQ")               # type, header (the 4 padding bytes are left uninitialised: 0xCDCDCDCD)


class ZoneError(ValueError):
    pass


def _strings(data: bytes, pos: int, count: int, pointer: int) -> tuple[list[str | None], int]:
    if pointer == 0:
        return [], pos
    if pointer not in (PTR_INLINE, PTR_INLINE_SHARED):
        raise ZoneError(f"string array pointer {pointer:#x} is not inline")
    pointers = struct.unpack_from(f"<{count}Q", data, pos)
    pos += 8 * count
    out = []
    for p in pointers:
        if p in (PTR_INLINE, PTR_INLINE_SHARED):
            end = data.index(b"\0", pos)
            out.append(data[pos:end].decode("latin-1"))
            pos = end + 1
        elif p == 0:
            out.append(None)
        else:
            raise ZoneError(f"string pointer {p:#x} is not inline")
    return out, pos


def read_asset_list(data: bytes) -> dict:
    """Parse the XAssetList that follows the XFile header in zone data from fastfile.read_zone."""
    pos = fastfile.XFILE_SIZE
    string_count, strings, depend_count, depends, asset_count, assets = XASSETLIST.unpack_from(data, pos)
    pos += XASSETLIST.size
    script_strings, pos = _strings(data, pos, string_count, strings)
    dependencies, pos = _strings(data, pos, depend_count, depends)
    if assets not in (PTR_INLINE, PTR_INLINE_SHARED):
        raise ZoneError(f"asset array pointer {assets:#x} is not inline")
    entries = []
    for i in range(asset_count):  # measured: the array follows the strings with no alignment
        kind, header = XASSET.unpack_from(data, pos + XASSET.size * i)
        if kind >= len(ASSET_TYPES) or header >> 32:
            raise ZoneError(f"asset {i}: type {kind}, header {header:#x}")
        entries.append((ASSET_TYPES[kind], header))
    pos += XASSET.size * asset_count
    return {"scriptStrings": script_strings, "depends": dependencies, "assets": entries, "assetsEnd": pos}


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    with open(argv[1], "rb") as f:
        _, data = fastfile.read_zone(f)
    zone = read_asset_list(data)
    counts = collections.Counter(kind for kind, _ in zone["assets"])
    print(f"{argv[1]}: {len(zone['scriptStrings'])} script strings, {len(zone['depends'])} depends, "
          f"{len(zone['assets'])} assets")
    for kind, n in counts.most_common():
        print(f"  {n:6d}  {kind}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
