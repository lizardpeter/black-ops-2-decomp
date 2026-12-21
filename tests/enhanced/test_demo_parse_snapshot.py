"""P0082: Demo_ParseSnapshot keeps the spawn debug buffer's length within demo.spawnDebugBuffer and ends the profile
data's lists at the end of the message (B0149, B0165).

The faithful reader copies MSG_ReadShort's value of bytes into the 16384-byte demo.spawnDebugBuffer with no check
(up to 0x7FFF, over the demo state after it, or -1 past the end of the message), and reads each list of the extra
network profile data while MSG_ReadBit is non-zero, which past the end of the message (-1) it always is. The override
drops a film with a bad length (Com_Error, nothing copied, the message overflowed) and ends a list when its bit is not
1. Well-formed files (every input of tests/differential/test_demo_parse_snapshot.py) are read exactly as the original
reads them.
"""
import struct

import test_demo_parse_snapshot as T
from test_msg_read_delta_entity import Writer

PATCH = "P0082"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "Demo_ParseSnapshot"
CFG = dict(seed=1, profile=0, message_num=50, backup=4, old_message_num=49, glasses=0, state=0, is_clip=0, inited=0,
           clip_state=0, clip_max=0x400, clip_bit=24)


def run(ctx, va, data, limit=None, **kw):
    cfg = dict(CFG, **kw)

    def setup(m):
        T.setup_common(m, ctx.build, data, cfg)
    extra = {} if limit is None else {"limit": limit}
    return ctx.m.call(va, [0, T.msg_bytes(len(data))], "void", setup, ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE),
                      **extra)


def called(ctx, result, name):
    hooks = ctx.hooks({name: ""})
    return [c for c in result[3] if c[0] in hooks]


def header(w):
    T.write_long(w, 1000)
    T.write_long(w, 2000)
    w.byte(0)
    w.byte(0)


def check_valid_files_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert want[1] == got[1], "valid file: msg differs"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid file: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid file: calls differ"
        same += 1
    assert same >= 80


def spawn_file(length, payload):
    w = Writer()
    w.buf = bytearray(T.DATA_SIZE)
    header(w)
    w.bit_(1)
    T.write_short(w, length)
    for _ in range(payload):
        w.byte(0x5A)
    w.bit_(0)
    w.bit_(0)
    return w.data()


def check_long_spawn_buffer_is_rejected(ctx):
    # 0x4100 bytes, all in the message: the original copies 0x100 past demo.spawnDebugBuffer, over
    # spawnDebugBufferPos and the demo state after it
    data = spawn_file(0x4100, 0x4100)
    a = T.A[ctx.build]
    pos = a["demo"] + T.SPAWN_POS
    want = run(ctx, ctx.original(NAME), data)
    assert not isinstance(want[0], str), want[0]
    assert any(pos + 8 <= va < pos + 0x100 for va in want[2]), "the original no longer writes past the buffer?"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str), got[0]
    buffer = a["demo"] + 0x9C674
    # writes are reported by 8-byte word: spawnDebugBufferPos (pos) shares one with the buffer's last 4 bytes
    assert not any(buffer <= va < pos - 4 for va in got[2]), "copied into the buffer"
    assert not any(pos + 8 <= va < pos + 0x100 for va in got[2]), "wrote past the buffer"
    assert struct.unpack("<i", got[1][0][:4])[0] == 1, "msg not overflowed"
    assert called(ctx, got, "Com_Error"), "film not dropped"
    assert not called(ctx, got, "Demo_SetupPlaybackForClient"), "snapshot committed"


def check_length_past_the_end_is_rejected(ctx):
    # the message ends inside the length: MSG_ReadShort gives -1, and the original's MSG_ReadData copies
    # (size_t)-1 bytes, faulting
    w = Writer()
    w.buf = bytearray(T.DATA_SIZE)
    header(w)
    w.bit_(1)
    w.byte(0x10)
    data = w.data()
    want = run(ctx, ctx.original(NAME), data)
    assert isinstance(want[0], str), "the original no longer faults on a length of -1?"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str), got[0]
    assert struct.unpack("<i", got[1][0][:4])[0] == 1, "msg not overflowed"
    assert called(ctx, got, "Com_Error"), "film not dropped"


def check_full_buffer_still_read(ctx):
    # 16384 bytes exactly: the original's largest well-formed buffer, read the same
    data = spawn_file(16384, 16384)
    want = run(ctx, ctx.original(NAME), data)
    got = run(ctx, ctx.enhanced(NAME), data)
    assert want[1] == got[1] and ctx.canon.writes(want[2]) == ctx.canon.writes(got[2])
    assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]]


def check_truncated_profile_data_ends(ctx):
    # a film with the extra network profile data, cut inside its first section: every list's bit reads -1 from then
    # on, and the original never leaves the first while loop
    w = Writer()
    w.buf = bytearray(T.DATA_SIZE)
    header(w)
    w.bit_(0)
    w.bit_(0)
    w.bit_(1)          # a third-section entry...
    w.bits(3, 5)
    w.byte(0x44)       # ...whose long is cut short
    data = w.data()
    want = run(ctx, ctx.original(NAME), data, limit=3_000_000, profile=1)
    assert isinstance(want[0], str) and "instructions" in want[0], "the original no longer loops?"
    got = run(ctx, ctx.enhanced(NAME), data, profile=1)
    assert not isinstance(got[0], str), got[0]
    assert called(ctx, got, "Demo_SetupPlaybackForClient"), "the snapshot did not finish"


CHECKS = [check_valid_files_unchanged, check_long_spawn_buffer_is_rejected, check_length_past_the_end_is_rejected,
          check_full_buffer_still_read, check_truncated_profile_data_ends]
