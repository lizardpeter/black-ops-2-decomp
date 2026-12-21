"""P0083: Demo_Load reads a film's blocks only within the film and the 64 KB buffers (B0167).

The faithful loader copies a block's compressed size from the file into the 64 KB demo.memBlock.compressedMsgBuf
with memcpy and passes the expanded size as the decompressor's room in the 64 KB msgBuf0, with no check of either or
of the end of the film in memory. The override drops a film whose block doesn't fit (Com_Error, nothing copied, the
message overflowed). Well-formed films (every input of tests/differential/test_demo_load.py) load exactly as before.
"""
import struct

import test_demo_load as T

PATCH = "P0083"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "Demo_Load"
FAKES = dict(T.FAKES, Com_Error=lambda mu: None)
OBSERVE = dict(T.OBSERVE, Com_Error="is")


def run(ctx, va, cfg):
    def setup(m):
        T.setup_common(m, ctx.build, cfg)
    return ctx.m.call(va, [], "void", setup, ctx.hooks(FAKES), ctx.hooks(OBSERVE))


def called(ctx, result, name):
    hooks = ctx.hooks({name: ""})
    return [c for c in result[3] if c[0] in hooks]


def film(data):
    return dict(inited=0, clip_state=0, preview_at=0, clip=bytes(8), file=data, file_at=0, msg_init=1, total=0)


def check_valid_films_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], ctx.hooks(FAKES), ctx.hooks(OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], ctx.hooks(FAKES), ctx.hooks(OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid film: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid film: calls differ"
        same += 1
    assert same >= 20


def check_long_block_is_rejected(ctx):
    # a compressed size of 0x10100, all of it in the film: the original copies 0x100 bytes past compressedMsgBuf,
    # over demo.playback
    size = 0x10100
    cfg = film(struct.pack("<ii", size, 0x100) + bytes([0x41]) * size)
    playback = T.A[ctx.build]["demo"] + T.PLAYBACK
    want = run(ctx, ctx.original(NAME), cfg)
    assert any(playback <= va < playback + 8 for va in want[2]), "the original no longer overwrites demo.playback?"
    got = run(ctx, ctx.enhanced(NAME), cfg)
    assert not isinstance(got[0], str), got[0]
    assert not any(playback <= va < playback + 0x100 for va in got[2]), "wrote past compressedMsgBuf"
    assert called(ctx, got, "Com_Error") and not called(ctx, got, "Com_DecompressWithZLib")


def check_large_expanded_size_is_rejected(ctx):
    # an expanded size of 0x20000: the original lets the decompressor write that much into the 64 KB msgBuf0
    cfg = film(struct.pack("<ii", 4, 0x20000) + b"abcd")
    want = run(ctx, ctx.original(NAME), cfg)
    assert [c for c in called(ctx, want, "Com_DecompressWithZLib") if 0x20000 in c[1:]], "original's room changed?"
    got = run(ctx, ctx.enhanced(NAME), cfg)
    assert called(ctx, got, "Com_Error") and not called(ctx, got, "Com_DecompressWithZLib")


def check_block_past_the_end_is_rejected(ctx):
    # the block says 0x1000 bytes but the film has 16 left: the original copies past the end of the film
    cfg = film(struct.pack("<ii", 0x1000, 0x1000) + bytes(16))
    got = run(ctx, ctx.enhanced(NAME), cfg)
    assert not isinstance(got[0], str), got[0]
    assert called(ctx, got, "Com_Error") and not called(ctx, got, "Com_DecompressWithZLib")


def check_zero_blocks_to_the_end_are_rejected(ctx):
    # nothing but zero sizes: the original reads on past the end of the film looking for a block
    cfg = film(bytes(64))
    want = run(ctx, ctx.original(NAME), cfg)
    assert isinstance(want[0], str) or called(ctx, want, "Com_DecompressWithZLib"), "original stopped at the end?"
    got = run(ctx, ctx.enhanced(NAME), cfg)
    assert not isinstance(got[0], str), got[0]
    assert called(ctx, got, "Com_Error") and not called(ctx, got, "Com_DecompressWithZLib")


CHECKS = [check_valid_films_unchanged, check_long_block_is_rejected, check_large_expanded_size_is_rejected,
          check_block_past_the_end_is_rejected, check_zero_blocks_to_the_end_are_rejected]
