"""P0061: MSG_ReadBitsCompress refuses a size below 1 and caps copy/Huffman output (B0143).

Every differential input (tests/differential/test_msg_compress.py) is run original and enhanced: the enhanced build
must match the original on all of them. Then the attacks:
- size 0 and -5 in copy mode: the original uses size - 1 = -1 and hands memcpy (size_t)-1 bytes; the enhanced build
  returns -1 without reading or writing anything.
- a Huffman message with n = 0x2001 bytes (0x10008 bits) and one-bit codes: the original writes 0x10008 symbols into
  the caller's 0x10000-byte buffer (8 bytes past it); the enhanced stops at 0x10000 and returns -1.
- a copy-mode message of size 0x10002 (n = 0x10001): the original copies one byte past the 0x10000-byte buffer; the
  enhanced refuses it.
"""
import struct

import test_msg_compress as T
from harness import OBJECTS
from store_globals import STORE_BUILDS

BUILDS = list(STORE_BUILDS)
CMD = "MSG_ReadBitsCompress"


def args(from_bytes, size, to_size):
    return [bytes(from_bytes), size, bytearray(b"\xcc" * to_size)]


def call(ctx, va, a, setup=None):
    return ctx.m.call(va, a, "int", setup, ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))


def check_differential_inputs_match(ctx):
    same = 0
    for inp in T.inputs():
        setup, a = inp.get("setup"), inp["args"]
        want = call(ctx, ctx.original(CMD), a, setup)
        got = call(ctx, ctx.enhanced(CMD), a, setup)
        assert (got[0], got[1], got[2], got[3]) == (want[0], want[1], want[2], want[3]), a[:2]
        same += 1
    assert same >= 30


def check_size_below_one_is_refused(ctx):
    for size in (0, -1, -5, -0x80000000):
        for mode in (0, 1, 2):
            a = args(bytes([mode]) + b"ABCDEFGH", size, 64)
            try:
                want = call(ctx, ctx.original(CMD), a)
                original_attacked = isinstance(want[0], str) and want[0].startswith("fault")
            except (OverflowError, ValueError):
                original_attacked = True
            if mode == 0:
                assert original_attacked, f"mode 0 size {size}: the original no longer runs the huge copy"
            got = call(ctx, ctx.enhanced(CMD), a)
            assert got[0] == -1, f"mode {mode} size {size}: enhanced returned {got[0]!r}"
            assert got[1][1] == bytes(a[2]), f"mode {mode} size {size}: enhanced wrote to the output"


def check_huffman_output_is_capped(ctx):
    n = 0x2001  # 0x10008 bits, one output byte per bit
    data = b"\x00" * n
    from_bytes = bytes([1]) + data
    to_size = 0x10010
    setup = T.tree_setup(T.ONE_BIT)
    a = args(from_bytes, n + 1, to_size)
    try:
        want = call(ctx, ctx.original(CMD), a, setup)
        orig_len = want[0] if isinstance(want[0], int) else None
    except (OverflowError, ValueError):
        orig_len = None
    # The original writes 0x10008 bytes into a 0x10000-byte buffer (harness buffer is padded to 0x10010, so the
    # overrun lands in the pad and its return value shows the full 0x10008 output length).
    assert orig_len == 0x10008, f"the original no longer produces 0x10008 outputs (got {orig_len!r})"
    got = call(ctx, ctx.enhanced(CMD), a, setup)
    assert got[0] == -1, f"enhanced returned {got[0]!r}"
    out = got[1][1]
    assert out[0x10000:] == b"\xcc" * 0x10, "enhanced wrote past the 0x10000-byte output buffer"


def check_copy_past_output_is_refused(ctx):
    n = 0x10001
    from_bytes = bytes([0]) + b"A" * n
    to_size = 0x10008
    a = args(from_bytes, n + 1, to_size)
    want = call(ctx, ctx.original(CMD), a)
    assert want[0] == n and want[1][1][0x10000] == ord("A"), "the original no longer copies past 0x10000"
    got = call(ctx, ctx.enhanced(CMD), a)
    assert got[0] == -1, f"enhanced returned {got[0]!r}"
    assert got[1][1] == b"\xcc" * to_size, "enhanced wrote to the output"


CHECKS = [
    check_differential_inputs_match,
    check_size_below_one_is_refused,
    check_huffman_output_is_capped,
    check_copy_past_output_is_refused,
]
