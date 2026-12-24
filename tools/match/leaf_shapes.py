#!/usr/bin/env python3
"""Review short x64 Store MP functions, without changing source or records.

python3 tools/match/leaf_shapes.py > /tmp/leaves.tsv

Use the bytes in the published disassembly. Require contiguous instructions,
a full-body inventory digest match and an exact template including RET.
The offset is relative to RCX. Value is an immediate or a resolved RIP target,
not its contents. Widths describe machine operations only. Check callers for
the actual ABI, types and field meanings before writing any source.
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


def bodies(path, wanted):
    """Read only the requested functions, ignoring assembly annotations."""
    va = None
    with path.open(encoding="utf-8") as stream:
        for line in stream:
            if line.startswith("; "):
                fields = line.split()
                va = fields[1] if len(fields) > 1 and fields[1] in wanted else None
                if va:
                    address = int(va, 16)
                    parts = []
                continue
            if not va or not line.strip():
                continue
            fields = line.split()
            if len(fields) < 2 or fields[0] != f"{address:X}":
                va = None
                continue
            op = bytes.fromhex(fields[1])
            parts.append(op)
            address += len(op)
            row = wanted[va]
            if len(parts) == int(row["instructions"]):
                code = b"".join(parts)
                if len(code) == int(row["size"]) and hashlib.sha256(code).hexdigest() == row["bytes_sha256"]:
                    yield va, parts
                va = None


# ModR/M register 0 for reads, register 2 for stores from the second argument.
FIELDS = {
    "488B": ("load64", 0), "8B": ("load32", 0), "488D": ("address", 0),
    "0FB7": ("load16_zext", 0), "0FB6": ("load8_zext", 0),
    "0FBF": ("load16_sext", 0), "0FBE": ("load8_sext", 0),
    "F30F10": ("load_ss", 0), "F20F10": ("load_sd", 0),
    "4889": ("store_rdx", 2), "89": ("store_edx", 2),
    "6689": ("store_dx", 2), "88": ("store_dl", 2),
    "C7": ("store_imm32", 0), "C6": ("store_imm8", 0),
}


def field(op):
    for prefix, (shape, reg) in FIELDS.items():
        opcode = bytes.fromhex(prefix)
        if not op.startswith(opcode) or len(op) <= len(opcode):
            continue
        modrm = op[len(opcode)]
        mode = modrm >> 6
        if mode == 3 or (modrm & 0x3F) != ((reg << 3) | 1):
            continue
        size = (0, 1, 4)[mode]
        immediate = {"C7": 4, "C6": 1}.get(prefix, 0)
        tail = op[len(opcode) + 1:]
        if len(tail) == size + immediate:
            offset = int.from_bytes(tail[:size], "little", signed=True)
            value = int.from_bytes(tail[size:], "little") if immediate else None
            return shape, offset, value


def classify(va, parts):
    if len(parts) not in (2, 4) or parts[-1] != b"\xc3":
        return None
    op = parts[0]
    rest = parts[1:-1]
    if op.startswith(b"\x48\x8d\x05") and len(op) == 7:
        target = int(va, 16) + 7 + int.from_bytes(op[3:], "little", signed=True)
        if not rest:
            return "global_address", None, f"{target:X}"
        if rest == [b"\x48\x89\x02", b"\x48\x8b\xc2"]:
            return "write_address_to_rdx_return_rdx", None, f"{target:X}"
    if rest:
        return None
    if op in (b"\x48\x8b\xc1", b"\x48\x89\xc8"):
        return "copy_rcx_to_rax", None, None
    if op == b"\x8b\xc1":
        return "copy_ecx_to_eax", None, None
    if (op[0], len(op)) in ((0xB8, 5), (0xB0, 2)):
        return ("imm_eax" if op[0] == 0xB8 else "imm_al"), None, int.from_bytes(op[1:], "little")
    return field(op)


def candidates():
    known = {r["va"] for r in rows("records/library.tsv") if r["build"] == BUILD}
    known.update(r["va"] for r in rows("records/functions.tsv")
                 if r["build"] == BUILD and r["status"] in
                 {"decompiled", "compiles", "matches", "integrated"})
    names = {r["va"]: r["name"] for r in rows("records/names.tsv")
             if r["build"] == BUILD and r["kind"] == "function"}
    directory = ROOT / "analysis" / BUILD
    groups = {}
    for row in rows(directory / "functions.tsv"):
        va = row["va"]
        if va not in known and not row["thunk_of"] and row["instructions"] in {"2", "4"}:
            groups.setdefault(row["source"], {})[va] = row
    for source, wanted in sorted(groups.items()):
        for va, parts in bodies(directory / "disasm" / (source + ".asm"), wanted):
            match = classify(va, parts)
            if match:
                yield va, names.get(va, ""), *match


if __name__ == "__main__":
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(("va", "name", "shape", "offset", "value"))
    writer.writerows(candidates())
