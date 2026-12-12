"""P0027: the info-string handlers reject what the original overflows (B0004, B0005).

Each check runs the original Store function and the enhanced override on the same input and compares the `s` buffer
after the call. The buffer is padded past its real size with 0xCC so a one-byte or many-byte overrun shows up as a
changed pad byte. The patch changes behaviour only in the out-of-range case; inputs that already fit must stay
byte-for-byte identical (that, and every ordinary input, is what tests/differential already covers for the faithful
build, so here we pin the boundary).

- B0004 (Info_SetValueForKey / _Big): an append whose result is exactly the buffer size. The original's check is
  `> size`, so it appends and writes the terminator one byte past the buffer; the enhanced check is `>= size`, so it
  rejects and leaves `s` untouched. One character shorter still fits and both append identically.
- B0005 (Info_RemoveKey_Big): an info string whose first key field is longer than the 8 KB key buffer (the whole
  string staying under BIG_INFO_STRING). The original copies it into the stack buffer unchecked; the enhanced build
  bounds the copy, so it finishes without corrupting the stack and still removes the real key.
"""
import test_q_shared as q  # tests/differential is on sys.path (tests/enhanced/run.py adds it)

PATCH = "P0027"
BUILDS = ["t6mp_msstore"]

MAX_INFO_STRING = 1024
BIG_INFO_STRING = 20480
BIG_INFO_KEY = 8192
PAD = 64  # headroom past the buffer, filled with 0xCC so any overrun is visible


def call(ctx, va, args, fakes):
    got = ctx.m.call(va, args, "void", fakes=fakes)
    assert not isinstance(got[0], str), f"faulted: {got[0]}"
    return got[1][0]  # the `s` buffer after the call (first bytes argument)


def set_value(ctx, which, size, value_len):
    """Run original and enhanced <which> with s="" and a value that makes the result exactly `size` long."""
    s = b"\x00".ljust(size + PAD, b"\xcc")  # empty infostring, 0xCC past it
    fakes = ctx.hooks(q.SET_FAKES)
    orig = call(ctx, ctx.original(which), [bytearray(s), q.cstr("k"), q.cstr("v" * value_len)], fakes)
    enh = call(ctx, ctx.enhanced(which), [bytearray(s), q.cstr("k"), q.cstr("v" * value_len)], fakes)
    return orig, enh


def _set_overflow(ctx, which, size):
    # result length = len("\k\" + "v"*n) = 3 + n; make it == size so the terminator lands at s[size]
    orig, enh = set_value(ctx, which, size, size - 3)
    assert orig[size] != 0xCC, f"{which}: expected the original to overflow s[{size}] (it wrote {orig[size]:#x})"
    assert enh[0] == 0x00 and enh[size] == 0xCC, (
        f"{which}: enhanced must reject and leave s empty and s[{size}] untouched (got {enh[0]:#x}, {enh[size]:#x})")


def _set_boundary_still_fits(ctx, which, size):
    # one character shorter: result length size-1, fits; both must append identically and not touch the pad
    orig, enh = set_value(ctx, which, size, size - 4)
    assert orig == enh, f"{which}: an input that fits must behave identically"
    assert enh[0] == ord("\\") and enh[size] == 0xCC, f"{which}: the fitting append should land inside the buffer"


def check_set_value_for_key_rejects_overflow(ctx):
    _set_overflow(ctx, "Info_SetValueForKey", MAX_INFO_STRING)


def check_set_value_for_key_keeps_fitting_append(ctx):
    _set_boundary_still_fits(ctx, "Info_SetValueForKey", MAX_INFO_STRING)


def check_set_value_for_key_big_rejects_overflow(ctx):
    _set_overflow(ctx, "Info_SetValueForKey_Big", BIG_INFO_STRING)


def check_set_value_for_key_big_keeps_fitting_append(ctx):
    _set_boundary_still_fits(ctx, "Info_SetValueForKey_Big", BIG_INFO_STRING)


def check_remove_key_big_bounds_the_key(ctx):
    # a key field longer than the 8 KB key buffer, whole string under BIG_INFO_STRING
    s = ("\\" + "K" * 9000 + "\\v\\name\\x").encode()
    buf = s + b"\x00"
    fakes = ctx.hooks({"Com_Error": q.returns(None)})
    enh = call(ctx, ctx.enhanced("Info_RemoveKey_Big"), [bytearray(buf.ljust(len(buf) + PAD, b"\xcc")), q.cstr("name")],
               fakes)
    out = bytes(enh).split(b"\x00", 1)[0]
    # the enhanced build finishes (no fault) and removes the real "\name\x" key, leaving the long field and its value
    assert out == ("\\" + "K" * 9000 + "\\v").encode(), f"enhanced Info_RemoveKey_Big result: {out[:40]!r}...len={len(out)}"


def check_remove_key_big_matches_on_normal_key(ctx):
    # a normal-length key: enhanced and original must agree (no behaviour change inside the buffer)
    s = b"\\name\\player\\rate\\25000"
    fakes = ctx.hooks({"Com_Error": q.returns(None)})
    orig = call(ctx, ctx.original("Info_RemoveKey_Big"), [bytearray(s + b"\x00").ljust(len(s) + 1 + PAD, b"\xcc"),
                                                          q.cstr("name")], fakes)
    enh = call(ctx, ctx.enhanced("Info_RemoveKey_Big"), [bytearray(s + b"\x00").ljust(len(s) + 1 + PAD, b"\xcc"),
                                                         q.cstr("name")], fakes)
    assert orig == enh, "Info_RemoveKey_Big must be unchanged for a key that fits"


CHECKS = [
    check_set_value_for_key_rejects_overflow,
    check_set_value_for_key_keeps_fitting_append,
    check_set_value_for_key_big_rejects_overflow,
    check_set_value_for_key_big_keeps_fitting_append,
    check_remove_key_big_bounds_the_key,
    check_remove_key_big_matches_on_normal_key,
]
