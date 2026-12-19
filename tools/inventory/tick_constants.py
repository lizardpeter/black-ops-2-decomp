#!/usr/bin/env python3
"""Where the server's code assumes its 50 ms frame (20 frames a second): the survey behind docs/tick-rate.md.

    python3 tools/inventory/tick_constants.py [--build CoDMPServer_PC]
    -> analysis/<build>/tick/sites.tsv      one row per source line that holds a frame-time constant
       analysis/<build>/tick/functions.tsv  one row per function with such a line, its counts by kind
       analysis/<build>/tick/files.tsv      the counts by source file and directory

The server PDB build's pseudocode is read (analysis/<build>/pseudocode/<dir>/<file>.c, one function per
`// <VA>  <name>  (<file>:<line>)` header), so every site has its original function and source file. String
literals are ignored. A line counts when it holds one of these, by kind:

  ms50     50 or 0x32 next to a time word (time, msec, frame, ms, residual, levelTime ...)
  sec005   0.05 as a float (a frame in seconds), anywhere
  hz20     20, 0x14 or 20.0 next to a time word (frames a second), or a division by 0xA0 (bytes a frame from bits a
           second at 20 frames)
  framenum level.framenum or another frame counter used as a clock

This is a text search over decompiled code: a site is a lead to read, not a confirmed dependency; the docs say which
were read and what they do. The tables are regenerated, never edited.
"""
import argparse
import csv
import re
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEADER = re.compile(r"^// ([0-9A-F]{8})  (\S+)  \(([^:]+):(\d+)\)")
STRING = re.compile(r'"(?:[^"\\]|\\.)*"')
TIME = re.compile(r"(?i)(time|msec|frame|residual|\bms\b|tick|interval|delay|duration|period|elapsed)")
KINDS = {
    "ms50": (re.compile(r"(?<![\w.])(0x32|50)(?![\w.])"), True),
    "sec005": (re.compile(r"(?<![\w.])0\.05(0*0*)?(?:\d*)(?![\d])|(?<![\w.])5e-0?2(?![\w])"), False),
    "hz20": (re.compile(r"(?<![\w.])(0x14|20|20\.0)(?![\w.])"), True),
    "bytes_a_frame": (re.compile(r"/ 0xa0(?![\w])"), False),
    "framenum": (re.compile(r"\bframenum\b|\bframeNum\b"), False),
}


def scan(build):
    base = ROOT / "analysis" / build / "pseudocode"
    sites = []
    for path in sorted(base.rglob("*.c")):
        rel = path.relative_to(base).as_posix()
        func = va = src = None
        for n, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
            m = HEADER.match(line)
            if m:
                va, func, src = m.group(1), m.group(2), m.group(3)
                continue
            if func is None or line.lstrip().startswith(("//", "/*")):
                continue
            code = STRING.sub('""', line)
            for kind, (pattern, needs_time) in KINDS.items():
                if pattern.search(code) and (not needs_time or TIME.search(code)):
                    sites.append({"va": va, "function": func, "file": src, "pseudocode": rel, "line": n,
                                  "kind": kind, "text": code.strip()[:200]})
    return sites


def write(rows, path, fields):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="") as f:
        w = csv.DictWriter(f, fields, delimiter="\t", lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", default="CoDMPServer_PC")
    args = ap.parse_args()
    sites = scan(args.build)
    out = ROOT / "analysis" / args.build / "tick"
    write(sites, out / "sites.tsv", ["va", "function", "file", "pseudocode", "line", "kind", "text"])
    kinds = list(KINDS)
    per_func = defaultdict(Counter)
    where = {}
    for s in sites:
        per_func[(s["va"], s["function"])][s["kind"]] += 1
        where[(s["va"], s["function"])] = s["file"]
    write([{"va": va, "function": fn, "file": where[(va, fn)], **{k: c[k] for k in kinds}, "total": sum(c.values())}
           for (va, fn), c in sorted(per_func.items(), key=lambda kv: (where[kv[0]], kv[0][0]))],
          out / "functions.tsv", ["va", "function", "file"] + kinds + ["total"])
    per_file = defaultdict(Counter)
    funcs_per_file = defaultdict(set)
    for s in sites:
        d = s["file"].split("/")[0] if "/" in s["file"] else "."
        for key in (s["file"], d + "/"):
            per_file[key][s["kind"]] += 1
            funcs_per_file[key].add(s["va"])
    write([{"file": f, "functions": len(funcs_per_file[f]), **{k: c[k] for k in kinds}, "total": sum(c.values())}
           for f, c in sorted(per_file.items())], out / "files.tsv", ["file", "functions"] + kinds + ["total"])
    print(f"{out}: {len(sites)} sites in {len(per_func)} functions")


if __name__ == "__main__":
    main()
