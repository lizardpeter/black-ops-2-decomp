#!/usr/bin/env python3
"""Intel's Xe Low Latency library, libxell.dll, and its licence, from Intel's own repository at one commit, checked by hash:

    python3 tools/fetch_xell.py <folder>

The Direct3D 12 renderer uses it on Intel GPUs when it is next to the game (enhanced/gfx_dx12/dx_latency.cpp). Intel's
licence lets it be passed on unchanged with the licence's text, so the two always go together; neither is in this repo."""
import hashlib
import sys
import urllib.request
from pathlib import Path

SOURCE = "https://raw.githubusercontent.com/intel/xess/de0fb9c1c510661c571164e1418ceca8101dab69/"
FILES = (("bin/libxell.dll", "libxell.dll", "d2030dcd694fda8f2ec7e044b13e6db8f0b56d4ba9113a5efad334e3f3ded8c7"),
         ("LICENSE.txt", "libxell-LICENSE.txt", "784be42c39a4a4d03cf85d88e15e59d75828fca773ce45b8dbfffbd7eaf208df"))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    for path, name, digest in FILES:
        target = out / name
        if target.is_file() and hashlib.sha256(target.read_bytes()).hexdigest() == digest:
            continue
        with urllib.request.urlopen(SOURCE + path, timeout=120) as reply:
            data = reply.read()
        if hashlib.sha256(data).hexdigest() != digest:
            sys.exit(f"{path}: not the file expected")
        target.write_bytes(data)
        print(f"{target}: {len(data)} bytes")


if __name__ == "__main__":
    main()
