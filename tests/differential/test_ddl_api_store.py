"""ddl/ddl_api.cpp, Store build: values read from and written to a stats buffer through a state (absoluteOffset 0,
arrayIndex 4, member 8, ddl 10, returnCode 18; of the member, size 8, type 10 and arraySize 24)."""
import random
import struct

import test_dvar_store as dvars
from harness import OBJECTS
from test_com_expressions_eval_store import IMPORTS
from test_dvar_store import called, one, some

STATE = OBJECTS + 0x130000
MEMBER, DEF, BUFFER, TEXT = STATE + 0x40, STATE + 0x80, STATE + 0x100, STATE + 0x800
WORDS = (b"12", b"0", b"-3", b"1.5", b"100000000000", b"18446744073709551615", b"", b"255", b"4294967295")


def state(kinds=tuple(range(10)), sizes=(1, 8, 16, 24, 32, 0, 33, 64), missing=True):
    def run(w, rnd):
        dvars.begin(w, rnd)
        count = rnd.choice((1, 1, 3))
        w.write(STATE, struct.pack("<iiQQi", rnd.choice((0, 5, 100, 999, 1000, 1001, -1)), rnd.choice((-1, 0, 2)),
                                   MEMBER if not missing or rnd.random() < 0.95 else 0, DEF, 77))
        w.write(MEMBER, struct.pack("<QiiiiIIIiii", 0, rnd.choice(sizes) * count, 0, rnd.choice(kinds), 0, 0, 0, 0, count, 0, 0))
        w.write(DEF, struct.pack("<ii", 1, 1000))
        w.write(BUFFER, rnd.randbytes(0x200))
        w.write(TEXT, rnd.choice(WORDS) + b"\0")
    return run


buffer = lambda rnd: ("q", BUFFER if rnd.random() < 0.95 else 0)
value = lambda rnd: rnd.choice((0, 1, -1, 5, 255, 256, rnd.getrandbits(32)))
offset = lambda rnd: rnd.choice((0, 5, 100, -1))
WRITE = {"DDL_WriteUIntValueIfChanged": called(b"write", *"qiii", result=some(-1, 0, 1, 1))}
READ = {"DDL_Buffer_ReadBits": called(b"read", *"qii", result=some(0, 1, 0xFFFFFFFF, 0x80000000, 1234))}


def fixed(mu):
    from unicorn import x86_const as X
    dvars.record(b"fixed", dvars.argument(mu, 0), dvars.argument(mu, 1) & 0xFFFFFFFF,
                 mu.reg_read(X.UC_X86_REG_XMM2) & 0xFFFFFFFF, dvars.argument(mu, 3))
    return dvars.state["rnd"].randrange(2)


CASES = [
    one("DDL_WriteUIntValueIfChanged", 100, state(), lambda rnd: [buffer(rnd), offset(rnd), rnd.choice((0, 1, 8, 32, 33, -1)),
                                                                  rnd.choice((0, 1, 5))], "int",
        {"DDL_Buffer_ReadBits": called(b"read", *"qii", result=some(0, 1, 5)), "DDL_Buffer_WriteBits": called(b"write", *"qiii")}),
    one("DDL_WriteIntValueInternal", 100, state(missing=False), lambda rnd: [("q", STATE), offset(rnd), value(rnd), buffer(rnd)], "int", WRITE),
    one("DDL_SetInt", 200, state(), lambda rnd: [("q", STATE), value(rnd), buffer(rnd)], "int", WRITE),
    one("DDL_GetUInt", 200, state(), lambda rnd: [("q", STATE), buffer(rnd)], "int", READ),
    one("DDL_ReadInt64ValueInternal", 150, state(sizes=(64, 64, 32, 2, 1, 0, 66, 128), missing=False),
        lambda rnd: [("q", STATE), offset(rnd), buffer(rnd)], "uint64", READ),
    # without a member the original crashes before the test that reports it (14051FA54)
    one("DDL_SetValue", 500, state(tuple(range(10)) + tuple(range(8)) + (10, -1)), lambda rnd: [("q", STATE), ("q", TEXT), buffer(rnd)], "int",
        dict(WRITE, DDL_WriteInt64ValueInternal=called(b"int64", *"qiqq", result=some(0, 1)), DDL_WriteFixedPointValueInternal=fixed,
             DDL_WriteStringValueInternal=called(b"string", *"qisq", result=some(0, 1))), imports=IMPORTS),
]
