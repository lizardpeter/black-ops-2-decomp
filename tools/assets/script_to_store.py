#!/usr/bin/env python3
"""Rewrite a compiled script (GSC or CSC) from the x86 builds as the Microsoft Store build's.

The two builds run the same instructions. They differ where an instruction, or the word in front of each function,
holds an address: 4 bytes on x86, 8 in the Store, on a 4-byte boundary in both. Widening those moves everything
after them, so jumps, switch tables, the tables that list code addresses, and the header are worked out again.

Usage: script_to_store.py IN.gsc OUT.gsc
Used by x86_to_store.py for the scripts inside a fastfile. docs/assets/x86-to-store.md describes the format.
"""
import struct
import sys
import zlib

MAGIC = b"\x80GSC\r\n\x00\x06"
HEADER = struct.Struct("<8s10I6H4B")
FIELDS = ("magic source_crc include_offset animtree_offset cseg_offset stringtablefixup_offset exports_offset "
          "imports_offset fixup_offset profile_offset cseg_size name stringtablefixup_count exports_count "
          "imports_count fixup_count profile_count include_count animtree_count flags pad").split()

# What follows each opcode, by the numbers of clientscript/cscr_vm.cpp's enum (analysis/CoDMPServer_PC/pdb/types.h).
OPERANDS = {}
for _kind, _opcodes in {
    "byte": (0x04, 0x05, 0x18, 0x19, 0x1B, 0x23, 0x24, 0x27, 0x2F, 0x31, 0x33, 0x35, 0x54, 0x5E),
    "short": (0x06, 0x07, 0x0A, 0x0B, 0x20, 0x21, 0x22),
    "word": (0x08, 0x09, 0x5C),
    "vector": (0x0C,),
    "address": (0x13, 0x15),
    "call": (0x29, 0x2A, 0x2E, 0x30, 0x32, 0x34),
    "jump": (0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x7B),
    "locals": (0x17,),
    "switch": (0x59,),
    "cases": (0x5A,),
}.items():
    OPERANDS.update(dict.fromkeys(_opcodes, _kind))
OPCODES = 0x82
END, RETURN, JUMP_BACK = 0x00, 0x01, 0x40
SLOT = {"x86": 4, "store": 8}


class ScriptError(Exception):
    pass


def align(position, to):
    return (position + to - 1) & ~(to - 1)


class Script:
    """The header and tables of a compiled script."""

    def __init__(self, data):
        if data[:8] != MAGIC or len(data) < HEADER.size:
            raise ScriptError("not a compiled script")
        self.data = data
        self.header = dict(zip(FIELDS, HEADER.unpack_from(data)))
        self.__dict__.update(self.header)
        if self.fixup_count or self.profile_count:
            raise ScriptError("the script has a fixup or profile table, which no script seen has")
        self.exports = [struct.unpack_from("<IIHBB", data, self.exports_offset + 12 * i)
                        for i in range(self.exports_count)]
        self.imports, self.strings, self.animtrees = [], [], []
        at = self.imports_offset
        for _ in range(self.imports_count):
            entry = struct.unpack_from("<HHHBB", data, at)
            self.imports.append((entry, self.words(at + 8, entry[2])))
            at += 8 + 4 * entry[2]
        self.imports_end = at
        at = self.stringtablefixup_offset
        for _ in range(self.stringtablefixup_count):
            entry = struct.unpack_from("<HBB", data, at)
            self.strings.append((entry, self.words(at + 4, entry[1])))
            at += 4 + 4 * entry[1]
        self.strings_end = at
        at = self.animtree_offset
        for _ in range(self.animtree_count):
            entry = struct.unpack_from("<HHHH", data, at)
            trees = self.words(at + 8, entry[1])
            nodes = self.words(at + 8 + 4 * entry[1], 2 * entry[2])
            self.animtrees.append((entry, trees, list(zip(nodes[::2], nodes[1::2]))))
            at += 8 + 4 * entry[1] + 8 * entry[2]
        self.animtrees_end = at

    def words(self, at, count):
        return list(struct.unpack_from(f"<{count}I", self.data, at))

    def parts(self):
        """(start, rank, size, header field) of everything the header points at, in the order they are stored. What
        is between them is text."""
        return sorted([
            (self.include_offset, 0, 4 * self.include_count, "include_offset"),
            (self.cseg_offset, 1, self.cseg_size, "cseg_offset"),
            (self.exports_offset, 2, 12 * self.exports_count, "exports_offset"),
            (self.imports_offset, 3, self.imports_end - self.imports_offset, "imports_offset"),
            (self.animtree_offset, 4, self.animtrees_end - self.animtree_offset, "animtree_offset"),
            (self.stringtablefixup_offset, 5, self.strings_end - self.stringtablefixup_offset,
             "stringtablefixup_offset"),
            (self.fixup_offset, 6, 0, "fixup_offset"),
            (self.profile_offset, 7, 0, "profile_offset"),
        ])

    def text(self, offset):
        return self.data[offset:self.data.index(b"\0", offset)].decode("latin1")


def instruction(data, at, slot):
    """(kind, operand positions, end) of the instruction at `at`. Case tables give the positions of their entries."""
    opcode = data[at]
    if opcode >= OPCODES:
        raise ScriptError(f"no instruction {opcode:02X} at {at:X}")
    kind, at = OPERANDS.get(opcode, ""), at + 1
    if not kind:
        return kind, [], at
    if kind == "byte":
        return kind, [at], at + 1
    if kind == "locals":
        positions, count = [at], data[at]
        at += 1
        for _ in range(count):
            at = align(at, 2)
            positions.append(at)
            at += 2
        return kind, positions, at
    if kind == "call":
        operand = align(at + 1, 4)
        return kind, [at, operand], operand + slot
    if kind == "cases":
        at = align(at, 4)
        count = struct.unpack_from("<I", data, at)[0]
        if at + 4 + 8 * count > len(data):
            raise ScriptError(f"the case table at {at:X} runs past the script")
        return kind, [at] + [at + 4 + 8 * i for i in range(count)], at + 4 + 8 * count
    boundary, size = {"short": (2, 2), "jump": (2, 2), "word": (4, 4), "switch": (4, 4), "vector": (4, 12),
                      "address": (4, slot)}[kind]
    at = align(at, boundary)
    return kind, [at], at + size


def destination(data, opcode, position, size):
    """Where the jump, switch or case whose distance is at `position` leads. All count from the end of the distance."""
    if opcode == JUMP_BACK:
        return position + size - struct.unpack_from("<H", data, position)[0]
    return position + size + struct.unpack_from("<h" if size == 2 else "<i", data, position)[0]


def function_code(data, start, limit, slot, checksum):
    """[(position, kind, operand positions, end)] of the function whose code and padding fill `start` to `limit`.

    Padding is whatever was in the compiler's memory, so the code's end has to be found. It is where the checksum,
    the CRC-32 of the code, holds. Scripts that were changed after they were compiled have checksums that hold
    nowhere: there it is the first instruction that leaves the function, that no jump passes, and that is in the
    last word. None if there is no such place.
    """
    code, at, reached, end_of_flow = [], start, start, None
    while at < limit:
        try:
            kind, operands, end = instruction(data, at, slot)
        except (ScriptError, IndexError, struct.error):
            break
        if end > limit:
            break
        code.append((at, kind, operands, end))
        if kind in ("jump", "switch"):
            reached = max(reached, destination(data, data[at], operands[0], 2 if kind == "jump" else 4))
        if align(end, 4) >= limit:
            if zlib.crc32(data[start:end]) == checksum:
                return code
            if end_of_flow is None and data[at] in (END, RETURN) and end >= reached:
                end_of_flow = len(code)
        at = end
    return None if end_of_flow is None else code[:end_of_flow]


def functions(script, slot):
    """[(start, code)] in the order the code is stored; function_code gives `code`."""
    checksums = {address: checksum for checksum, address, *_ in script.exports}
    starts = sorted(checksums)
    result = []
    for start, following in zip(starts, starts[1:] + [None]):
        if following is None:
            limits = [script.cseg_offset + script.cseg_size]
        else:
            # The compiler puts an empty word in front of each function. A community compiler does not.
            limits = [] if any(script.data[following - slot:following]) else [following - slot]
            limits.append(following)
        for limit in limits:
            code = function_code(script.data, start, limit, slot, checksums[start])
            if code:
                break
        else:
            raise ScriptError(f"the end of the function at {start:X} was not found")
        result.append((start, code))
    return result


def convert(data, source="x86", target="store"):
    """The script with `target`'s address size."""
    try:
        return rewrite(data, source, target)
    except struct.error as error:
        raise ScriptError(f"a table does not fit: {error}") from error


def rewrite(data, source, target):
    script = Script(data)
    old, new = SLOT[source], SLOT[target]
    output, moved = bytearray(), {}
    base = script.cseg_offset
    relocations = []

    def place(position, boundary, size):
        output.extend(bytes(align(base + len(output), boundary) - base - len(output)))
        moved[position] = base + len(output)
        output.extend(data[position:position + size])

    parsed = functions(script, old)
    for start, code in parsed:
        output.extend(bytes(align(base + len(output), 4) - base - len(output) + new))
        for at, kind, operands, end in code:
            place(at, 1, 1)
            if kind == "byte":
                place(operands[0], 1, 1)
            elif kind in ("short", "word", "vector", "switch", "jump"):
                size = {"short": 2, "jump": 2, "vector": 12}.get(kind, 4)
                place(operands[0], min(size, 4), size)
                if kind in ("switch", "jump"):
                    relocations.append((operands[0], size, data[at]))
            elif kind in ("address", "call"):
                if kind == "call":
                    place(operands[0], 1, 1)
                place(operands[-1], 4, 4)
                if any(data[operands[-1] + 4:operands[-1] + old]):
                    raise ScriptError(f"the address at {operands[-1]:X} is filled in")
                output.extend(bytes(new - 4))
            elif kind == "locals":
                place(operands[0], 1, 1)
                for operand in operands[1:]:
                    place(operand, 2, 2)
            elif kind == "cases":
                place(operands[0], 4, 4)
                for entry in operands[1:]:
                    place(entry, 4, 8)
                    relocations.append((entry + 4, 4, None))
                    # The game compares a string case with the upper half of its word, and the string table names that.
                    moved[entry + 2], moved[entry + 4] = moved[entry] + 2, moved[entry] + 4
            moved[end] = base + len(output)

    # A jump may lead to the end of a function's code as well as to any instruction in it.
    starts = {at for _, code in parsed for at, *_ in code} | {code[-1][3] for _, code in parsed}
    for position, size, opcode in relocations:
        to = destination(data, opcode, position, size)
        # A switch leads to its table's count, past the EndSwitch instruction itself.
        if to not in moved or (to not in starts and size != 4):
            raise ScriptError(f"the jump at {position:X} leads to {to:X}, which is not an instruction")
        distance = moved[to] - (moved[position] + size)
        try:
            if opcode == JUMP_BACK:
                struct.pack_into("<H", output, moved[position] - base, -distance)
            else:
                struct.pack_into("<h" if size == 2 else "<i", output, moved[position] - base, distance)
        except struct.error as error:
            raise ScriptError(f"the jump at {position:X} is too long for the wider code") from error

    def code_address(position):
        if position not in moved:
            raise ScriptError(f"a table names {position:X}, which is not an instruction or operand")
        return moved[position]

    parts = script.parts()
    grown = len(output) - script.cseg_size

    def text(offset):
        """Only the code changes size, so what is behind it moves by as much."""
        return offset + grown if offset > script.cseg_offset else offset

    ends = {start: code[-1][3] for start, code in parsed}
    exports = bytearray()
    for checksum, address, name, *rest in script.exports:
        start, end = code_address(address), moved[ends[address]]
        if checksum == zlib.crc32(data[address:ends[address]]):
            checksum = zlib.crc32(output[start - base:end - base])
        exports += struct.pack("<IIHBB", checksum, start, text(name), *rest)
    imports = b"".join(struct.pack("<HHHBB", text(entry[0]), text(entry[1]), *entry[2:])
                       + words(map(code_address, used)) for entry, used in script.imports)
    strings = b"".join(struct.pack("<HBB", text(entry[0]), *entry[1:])
                       + words(map(code_address, used)) for entry, used in script.strings)
    animtrees = b"".join(
        struct.pack("<HHHH", text(entry[0]), *entry[1:]) + words(map(code_address, trees))
        + b"".join(struct.pack("<II", text(name), code_address(node)) for name, node in nodes)
        for entry, trees, nodes in script.animtrees)
    content = {
        "include_offset": words(map(text, script.words(script.include_offset, script.include_count))),
        "cseg_offset": bytes(output), "exports_offset": bytes(exports), "imports_offset": imports,
        "animtree_offset": animtrees, "stringtablefixup_offset": strings,
    }

    result, at = bytearray(), 0
    header = dict(script.header, cseg_size=len(output), name=text(script.name))
    for start, _, size, field in parts:
        if start < at:
            raise ScriptError(f"{field}: {start:X} is inside what is in front of it, which ends at {at:X}")
        result += data[at:start]
        header[field] = len(result)
        result += content.get(field, b"")
        at = start + size
    result += data[at:]
    HEADER.pack_into(result, 0, *(header[name] for name in FIELDS))
    return bytes(result)


def in_zone(zone, pointer):
    """name -> compiled script, for every one in a zone's data. Each follows its name, and that its ScriptParseTree;
    `pointer` is the size of a pointer there."""
    out, at = {}, zone.find(MAGIC)
    while at >= 0:
        name = zone.rindex(b"\xff", 0, at) + pointer - 3        # the pointer before it is FFFFFFFF, "in place"
        length = struct.unpack_from("<I", zone, name - 2 * pointer)[0]
        if length < HEADER.size:
            raise ScriptError(f"no ScriptParseTree in front of the script at {at:X}")
        out[zone[name:at - 1].decode("ascii")] = bytes(zone[at:at + length])
        at = zone.find(MAGIC, at + length)
    return out


def words(values):
    values = list(values)
    return struct.pack(f"<{len(values)}I", *values)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as file:
        converted = convert(file.read())
    with open(sys.argv[2], "wb") as file:
        file.write(converted)
