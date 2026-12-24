"""ddl/ddl_buffer.cpp DDL_Buffer_WriteBits (CoDMPServer_PC 00859E90) and ddl/ddl_api.cpp DDL_SetRawBytes (00857990).

The leaf bit writer and the per-field byte writer the Store inlines into LiveStats_SetStatChangedInternal. Both are
compared against the server's own code on a zeroed DDL buffer in OBJECTS: WriteBits writes `size` low bits of a value
at a bit offset (from the 0x180-bit header); SetRawBytes writes a run of bytes at a byte-granular field offset and
sets the dirty flag. Only valid arguments are used (offset >= 0, 0 < size <= 32 for the bit writer), so the server's
compiled-in asserts do not fire; Com_PrintError (SetRawBytes' error paths) is faked.
"""
import random

from harness import OBJECTS
from test_ddl_more import WRITE_BITS

SERVER = "CoDMPServer_PC"
BUILD = SERVER
BUF = OBJECTS + 0x1000
rng = random.Random(0xDD1)


def zero_buf(w):
    w.write(BUF, bytes(0x400))


def writebits_inputs():
    out = []
    # a byte written at a field (offset in bytes -> bits), the shape SetStatChangedInternal uses
    for field in (0, 1, 2, 7, 13, 100, 0x200):
        for i in range(8):
            out.append({"args": [BUF, field * 8 + i * 8, 8, rng.randrange(256)], "setup": zero_buf})
    # arbitrary bit widths and values
    for _ in range(60):
        out.append({"args": [BUF, rng.randrange(0, 0x2000), rng.randint(1, 32), rng.randrange(1 << 32)],
                    "setup": zero_buf})
    return out


def setrawbytes_inputs():
    out = []
    BYTES = OBJECTS + 0x4000
    for size in (1, 2, 3, 8, 16, 32, 61):
        for field in (0, 1, 5, 64, 0x100):
            data = bytes(rng.randrange(256) for _ in range(size))

            def setup(w, d=data, b=BYTES):
                zero_buf(w)
                w.write(b, d)
            out.append({"args": [BUF, field, size, BYTES], "setup": setup})
    # negative offset (error path) and null buffer
    out.append({"args": [BUF, -1, 4, BYTES], "setup": zero_buf})
    out.append({"args": [0, 4, 4, BYTES], "setup": zero_buf})
    return out


FAKES = {"Com_PrintError": lambda mu: None}

CASES = [
    {"name": "DDL_Buffer_WriteBits", "ret": "void", "builds": [BUILD, "t6mp_msstore"],
     "inputs": [{**i, "builds": [BUILD]} for i in writebits_inputs()]
               + [{**i, "builds": ["t6mp_msstore"]} for i in WRITE_BITS["inputs"]]},
    {"name": "DDL_SetRawBytes", "ret": "int", "builds": [BUILD], "fakes": FAKES, "inputs": setrawbytes_inputs()},
]
