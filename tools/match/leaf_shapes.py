#!/usr/bin/env python3
"""Find short Store MP functions whose entire body matches a known x64 shape.

Run python3 tools/match/leaf_shapes.py > /tmp/leaves.tsv from a checkout.
Uses the published inventory, no executable required. Each template includes
the return and is checked against the digest of the whole function. Offsets
are bytes from RCX. Load widths describe machine operations, not C++ types.

This is a review queue only. A caller must establish the prototype, object
layout, field meaning and actual return width before authoring source. An
identity move, for instance, does not distinguish pointers from integers.
"""
import csv
import hashlib
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
BUILD = "t6mp_msstore"


def rows(path):
    with (ROOT / path).open(encoding="utf-8", newline="") as stream:
        yield from csv.DictReader(stream, delimiter="\t")


def templates():
    yield bytes.fromhex("48 8b c1 c3"), "copy_rcx_to_rax", None
    yield bytes.fromhex("48 89 c8 c3"), "copy_rcx_to_rax", None
    yield bytes.fromhex("8b c1 c3"), "copy_ecx_to_eax", None
    # Only [rcx], [rcx+disp8] and [rcx+disp32], destination register 0.
    for opcode, shape in (
        ("48 8b", "load64"), ("8b", "load32"), ("0f b7", "load16_zext"),
        ("0f b6", "load8_zext"), ("0f bf", "load16_sext"),
        ("0f be", "load8_sext"), ("48 8d", "address"),
    ):
        prefix = bytes.fromhex(opcode)
        for offset in range(4096):
            if offset == 0:
                operand = b"\x01"
            elif offset < 128:
                operand = bytes((0x41, offset))
            else:
                operand = b"\x81" + offset.to_bytes(4, "little")
            yield prefix + operand + b"\xc3", shape, offset


def candidates():
    known = {row["va"] for row in rows("records/library.tsv") if row["build"] == BUILD}
    known.update(row["va"] for row in rows("records/functions.tsv")
                 if row["build"] == BUILD and row["status"] in
                 {"decompiled", "compiles", "matches", "integrated"})
    names = {row["va"]: row["name"] for row in rows("records/names.tsv")
             if row["build"] == BUILD and row["kind"] == "function"}
    patterns = {(len(code), hashlib.sha256(code).hexdigest()): (shape, offset)
                for code, shape, offset in templates()}
    for row in rows(f"analysis/{BUILD}/functions.tsv"):
        va = row["va"]
        if va in known or row["thunk_of"] or row["instructions"] != "2":
            continue
        match = patterns.get((int(row["size"]), row["bytes_sha256"]))
        if match:
            yield va, names.get(va, ""), *match


if __name__ == "__main__":
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(("va", "name", "shape", "offset"))
    writer.writerows(candidates())
