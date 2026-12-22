"""P0132: an enum dvar whose default isn't one of its values keeps its value when it's set to another that isn't (B0173).

The original calls itself with that default until the stack runs out. A dvar with a valid default still goes back to it.
"""
import struct

from harness import OBJECTS

PATCH = "P0132"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
DVAR, VALUE, NAME = OBJECTS, OBJECTS + 0x100, OBJECTS + 0x200


def run(ctx, count, current, reset, new):
    """The dvar's current value after setting it (an enum of count values)"""
    def setup(w):
        w.write(NAME, b"sd_xa2_device_name\0")
        number = lambda v: struct.pack("<i12x", v)
        w.write(DVAR, struct.pack("<QQiIiI", NAME, 0, 0, 0, 7, 0) + number(current) * 2 + number(reset) +
                struct.pack("<i4xQQ", count, 0, 0))
        w.write(VALUE, number(new))
    ret, _, writes, _ = ctx.m.call(ctx.enhanced("Dvar_SetVariant"), [DVAR, VALUE, 0], "void", setup)
    assert not isinstance(ret, str), ret
    old = struct.pack("<i", current)
    return struct.unpack("<i", bytes(writes.get(DVAR + 0x20 + i, old[i:i + 1])[0] for i in range(4)))[0]


def check_no_valid_default(ctx):
    assert run(ctx, 0, -1, -1, -1) == -1  # no audio device: no values, everything -1
    assert run(ctx, 3, 2, 7, 5) == 2


def check_valid_values_and_defaults(ctx):
    assert run(ctx, 3, 2, 1, 5) == 1 and run(ctx, 3, 2, 1, 0) == 0 and run(ctx, 0, -1, -1, 0) == 0


CHECKS = [check_no_valid_default, check_valid_values_and_defaults]
