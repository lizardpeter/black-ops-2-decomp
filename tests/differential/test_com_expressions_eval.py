"""universal/com_expressions_eval.cpp (Store MP): GetSelfGamertag.

The local client's controller comes from clientGameStates (24 bytes each: localClientNum at 4, controllerIndex at 8;
a mismatched entry is no controller, -1); the controller's live user record (0x1170 bytes apart from controller 0's,
store_143051578) gives the sign-in state and, at 0x111A past it, the name. The operand stack is put in the harness's
objects region with lists already pushed, so the string pushed (the record's name, or the exe's empty string) is
compared as a write.
"""
from store_globals import at, store_build  # Store MP globals at the build under test
import struct

STORE = [store_build()]  # the Store build under test (store_globals)
CLIENT_GAME_STATES = at(0x141EF91E0)
RECORDS, RECORD_SIZE, NAME = at(0x143051578), 0x1170, at(0x143052692)
STACK = 0x31000000 + 0x100000


def setup(local, mapped, controller, state, name, pushed):
    def run(w):
        for i in range(4):
            w.write(CLIENT_GAME_STATES + 24 * i + 4, struct.pack("<ii", i if (i != local or mapped) else 3 - i, i if i != local else controller))
        for c in range(-1, 4):
            w.write(RECORDS + c * RECORD_SIZE, struct.pack("<i", state if c == controller else 0))
            w.write(NAME + c * RECORD_SIZE, (name if c == controller else b"other").ljust(32, b"\0"))
        w.write(STACK, bytes(0x2768))
        w.write(STACK + 0x2760, struct.pack("<i", pushed))
    return run


INPUTS = [{"args": [local, 0, STACK], "setup": setup(local, mapped, controller, state, name, pushed)}
          for local, mapped, controller in ((0, True, 0), (1, True, 2), (0, False, 0), (3, True, 3))
          for state in (-1, 0, 1, 2)
          for name in (b"Player", b"")
          for pushed in (0, 5)]

CASES = [
    {"name": "GetSelfGamertag", "ret": "void", "builds": STORE, "inputs": INPUTS},
]
