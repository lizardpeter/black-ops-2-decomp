"""P0105 (B0088 to B0093): the movie player's textures when something fails (Store MP, Direct3D build).

Every input of the faithful tests (tests/differential/test_r_state.py) whose outcome the patch doesn't change gives the
original's; the ones it does are checked for what it promises.
"""
import struct

import faithful_cases as fc
import test_r_state as rs

BUILDS = ["t6mp_msstore"]
PATCH = "P0105"
IMAGE, PLAYBACK, MAPPED = rs.PLAY_IMAGE, rs.PLAY_PLAYBACK, rs.PLAY_MAPPED


def play(ctx, name, args, setup, fn=None):
    got = fc.run(ctx, fn or ctx.enhanced(name), fc.case(rs, name), args, setup)
    assert not isinstance(got[0], str), got[0]
    return got


def written(got, a, n):
    return [got[2].get(a + i, b"")[:1] for i in range(n)]


def failing(setup, slot, hr=-1):
    """The setup with one of the device's creates failing, its output left alone."""
    def run(w):
        real = rs.play_model

        def model(*a, **kw):
            m = real(*a, **kw)
            m.results[("ID3D11Device", slot * 8)] = lambda call: hr
            return m
        rs.play_model = model
        try:
            setup(w)
        finally:
            rs.play_model = real
    return run


def check_video_the_rest_is_the_original(ctx):
    assert fc.same(ctx, rs, "WebM_UpdateImageTexture") > 8
    # the inputs over four seconds behind (B0090) and with a failed Map (B0089) differ
    late = [i for i, inp in enumerate(fc.case(rs, "WebM_Frame")["inputs"])
            if start_time(ctx, inp, True) != start_time(ctx, inp, False)]
    assert 1 <= len(late) <= 12, late
    last = len(fc.case(rs, "WebM_Frame")["inputs"]) - 1
    assert fc.same(ctx, rs, "WebM_Frame", lambda i, inp: i in late or i == last) > 50


def start_time(ctx, inp, enhanced):
    fn = (ctx.enhanced if enhanced else ctx.original)("WebM_Frame")
    got = play(ctx, "WebM_Frame", inp["args"], inp["setup"], fn)
    return written(got, PLAYBACK + 0x28F0, 8)


def check_video_no_playback(ctx):
    got = play(ctx, "WebM_Frame", [0], rs.play_frame_setup())
    assert got[0] == 0 and not written(got, PLAYBACK, 1)[0]


def check_video_failed_map(ctx):
    """The frame is taken off the queue and the movie goes on, but nothing is written or unmapped."""
    got = play(ctx, "WebM_Frame", [PLAYBACK], rs.play_frame_setup(map_hr=-1))
    ok = play(ctx, "WebM_Frame", [PLAYBACK], rs.play_frame_setup())
    assert written(got, PLAYBACK + 0x2924, 4) == written(ok, PLAYBACK + 0x2924, 4) != [b""] * 4
    pattern = [bytes([(i * 29 + 3) & 0xFF]) for i in range(0x40)]
    assert [w or p for w, p in zip(written(got, MAPPED, 0x40), pattern)] == pattern
    assert written(ok, MAPPED, 0x40) != written(got, MAPPED, 0x40)


def check_video_failed_texture(ctx):
    for slot in (5, 7):  # CreateTexture2D, CreateShaderResourceView
        setup = failing(rs.play_frame_setup(desc=(0, 6, 2)), slot)
        got = play(ctx, "WebM_Frame", [PLAYBACK], setup)
        assert written(got, IMAGE, 8) == [b"\0"] * 8, slot  # no texture, rather than the released one
        got = play(ctx, "WebM_Clear", [IMAGE, ("f", 0.5), ("f", 0.5), ("f", 0.5)],
                   failing(rs.play_clear_setup(desc=(0, 12, 4)), slot))
        assert written(got, IMAGE, 8) == [b"\0"] * 8, slot


def check_video_resync(ctx):
    """A movie 9 s behind starts again from the frame it shows: the next frame is due when it should be."""
    got = play(ctx, "WebM_Frame", [PLAYBACK], rs.play_frame_setup(start=100, ticks=(9000,)))
    start, = struct.unpack("<q", b"".join(written(got, PLAYBACK + 0x28F0, 8)))
    assert start == 9000 - 10, start  # the frame of 10 ms is the clock's now
    original = play(ctx, "WebM_Frame", [PLAYBACK], rs.play_frame_setup(start=100, ticks=(9000,)),
                    ctx.original("WebM_Frame"))
    start, = struct.unpack("<q", b"".join(written(original, PLAYBACK + 0x28F0, 8)))
    assert start == 9000 - 10 + 4000, start


def check_video_clear_colours(ctx):
    for rgb, y, u, v in (((1, 0, 0), 76, 85, 255), ((0, 0, 1), 29, 255, 107), ((0, 0, 0), 0, 128, 128),
                         ((1, 1, 1), 255, 128, 128), ((0, 1, 0), 149, 44, 21)):
        got = play(ctx, "WebM_Clear", [IMAGE, *[("f", float(c)) for c in rgb]], rs.play_clear_setup())
        value = [got[2].get(MAPPED + at, b"\0")[0] for at in (0, 8, 8 + 2 * 16)]
        assert all(abs(a - b) <= 1 for a, b in zip(value, (y, u, v))), (rgb, value, (y, u, v))


def check_video_camera_rows(ctx):
    """Rows at the texture's pitch: with a pitch of width * 4 the original's picture, with a padded one unsheared."""
    name = "WebM_FrameAllAutoFrames"
    tight = play(ctx, name, [], rs.play_all_setup(pitch=16))
    want = play(ctx, name, [], rs.play_all_setup(pitch=16), ctx.original(name))
    assert written(tight, MAPPED, 48) == written(want, MAPPED, 48) != [b""] * 48
    padded = play(ctx, name, [], rs.play_all_setup(pitch=64))
    for row in range(3):
        assert written(padded, MAPPED + 64 * row, 16) == written(tight, MAPPED + 16 * row, 16), row


CHECKS = [check_video_the_rest_is_the_original, check_video_no_playback, check_video_failed_map,
          check_video_failed_texture, check_video_resync, check_video_clear_colours, check_video_camera_rows]
