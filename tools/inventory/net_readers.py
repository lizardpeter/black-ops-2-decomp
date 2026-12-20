#!/usr/bin/env python3
"""Every function that reads a network message, and the shapes that make a reader dangerous: the audit list behind
docs/security.md.

    python3 tools/inventory/net_readers.py [--build CoDMPServer_PC]
    -> analysis/<build>/netread/functions.tsv  one row per function that calls a message reader
       analysis/<build>/netread/sites.tsv      one row per line with a risky shape

The server PDB build's pseudocode is read (analysis/<build>/pseudocode/<dir>/<file>.c, one function per
`// <VA>  <name>  (<file>:<line>)` header). A reader is a call to MSG_Read*, LobbyMsg_Read*, bdByteBuffer::read* or
bdBitBuffer::read*; the primitives themselves (the functions named so) are listed but marked `primitive`. A line is a
risky shape, by kind:

  assert    Assert_MyHandler / an assert expression: in the Store build these are compiled out, so a bound that is only
            an assert is no bound
  copy      memcpy, memmove, strcpy, strncpy, I_strncpyz, MSG_ReadData, readBlob or MSG_ReadString into a buffer
  index     an array index or pointer offset by a variable on a line after it was read from the message
  loop      a for/while/do loop whose bound or condition uses a value read from the message (or MSG_ReadBit itself)

Each function is joined to records/: its Store MP and ZM addresses (names.tsv, by name) and the patches whose
functions name it (patches.tsv). This is a text search over decompiled code: a row is a lead to read, not a
confirmed bug; docs/security.md says which were read and what they do. The tables are regenerated, never edited.
"""
import argparse
import csv
import re
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEADER = re.compile(r"^// ([0-9A-F]{8})  (\S+)  \(([^:]+):(\d+)\)")
STRING = re.compile(r'"(?:[^"\\]|\\.)*"')
READER = re.compile(r"\b(MSG_Read\w*|LobbyMsg_Read\w*|bdByteBuffer::read\w*|bdBitBuffer::read\w*)\s*\(")
ASSIGN = re.compile(r"(\b[A-Za-z_]\w*(?:\.\w+|->\w+|\[[^\]]*\])*)\s*=\s*(?:\([^()]*\)\s*)*[^=;]*?" + READER.pattern)
OUTARG = re.compile(r"(?:bdByteBuffer|bdBitBuffer)::read\w*\s*\([^,]*,\s*&?\(?([A-Za-z_]\w*)")
COPY = re.compile(r"\b(memcpy|memmove|strcpy|strncpy|I_strncpyz|MSG_ReadData|MSG_ReadString\w*|"
                  r"bdByteBuffer::readBlob|bdByteBuffer::readString|bdByteBuffer::readAndAllocateBlob)\s*\(")
ASSERT = re.compile(r"\bAssert_MyHandler\b|\b__assert\b|\bassert\s*\(")
LOOP = re.compile(r"^\s*(?:for|while|do)\b|\}\s*while\s*\(")
PRIMITIVE = re.compile(r"^(MSG_Read|LobbyMsg_Read|bdByteBuffer::read|bdBitBuffer::read|MSG_ReadBits|MSG_ReadDelta)")


def functions(build):
    for path in sorted((ROOT / "analysis" / build / "pseudocode").rglob("*.c")):
        cur = None
        for line in path.read_text(errors="replace").splitlines():
            h = HEADER.match(line)
            if h:
                if cur:
                    yield cur
                cur = {"va": h[1], "name": h[2], "file": h[3], "line": int(h[4]), "body": []}
            elif cur:
                cur["body"].append(line)
        if cur:
            yield cur


def names():
    by_name = defaultdict(dict)
    with open(ROOT / "records/names.tsv", newline="") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            if r["build"] in ("t6mp_msstore", "t6zm_msstore"):
                by_name[r["name"]].setdefault(r["build"], r["va"])
    return by_name


def patches():
    out = defaultdict(list)
    with open(ROOT / "records/patches.tsv", newline="") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            for n in set(re.findall(r"[A-Za-z_]\w+", r["functions"])):
                out[n].append(r["id"])
    return out


def scan(fn):
    read_vars, sites, counts = set(), [], defaultdict(int)
    for i, raw in enumerate(fn["body"]):
        line = STRING.sub('""', raw)
        readers = READER.findall(line)
        for r in readers:
            counts["reads"] += 1
        kinds = []
        if ASSERT.search(line):
            kinds.append("assert")
        if COPY.search(line):
            kinds.append("copy")
        used = [v for v in read_vars if re.search(r"\b" + re.escape(v) + r"\b", line)]
        if used and re.search(r"\[[^\]]*\b(" + "|".join(map(re.escape, used)) + r")\b[^\]]*\]", line):
            kinds.append("index")
        if LOOP.search(line) and (used or "MSG_ReadBit(" in line):
            kinds.append("loop")
        for k in kinds:
            counts[k] += 1
            sites.append((k, i + 1, raw.strip()[:200]))
        for m in ASSIGN.finditer(line):
            read_vars.add(re.split(r"[.\[-]", m[1])[0])
        for m in OUTARG.finditer(line):
            read_vars.add(m[1])
    return counts, sites


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", default="CoDMPServer_PC")
    a = ap.parse_args()
    out = ROOT / "analysis" / a.build / "netread"
    out.mkdir(parents=True, exist_ok=True)
    store, fixed = names(), patches()
    rows, site_rows = [], []
    for fn in functions(a.build):
        counts, sites = scan(fn)
        if not counts["reads"]:
            continue
        s = store.get(fn["name"], {})
        rows.append([fn["va"], fn["name"], fn["file"], fn["line"], "primitive" if PRIMITIVE.match(fn["name"]) else "",
                     counts["reads"], counts["assert"], counts["copy"], counts["index"], counts["loop"],
                     s.get("t6mp_msstore", ""), s.get("t6zm_msstore", ""), " ".join(sorted(set(fixed.get(fn["name"], []))))])
        for k, ln, text in sites:
            site_rows.append([fn["va"], fn["name"], k, ln, text])
    rows.sort(key=lambda r: (r[2], r[3]))
    with open(out / "functions.tsv", "w", newline="") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(["va", "name", "file", "line", "role", "reads", "assert", "copy", "index", "loop",
                    "store_mp", "store_zm", "patches"])
        w.writerows(rows)
    with open(out / "sites.tsv", "w", newline="") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(["va", "function", "kind", "body_line", "text"])
        w.writerows(site_rows)
    readers = [r for r in rows if not r[4]]
    print(f"{len(rows)} functions read messages ({len(readers)} not primitives), {len(site_rows)} risky lines; "
          f"{sum(1 for r in readers if r[12])} already patched")


if __name__ == "__main__":
    main()
