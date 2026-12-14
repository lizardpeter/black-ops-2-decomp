"""P0027: the info-string handlers reject what the original overflows (B0004, B0005).

Each check runs the original Store function and the enhanced override on the same input and compares the `s` buffer
after the call. The buffer is padded past its real size with 0xCC so a one-byte or many-byte overrun shows up as a
changed pad byte. The patch changes behaviour only in the out-of-range case; an input that already fits must stay
byte-for-byte identical (every ordinary input is covered for the faithful build by tests/differential, so here we pin
the boundary).

- B0004 (Info_SetValueForKey / _Big): append a short key to an `s` already long enough that the result is exactly the
  buffer size. The original's check is `> size`, so it appends and writes the terminator one byte past the buffer; the
  enhanced check is `>= size`, so it rejects and leaves `s` untouched. One character shorter still fits and both
  append identically. (The off-by-one is on the destination `s`, not on `newi`, which has the same size limit, so the
  overflow must come from a pre-filled `s` plus a small addition — not from an oversized value.)
- B0005 (Info_RemoveKey_Big): an info string whose first key field is longer than the 8 KB key buffer (the whole
  string staying under BIG_INFO_STRING). The original copies it into the stack buffer unchecked; the enhanced build
  bounds the copy, so it finishes without corrupting the stack and still removes the real key.

Com_sprintf is faked: the real one reaches a ucrt vsprintf import the emulator has no model for. The fake formats the
single "\\%s\\%s" call these functions make, so the length check and the (inline, forward-copy) strcat under test run
for real.
"""
import struct

from unicorn import x86_const as x86

import test_q_shared as q  # tests/differential is on sys.path (tests/enhanced/run.py adds it)
from harness import _crt_cstr

PATCH = "P0027"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]

MAX_INFO_STRING = 1024
BIG_INFO_STRING = 20480
PAD = 64  # headroom past the buffer, filled with 0xCC so any overrun is visible


def com_sprintf(mu):
    """Fake Com_sprintf(dest, size, fmt, ...) for the one call site: fmt is always "\\%s\\%s" (key, value)."""
    dest = mu.reg_read(x86.UC_X86_REG_RCX)
    size = mu.reg_read(x86.UC_X86_REG_RDX) & 0xFFFFFFFF
    key = _crt_cstr(mu, mu.reg_read(x86.UC_X86_REG_R9))
    rsp = mu.reg_read(x86.UC_X86_REG_RSP)
    value = _crt_cstr(mu, struct.unpack("<Q", bytes(mu.mem_read(rsp + 0x28, 8)))[0])
    out = b"\\" + bytes(key) + b"\\" + bytes(value)
    if len(out) + 1 > size:  # Com_sprintf fails (returns <= 0) when it doesn't fit its own buffer
        return 0
    mu.mem_write(dest, out + b"\x00")
    return len(out)


def fakes(ctx):
    return ctx.hooks({**q.SET_FAKES, "Com_sprintf": com_sprintf})


def call(ctx, va, s_buf, key, value):
    got = ctx.m.call(va, [bytearray(s_buf), q.cstr(key), q.cstr(value)], "void", fakes=fakes(ctx))
    assert not isinstance(got[0], str), f"faulted: {got[0]}"
    return got[1][0]  # the `s` buffer after the call


def prefilled(size, content_len):
    """A valid infostring of exactly content_len bytes, in a size+PAD buffer with 0xCC past the content."""
    content = b"\\a\\" + b"b" * (content_len - 3)
    assert len(content) == content_len
    return content + b"\x00" + b"\xcc" * (size + PAD - content_len - 1)


def _overflow(ctx, which, size):
    # key "k" (absent from s), value "vvvvv": newi = "\k\vvvvv" = 8 bytes; s of size-8 makes the result exactly size
    s_buf = prefilled(size, size - 8)
    orig = call(ctx, ctx.original(which), s_buf, "k", "vvvvv")
    enh = call(ctx, ctx.enhanced(which), s_buf, "k", "vvvvv")
    assert orig[size] != 0xCC, f"{which}: expected the original to write the terminator past s[{size}]"
    assert bytes(enh) == bytes(s_buf), f"{which}: enhanced must reject and leave s untouched"
    assert enh[size] == 0xCC, f"{which}: enhanced must not touch the byte past the buffer"


def _still_fits(ctx, which, size):
    # one byte shorter: result length size-1, fits; both must append identically and not touch the pad
    s_buf = prefilled(size, size - 9)
    orig = call(ctx, ctx.original(which), s_buf, "k", "vvvvv")
    enh = call(ctx, ctx.enhanced(which), s_buf, "k", "vvvvv")
    assert orig == enh, f"{which}: an input that fits must behave identically"
    assert enh[size] == 0xCC and enh[size - 1] == 0x00, f"{which}: the fitting append should end inside the buffer"


def check_set_value_for_key_rejects_overflow(ctx):
    _overflow(ctx, "Info_SetValueForKey", MAX_INFO_STRING)


def check_set_value_for_key_keeps_fitting_append(ctx):
    _still_fits(ctx, "Info_SetValueForKey", MAX_INFO_STRING)


def check_set_value_for_key_big_rejects_overflow(ctx):
    _overflow(ctx, "Info_SetValueForKey_Big", BIG_INFO_STRING)


def check_set_value_for_key_big_keeps_fitting_append(ctx):
    _still_fits(ctx, "Info_SetValueForKey_Big", BIG_INFO_STRING)


def check_remove_key_big_bounds_the_key(ctx):
    # a key field longer than the 8 KB key buffer, whole string under BIG_INFO_STRING
    s = ("\\" + "K" * 9000 + "\\v\\name\\x").encode()
    buf = (s + b"\x00").ljust(len(s) + 1 + PAD, b"\xcc")
    rm_fakes = ctx.hooks({"Com_Error": q.returns(None)})
    got = ctx.m.call(ctx.enhanced("Info_RemoveKey_Big"), [bytearray(buf), q.cstr("name")], "void", fakes=rm_fakes)
    assert not isinstance(got[0], str), f"faulted: {got[0]}"
    out = bytes(got[1][0]).split(b"\x00", 1)[0]
    # the enhanced build finishes (no fault) and removes the real "\name\x" key, leaving the long field and its value
    assert out == ("\\" + "K" * 9000 + "\\v").encode(), f"enhanced Info_RemoveKey_Big: len={len(out)} {out[:24]!r}..."


def check_remove_key_big_matches_on_normal_key(ctx):
    # a normal-length key: enhanced and original must agree (no behaviour change inside the buffer)
    s = b"\\name\\player\\rate\\25000"
    buf = (s + b"\x00").ljust(len(s) + 1 + PAD, b"\xcc")
    rm_fakes = ctx.hooks({"Com_Error": q.returns(None)})
    orig = ctx.m.call(ctx.original("Info_RemoveKey_Big"), [bytearray(buf), q.cstr("name")], "void", fakes=rm_fakes)
    enh = ctx.m.call(ctx.enhanced("Info_RemoveKey_Big"), [bytearray(buf), q.cstr("name")], "void", fakes=rm_fakes)
    assert not isinstance(orig[0], str) and not isinstance(enh[0], str), "faulted"
    assert orig[1][0] == enh[1][0], "Info_RemoveKey_Big must be unchanged for a key that fits"


CHECKS = [
    check_set_value_for_key_rejects_overflow,
    check_set_value_for_key_keeps_fitting_append,
    check_set_value_for_key_big_rejects_overflow,
    check_set_value_for_key_big_keeps_fitting_append,
    check_remove_key_big_bounds_the_key,
    check_remove_key_big_matches_on_normal_key,
]
