"""physics/destructible.cpp: Destructible_ReadGameState (CoDMPServer_PC 007C75D0).

The server's reader is the reference shape of the loop inlined into the Store's CL_ParseGamestate (B0145):
short entity id (0x3ff ends the list), byte numPieces, then that many short health values. The globals live in
s_destructible_gamestates and s_num_destructible_gamestates; the exe's own MSG_ReadShort/MSG_ReadByte read a real
msg_t (the swap pointers are set as a PC starts up). Only in-range, complete lists are compared here; the bounds
and truncation attacks are in tests/enhanced/test_destructible.py.
"""
import struct

from harness import OBJECTS, SCRATCH
import test_partyhost as host

SERVER = "CoDMPServer_PC"
BUILD = SERVER
MSG = OBJECTS + 0x80000
DATA = SCRATCH + 0x40000
TABLE = 0x07B1BCE0
COUNT = 0x07B4067C


def write_msg(w, data):
    w.write(DATA, data)
    w.write(MSG, struct.pack("<iiIIiiiiiiii", 0, 1, DATA, 0, len(data), len(data), 0, 0, 0, 0, 0, 0))


def list_bytes(entries):
    out = bytearray()
    for entity_id, health in entries:
        out += struct.pack("<hB", entity_id, len(health))
        for h in health:
            out += struct.pack("<h", h)
    out += struct.pack("<H", 0x3FF)
    return bytes(out)


def setup(data):
    def run(w):
        host.common_setup(w)
        write_msg(w, data)
        w.write(TABLE, bytes(0x880))
        w.u32(COUNT, 0)
    return run


def entries_sets():
    return [
        [],
        [(0, [])],
        [(1, [])],
        [(1, [0])],
        [(0x1234, [1, -1, 0x7fff, -0x8000])],
        [(i, [i * 3 - 10, -i]) for i in range(8)],
        [(0x7fff, list(range(32)))],
        [(i, list(range(i % 5))) for i in range(32)],
        [(-1, [-32768, 32767])],
    ]


def inputs():
    out = []
    for entries in entries_sets():
        out.append({"args": [MSG, 0], "setup": setup(list_bytes(entries))})
    # Splitting the list across msg_t's data/splitData also exercises the same reader over both buffers.
    for entries in ([(7, [1, 2, 3])], [(2, [])]):
        data = list_bytes(entries)
        out.append({"args": [MSG, 0], "setup": setup(data)})
    return out


CASES = [{"name": "Destructible_ReadGameState", "ret": "void", "builds": [BUILD], "inputs": inputs()}]
