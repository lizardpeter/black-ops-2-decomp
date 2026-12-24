#!/usr/bin/env python3
"""Review short x64 Store MP functions, without changing source or records.

python3 tools/match/leaf_shapes.py > /tmp/leaves.tsv

Use the bytes in the published disassembly. Require contiguous instructions,
a full-body inventory digest match and an exact template including RET.
Use --verified to replay the same decoder on previously matched functions.
Names are applied after decoding. Server references require an unambiguous
name and source path from the Store ledger. MAP aliases are resolved only
within the x86 server. Never use a server address or type as a Store ABI.
The offset is relative to RCX for fields, RDX for call_with_member. Value is an immediate or a resolved RIP target,
not its contents. Widths describe machine operations only. Check callers for
the actual ABI, types and field meanings before writing any source.
"""
import argparse
from collections import defaultdict
import csv
import hashlib
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
BUILD = "t6mp_msstore"


def rows(path):
    with (ROOT / path).open(encoding="utf-8", newline="") as stream:
        yield from csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)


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


def relative(end, op):
    return f"{end + int.from_bytes(op[-4:], 'little', signed=True):X}"


def wrapper(va, parts):
    """Recover operands from fixed Win64 wrappers without names or source."""
    start = int(va, 16)
    end = start + sum(map(len, parts))
    if len(parts) == 2:
        arg, jump = parts
        if len(jump) == 5 and jump[0] == 0xE9:
            if arg == bytes.fromhex("4533C0"):
                value = 0
            elif len(arg) == 6 and arg[:2] == bytes.fromhex("41B8"):
                value = int.from_bytes(arg[2:], "little")
            else:
                return None
            return "tail_r8d", None, value, relative(end, jump), None
        return None
    if len(parts) not in (8, 9) or parts[0].hex() != "4883ec38":
        return None
    call, restore, ret = parts[-3:]
    if restore.hex() != "4883c438" or ret.hex() != "c3" or len(call) != 5 or call[0] != 0xE8:
        return None
    target = relative(end - len(restore) - len(ret), call)
    if len(parts) == 9:
        member, copy, address, kind, store = parts[1:-3]
        if (len(member) != 7 or member[:3].hex() != "4c8d8a" or copy.hex() != "4c8bc2"
                or len(address) != 7 or address[:3].hex() != "488d05" or store.hex() != "4889442420"):
            return None
        if kind.hex() == "33d2":
            value = 0
        elif len(kind) == 2 and kind[0] == 0xB2:
            value = kind[1]
        else:
            return None
        callback = relative(start + sum(map(len, parts[:4])), address)
        return "call_with_member", int.from_bytes(member[3:], "little", signed=True), value, target, callback

    # Only the low bytes of arguments 2 through 5 are established.
    args = {}
    for op in parts[1:-3]:
        if op.hex() in ("33d2", "4533c0", "4533c9"):
            index = {"33d2": 2, "4533c0": 3, "4533c9": 4}[op.hex()]
            args[index] = 0
        elif op[:-1].hex() in ("b2", "41b0", "41b1", "c6442420"):
            index = {"b2": 2, "41b0": 3, "41b1": 4, "c6442420": 5}[op[:-1].hex()]
            args[index] = op[-1]
        elif op.hex() in ("450fb6c1", "410fb6d1", "410fb6d0"):
            dst, src = {"450fb6c1": (3, 4), "410fb6d1": (2, 4), "410fb6d0": (2, 3)}[op.hex()]
            if src not in args:
                return None
            args[dst] = args[src]
        else:
            return None
    if len(args) == 4:
        return "call_low_bytes", None, ",".join(str(args[i]) for i in range(2, 6)), target, None


def references():
    pdb = defaultdict(list)
    symbols = defaultdict(set)
    for row in rows("analysis/CoDMPServer_PC/pdb/functions.tsv"):
        source = row["module_source"] or row["line_source"]
        if source and row["name"]:
            pdb[row["name"], source].append(row)
    for row in rows("analysis/CoDMPServer_PC/map/publics.tsv"):
        if "f" in row["flags"]:
            symbols[row["va"]].add(row["name"])
    names = defaultdict(list)
    for row in rows("records/names.tsv"):
        if row["build"] == BUILD and row["kind"] == "function":
            names[row["va"]].append(row)
    for va, records in names.items():
        if len(records) != 1:
            continue
        row = records[0]
        hits = pdb.get((row["name"], row["source"]), [])
        ref = [None] * 4
        if len(hits) == 1:
            hit = hits[0]
            ref = [hit["va"], hit["line"], hit["type"], "|".join(sorted(symbols[hit["va"]]))]
        yield va, (row["name"], row["source"], row["confidence"], *ref)


def candidates(verified=False):
    libraries = {r["va"] for r in rows("records/library.tsv") if r["build"] == BUILD}
    status = {r["va"]: r["status"] for r in rows("records/functions.tsv") if r["build"] == BUILD}
    directory = ROOT / "analysis" / BUILD
    groups = defaultdict(dict)
    for row in rows(directory / "functions.tsv"):
        va = row["va"]
        if row["thunk_of"] or row["instructions"] not in {"2", "4", "8", "9"}:
            continue
        if verified:
            if status.get(va) not in {"matches", "integrated"}:
                continue
        elif va in libraries or status.get(va) in {"decompiled", "compiles", "matches", "integrated"}:
            continue
        groups[row["source"]][va] = row
    for source, wanted in sorted(groups.items()):
        for va, parts in bodies(directory / "disasm" / (source + ".asm"), wanted):
            match = classify(va, parts)
            if match:
                yield va, *match, None, None
            else:
                call = wrapper(va, parts)
                if call:
                    yield va, *call


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verified", action="store_true", help="only matched or integrated functions")
    args = parser.parse_args()
    decoded = list(candidates(args.verified))
    refs = dict(references())
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(("va", "shape", "offset", "value", "target", "callback", "name", "source",
                     "confidence", "server_va", "server_line", "server_type", "server_map"))
    for row in decoded:
        writer.writerow((*row, *refs.get(row[0], [None] * 7)))
