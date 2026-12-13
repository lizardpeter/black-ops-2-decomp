"""qcommon/msg.cpp: MSG_ReadFloat (server 006CAEA0; the Store inlines it, e.g. into PartyHost_HandleJoinPartyRequest,
covered by test_partyhost.py's Store cases).

msg_t sits in OBJECTS (its read position and overflow flag are compared) over bytes in scratch, with or without split
data after them; MSG_ReadLong underneath is the exe's, through _BigLong pointed at LongNoSwap as on a PC. The four bytes
are any pattern (all bits set is the overrun answer, read back as -1.0 with overflowed set), at any read position:
inside the data, across into the split data, and past the end.
"""
import random
import struct

from harness import OBJECTS, SCRATCH
import test_partyhost as host

SERVER = ["CoDMPServer_PC"]
A = host.ADDR["CoDMPServer_PC"]
MSG = OBJECTS + 0x80000
DATA, SPLIT = SCRATCH + 0x40000, SCRATCH + 0x48000


def setup(data, split, readcount, overflowed):
    def run(w):
        w.u32(A["_BigLong"], A["LongNoSwap"])
        w.write(DATA, data)
        w.write(SPLIT, split)
        w.write(MSG, struct.pack("<iiIIiiiiiiii", overflowed, 1, DATA, SPLIT if split else 0, len(data), len(data),
                                 len(split), readcount, 0, 0, 0, 0))
    return run


def inputs():
    rng = random.Random(884)
    patterns = [0xFFFFFFFF, 0, 0x3F800000, 0xBF800000, 0x7F800000, 0xFF800000, 0x7FC00000, 0x7F800001, 0x80000000,
                0xFFFFFFFE, 0x00000001] + [rng.getrandbits(32) for _ in range(20)]
    out = []
    for bits in patterns:
        word = struct.pack("<I", bits)
        for data, split, readcount in ((word, b"", 0), (b"abc" + word, b"", 3), (b"ab", word[2:], 0),
                                       (word[:1], word[1:], 0), (b"", word, 0), (word, b"", 1), (b"xy", b"z", 0),
                                       (word + word, b"", 8), (word, word, 4)):
            for overflowed in (0, 1):
                out.append({"args": [MSG], "setup": setup(data, split, readcount, overflowed)})
    return out


CASES = [{"name": "MSG_ReadFloat", "ret": "float", "builds": SERVER, "inputs": inputs()}]
