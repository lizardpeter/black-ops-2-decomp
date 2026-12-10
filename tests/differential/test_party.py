"""client_mp/party.cpp: Party_ShouldDisplayChangelistWarning (server 00517FC0, Store MP 1401CBFE0).

The party is scratch memory with inParty and hostChangelist set. On the server Dvar_GetInt(party_maxChangeListDiff)
reads a scratch int dvar; the Store inlines it, and its scratch dvar takes each type the inlined read handles (int,
bool, float, string; 6 and 7 both read as ints) or is null (the Store's inlined read gives 0). On the server a
null kind is an int dvar. The server's own changelist is the exe's (1511408); the Store's is 0.
"""
import random
import struct

from harness import OBJECTS

SERVER, STORE = ["CoDMPServer_PC"], ["t6mp_msstore"]
STORE_DVAR = 0x140E62940  # party_maxChangeListDiff
SERVER_DVAR = 0x0131624C
P = {}
PARTY = OBJECTS + 0x100000  # the party
DVAR = OBJECTS + 0x80000    # the Store's scratch dvar
CHANGELIST = 1511408


def setup(in_party, host, kind, value, limit):
    def run(w):
        data = bytearray(0xBE70)
        x64 = w.m.x64
        struct.pack_into("<i", data, 0xA094 if x64 else 0x94F4, in_party)
        struct.pack_into("<i", data, 0xBDDC if x64 else 0xB228, host)
        w.write(PARTY, bytes(data))
        # the server's Dvar_GetInt is the original (int dvars only: other types print a warning); type and value at
        # 0x10 and 0x18 there, 0x18 and 0x20 in the Store
        if not x64:
            dvar = bytearray(0x60)
            struct.pack_into("<ii", dvar, 0x10, 6, value)  # DVAR_TYPE_INT
            w.write(DVAR, bytes(dvar))
            w.u32(SERVER_DVAR, DVAR)
            return
        dvar = bytearray(0x60)
        struct.pack_into("<i", dvar, 0x18, kind or 0)
        if kind == 1:
            dvar[0x20] = 1 if value else 0
        elif kind == 2:
            struct.pack_into("<f", dvar, 0x20, float(value))
        elif kind == 8:
            struct.pack_into("<Q", dvar, 0x20, w.cstr(str(value)))
        else:
            struct.pack_into("<i", dvar, 0x20, value)
        w.write(DVAR, bytes(dvar))
        w.ptr(STORE_DVAR, 0 if kind is None else DVAR)
    return run


def inputs(seed):
    r = random.Random(seed)
    out = []
    for _ in range(200):
        base = r.choice((0, CHANGELIST))
        host = base + r.choice((0, 1, -1, 5, -5, 99, 100, -100, 101))
        if r.random() < 0.1:
            host = r.choice((-2**31, 2**31 - 1, r.randint(-2**31, 2**31 - 1)))
        host = max(-2**31, min(2**31 - 1, host))
        value = r.choice((0, 1, 5, 99, 100, -1))
        out.append({"args": [PARTY], "setup": setup(r.choice((0, 1, 1, 3)), host, r.choice((6, 6, 7, 1, 2, 8, None)), value,
                                                     value)})
    return out


CASES = [
    {"name": "Party_ShouldDisplayChangelistWarning", "ret": "bool", "builds": ["CoDMPServer_PC", "t6mp_msstore"],
     "inputs": inputs(4004)},
]
