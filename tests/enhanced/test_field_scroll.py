"""P0110 (B0071): an input field with no width doesn't hang (Store MP and ZM)."""
import random
import struct

from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0110"
UI_FONT_LOOKUP = 0x1403FCD20  # what the Store MP's inlined UI_GetFontHandle calls (1401A46FA)
FIELD, PLACE, FONT = OBJECTS + 0x1000, OBJECTS + 0x2000, OBJECTS + 0x3000


def width_of(ctx):
    def fake(mu):
        text, most = ctx.m._arg(mu, 1, "q"), ctx.m._arg(mu, 2, "i")
        width = n = 0
        while (c := mu.mem_read(text + n, 1)[0]) and not (most and n >= most):
            width += 6 + c % 7
            n += 1
        return width
    return fake


def scroll(ctx, fn, text, cursor, at, width, height, fixed):
    def setup(w):
        w.write(FIELD, struct.pack("<iiiifi", cursor, at, 7, width, height, fixed) + text.encode().ljust(256, b"\0"))
        w.write(PLACE, struct.pack("<31f", *[0.5 + 0.25 * i for i in range(31)]))
        w.write(FONT, struct.pack("<Qi", 0, 48))
    fakes = ctx.hooks({"R_TextWidth": width_of(ctx), "UI_GetFontHandle": lambda mu: FONT})
    if ctx.build == "t6mp_msstore":
        fakes[UI_FONT_LOOKUP] = lambda mu: FONT
    got = ctx.m.call(fn, [0, PLACE, FIELD], "void", setup, fakes)
    assert got[0] is None, got[0]
    was = struct.pack("<iii", cursor, at, 7)
    return struct.unpack("<iii", b"".join(got[2].get(FIELD + i, was[i:i + 1]) for i in range(12)))


def check_field_widths(ctx):
    original, enhanced = ctx.original("Field_AdjustScroll"), ctx.enhanced("Field_AdjustScroll")
    r = random.Random(1)
    for _ in range(120 if ctx.build == "t6mp_msstore" else 0):  # the lookup isn't identified in Zombies
        text = "".join(r.choice("ab cd_E9.;") for _ in range(r.choice([0, 1, 5, 40, 200])))
        cursor = r.randint(0, len(text))
        args = (text, cursor, r.randint(0, cursor), r.choice([20, 40, 300, 2000]), r.choice([16.0, 48.0]), 0)
        assert scroll(ctx, enhanced, *args) == scroll(ctx, original, *args), args
    for width in (0, -1, -500):
        for text, cursor in (("", 0), ("hello", 3), ("hello", 5)):
            assert scroll(ctx, enhanced, text, cursor, 0, width, 16.0, 0) == (cursor, cursor, 0), (width, text)


CHECKS = [check_field_widths]
