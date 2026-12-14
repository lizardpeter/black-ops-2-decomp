#!/usr/bin/env python3
"""The compiled shaders of the Store zones, one file each, for the shader tests and the census.

    python3 tools/shaders/extract.py <zone-dir> <out-dir> [--build t6mp_msstore | t6zm_msstore]

Fetches the zones below from R2 into <zone-dir> unless they are already there (sha256 pinned), inflates them
(tools/assets/fastfile.py) and writes every DXBC container found in the zone data to <out-dir>/<vs|ps>_<sha1[:16]>.dxbc.
A shader is a `MaterialVertexShader` / `MaterialPixelShader` asset's program bytes (docs/assets/rendering.md); the
container's own total-size field gives its length, so they are found by their `DXBC` tag without walking the assets.
Identical shaders in several zones are written once.

The zones, per Store build: multiplayer's front end, common assets, one map, the post-processing code zone and the
patches; Zombies' code zones, common assets, UI and patches and its one map in R2, Tranzit (zm_transit). Add a zone
here (with its sha256) to widen the tests; every Store zone is in R2 under the same prefix.
"""
import hashlib
import struct
import sys
import tomllib
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "assets"))
import fastfile  # noqa: E402

PREFIX = "bo2/DUMP/zone/all/"
ZONES_MP = {
    "code_post_gfx_mp.ff": "9ab4ca29e3e858b47a67cea44dd6812ed47f5e7494b586b91dc4ad90c9acc55b",
    "code_pre_gfx_mp.ff": "ff9138ef0d9a17c82eb16f6c778b4ad7babb30a47f710efaca8585962beef405",
    "common_mp.ff": "acabaef2c60f2df6d601cec67bf097281b340d1d7092affad5878933b524783d",
    "common_patch_mp.ff": "35b780f11734643b25f4bfa7d7f98561966335539e9f41f10af4ad48ada54b9d",
    "frontend.ff": "331ab332fae6d17f1920c03b98c9fcdacce208d402c9a3ca10d753a2f133247e",
    "mp_hijacked.ff": "f9e8c374d0892770c622f14a0891a4427094fcbd27ff65874084aac83fa2f387",
    "patch_mp.ff": "959e0651e39f1d9f10fde973ef2c724a24430c99553caceaa5fcb036f2961ec3",
    "ui_mp.ff": "e80af6022c295b410a87eb0b92295edaa297aeec89b1994c0f22997cdfde4965",
}
ZONES_ZM = {
    "code_post_gfx_zm.ff": "f6064306d3d61370775aa8eb24d85af772baf2fa4532513653e8374404bea4d8",
    "code_pre_gfx_zm.ff": "7208f17adec3535f332bdfe245adfce82314fbb5a5109920d1281678c8b24bd8",
    "common_zm.ff": "140d4e72efce31224dc34f94edc6bc3cd370eb81e9ea1271b70c46b9677dadbe",
    "patch_zm.ff": "b481885be2492c0753c42df1a1e315ce0845f9cdd488b66c9b4a8c6a8c352b6a",
    "patch_ui_zm.ff": "921b5c773496979d82605152d2ed5263d77001b66e6a659a959eb9a95c64617d",
    "ui_zm.ff": "c2b0c13094c838e01acb687d00ff438995aee139de2309c99a3b028c841d94b3",
    "zm_transit.ff": "c27ac7ce9237992437e8040b7728d17e39c63baf619d2055a32272963935ea66",
}
ZONES_BY_BUILD = {"t6mp_msstore": ZONES_MP, "t6zm_msstore": ZONES_ZM}


def fetch(zone_dir: Path, name: str, sha256: str) -> Path:
    path = zone_dir / name
    if not path.exists():
        cfg = tomllib.loads((ROOT / "target.toml").read_text())
        url = cfg["r2_public"] + urllib.parse.quote(PREFIX + name)
        req = urllib.request.Request(url, headers={"User-Agent": "black-ops-2-decomp/fetch"})
        with urllib.request.urlopen(req) as r, open(path, "wb") as f:
            while chunk := r.read(1 << 20):
                f.write(chunk)
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while chunk := f.read(1 << 20):
            h.update(chunk)
    if h.hexdigest() != sha256:
        sys.exit(f"sha256 mismatch for {name}: {h.hexdigest()}")
    return path


def shaders(zone: bytes):
    """Every DXBC container in the zone data."""
    at = 0
    while (at := zone.find(b"DXBC", at)) >= 0:
        if at + 32 <= len(zone):
            version, size = struct.unpack_from("<II", zone, at + 20)
            if version == 1 and 32 < size <= len(zone) - at:
                yield zone[at:at + size]
                at += size
                continue
        at += 4


def main():
    zone_dir, out = Path(sys.argv[1]), Path(sys.argv[2])
    build = sys.argv[sys.argv.index("--build") + 1] if "--build" in sys.argv else "t6mp_msstore"
    ZONES = ZONES_BY_BUILD[build]
    zone_dir.mkdir(parents=True, exist_ok=True)
    out.mkdir(parents=True, exist_ok=True)
    seen = set()
    for name, sha256 in ZONES.items():
        with open(fetch(zone_dir, name, sha256), "rb") as f:
            _, data = fastfile.read_zone(f)
        found = 0
        for blob in shaders(data):
            found += 1
            digest = hashlib.sha1(blob).hexdigest()
            if digest in seen:
                continue
            seen.add(digest)
            count = struct.unpack_from("<I", blob, 28)[0]
            stage = "xx"
            for offset in struct.unpack_from(f"<{count}I", blob, 32):
                if blob[offset:offset + 4] in (b"SHDR", b"SHEX"):
                    stage = {0: "ps", 1: "vs"}.get(struct.unpack_from("<I", blob, offset + 8)[0] >> 16, "xx")
            (out / f"{stage}_{digest[:16]}.dxbc").write_bytes(blob)
        print(f"{name}: {found} shaders")
    print(f"{len(seen)} distinct shaders in {out}")


if __name__ == "__main__":
    main()
