#!/usr/bin/env python3
"""Download the dedicated servers' files of 2013-03-11 (PC, PS3, Wii U, Xbox 360): docs/assets/server-files.md.

    python3 tools/fetch_server_files.py --list [PATTERN...]      what there is (a pattern matches the path, as in a shell)
    python3 tools/fetch_server_files.py PATTERN... [--dest DIR]  download it, into originals/server-files unless told
    python3 tools/fetch_server_files.py wads                     every online WAD (4.6 MB); ffotd: every hotfix zone

docs/assets/server-files.tsv is the inventory. Every file's size is checked, and the WADs' and hotfix zones' sha256.
"""
import csv
import fnmatch
import hashlib
import sys
import tomllib
import urllib.parse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import download

ROOT = Path(__file__).resolve().parents[1]
PREFIX = "bo2/exes/Call of Duty - Black Ops 2 (Server Files) [2013-03-11]/"
GROUPS = {"wads": "*/wads/*.wad", "ffotd": "*ffotd*.ff"}


def inventory():
    with open(ROOT / "docs" / "assets" / "server-files.tsv", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def problem(path, row):
    """What is wrong with the file at path, or None."""
    if not path.is_file():
        return "missing"
    if path.stat().st_size != int(row["size"]):
        return f"{path.stat().st_size} bytes, not {row['size']}"
    if row["sha256"] != "-" and hashlib.sha256(path.read_bytes()).hexdigest() != row["sha256"]:
        return "sha256 mismatch"
    return None


def main(argv):
    dest = ROOT / "originals" / "server-files"
    if "--dest" in argv:
        i = argv.index("--dest")
        dest = Path(argv[i + 1])
        del argv[i:i + 2]
    listing = "--list" in argv
    patterns = [GROUPS.get(a, a) for a in argv if a != "--list"]
    if not patterns and not listing:
        sys.exit(__doc__)
    rows = [r for r in inventory() if not patterns or any(fnmatch.fnmatchcase(r["path"], p) for p in patterns)]
    if not rows:
        sys.exit("nothing in docs/assets/server-files.tsv matches")
    if listing:
        for r in rows:
            print(f"{int(r['size']):>12,}  {r['path']}")
        return
    base = tomllib.loads((ROOT / "target.toml").read_text())["r2_public"]

    def fetch(row):
        path = dest / row["path"]
        if problem(path, row):
            path.parent.mkdir(parents=True, exist_ok=True)
            download.save(base + urllib.parse.quote(PREFIX + row["path"]), path)
        return row["path"], problem(path, row)

    with ThreadPoolExecutor(8) as pool:
        bad = [(p, why) for p, why in pool.map(fetch, rows) if why]
    for p, why in bad:
        print(f"{p}: {why}", file=sys.stderr)
    if bad:
        sys.exit(1)
    print(f"{len(rows)} files, {sum(int(r['size']) for r in rows):,} bytes in {dest}")


if __name__ == "__main__":
    main(sys.argv[1:])
