#!/usr/bin/env python3
"""Rewrite a compiled menu script (Havok Script bytecode) from the x86 builds as the Microsoft Store build's.

The header names the size of a size_t: 4 in the x86 builds, 8 in the Store. Two things in the file are one: a
function's instruction count and a string constant's length. The instructions behind the count start on a 4-byte
boundary in both. Everything else is the same; hks.py describes the format.

Usage: hks_to_store.py IN.lua OUT.lua
Used by x86_to_store.py for the raw files inside a fastfile.
"""
import struct
import sys

MAGIC = b"\x1bLuaQ"
SIZE_T = 8                                      # where the header has it
HEADER = b"\x1bLuaQ\x0d\x01\x04\x04\x04\x04\x00\x00\x00"
NIL, BOOLEAN, NUMBER, STRING = 0, 1, 3, 4


class LuaError(Exception):
    pass


class Writer:
    def __init__(self, data):
        self.data, self.at, self.out = data, 0, bytearray()

    def copy(self, size):
        if self.at + size > len(self.data):
            raise LuaError(f"the file ends inside {size} bytes at {self.at:X}")
        piece = self.data[self.at:self.at + size]
        self.out += piece
        self.at += size
        return piece

    def word(self):
        return struct.unpack("<I", self.copy(4))[0]

    def size(self):
        value = self.word()
        self.out += bytes(4)
        return value

    def align(self):
        skipped = -self.at % 4
        if any(self.data[self.at:self.at + skipped]) and self.data[self.at:self.at + skipped] != b"\x5f" * skipped:
            raise LuaError(f"the padding at {self.at:X} is not padding")
        self.at += skipped
        self.out += b"\x5f" * (-len(self.out) % 4)

    def function(self):
        self.copy(4 + 4 + 1 + 4)                # upvalues, parameters, vararg, registers
        count = self.size()
        self.align()
        self.copy(4 * count)
        for _ in range(self.word()):
            kind = self.copy(1)[0]
            if kind == STRING:
                self.copy(self.size())
            elif kind == NUMBER:
                self.copy(4)
            elif kind == BOOLEAN:
                self.copy(1)
            elif kind != NIL:
                raise LuaError(f"a constant of type {kind} at {self.at - 1:X} has no rule")
        self.copy(8)
        for _ in range(self.word()):
            self.function()


def convert(data):
    if data[:len(HEADER)] != HEADER:
        raise LuaError(f"not a script of an x86 build: {data[:len(HEADER)].hex()}")
    writer = Writer(data)
    writer.copy(len(HEADER))
    writer.out[SIZE_T] = 8
    for _ in range(writer.word()):              # the names of the types
        writer.copy(4)
        writer.copy(writer.word())
    writer.function()
    writer.copy(len(data) - writer.at)
    return bytes(writer.out)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as file:
        converted = convert(file.read())
    with open(sys.argv[2], "wb") as file:
        file.write(converted)
