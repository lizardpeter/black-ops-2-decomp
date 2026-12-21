"""P0084: Demo_ReadFooter keeps a film's footer inside the film and its contents within their arrays, and checks the
header read just before it (B0168, B0169).

The faithful reader takes the footer's size from the end of the film with no bound, copies its block into the 64 KB
compressedMsgBuf and gives the decompressor its expanded size unchecked, and fills the tagged players (30), connected
players (50), bookmarks (2500) and helicopter patches (32, copied on into heli_height_lock_patches) for whatever
counts the footer gives. The override treats any of those as an invalid film, as it does a wrong version. Well-formed
footers (every input of tests/differential/test_demo_read_footer.py) are read exactly as the original reads them.
"""
import random
import struct

import test_demo_read_footer as T

PATCH = "P0084"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "Demo_ReadFooter"
FOOTER_END = 0x200F8 + 0xADC8  # demo.footer ends here


def run(ctx, va, film, handle=1, max_clients=None, default_client=None):
    cfg = dict(header_version=1, film=film, read_pos=0)

    def setup(m):
        T.setup_common(m, ctx.build, cfg)
        d = T.A[ctx.build]["demo"]
        if max_clients is not None:
            m.u32(d + T.VERSION + 4, max_clients)
        if default_client is not None:
            m.u32(d + T.VERSION + 8, default_client & 0xFFFFFFFF)
    return ctx.m.call(va, [b"films/x\0", handle], "bool", setup, ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))


def called(ctx, result, name):
    hooks = ctx.hooks({name: ""})
    return [c for c in result[3] if c[0] in hooks]


def check_valid_footers_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "bool", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "bool", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert want[0] == got[0], "valid footer: answer differs"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid footer: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid footer: calls differ"
        same += 1
    assert same >= 300


def check_too_many_patches_is_rejected(ctx):
    # 40 helicopter patches: the original writes eight past demo.footer.heliPatches, past the end of the footer
    msg = T.footer_message(random.Random(1), 1, (0, 0, 0, 40), short=True)
    film = T.film(random.Random(2), 1, 1, 1, msg)
    end = T.A[ctx.build]["demo"] + FOOTER_END
    want = run(ctx, ctx.original(NAME), film)
    assert want[0] is True or want[0] == 1
    assert any(end <= va < end + 8 * 0x18 for va in want[2]), "the original no longer writes past the footer?"
    got = run(ctx, ctx.enhanced(NAME), film)
    assert not got[0], "accepted"
    assert not any(end <= va < end + 8 * 0x18 for va in got[2]), "wrote past the footer"
    assert called(ctx, got, "Com_Error"), "film not dropped"


def check_other_counts_are_rejected(ctx):
    for counts in ((31, 0, 0, 0), (0, 51, 0, 0), (0, 0, 2501, 0)):
        msg = T.footer_message(random.Random(3), 1, counts, short=True)
        got = run(ctx, ctx.enhanced(NAME), T.film(random.Random(4), 1, 1, 1, msg), handle=0)
        assert not isinstance(got[0], str) and not got[0], f"{counts} accepted"


def check_long_block_is_rejected(ctx):
    # a footer block of 0x10100 bytes: the original copies 0x100 bytes past compressedMsgBuf, over demo.playback
    msg = T.footer_message(random.Random(5), 1, (0, 0, 0, 0), short=True)
    msg += b"\x41" * (0x10100 - len(msg))
    film = T.film(random.Random(6), 1, 1, 1, msg)
    playback = T.A[ctx.build]["demo"] + 0xB0680
    want = run(ctx, ctx.original(NAME), film)
    assert any(playback <= va < playback + 8 for va in want[2]), "the original no longer overwrites demo.playback?"
    got = run(ctx, ctx.enhanced(NAME), film)
    assert not got[0] and not any(playback <= va < playback + 0x100 for va in got[2])
    assert not called(ctx, got, "Com_DecompressWithZLib")


def check_footer_size_outside_the_film_is_rejected(ctx):
    # the footer says it is 0x7FFF0000 bytes long: the original reads far before the film and faults
    film = bytes(32) + struct.pack("<ii", 0x7FFF0000, 1)
    want = run(ctx, ctx.original(NAME), film)
    assert isinstance(want[0], str), "the original no longer faults?"
    got = run(ctx, ctx.enhanced(NAME), film)
    assert not isinstance(got[0], str) and not got[0] and called(ctx, got, "Com_Error")


def check_header_outside_the_players_is_rejected(ctx):
    # the header read just before: a player count over the snapshot's 18 player states, or a default client that
    # isn't one of the players, makes the film invalid; 18 players with client 17, or none (-1), is fine
    msg = T.footer_message(random.Random(7), 1, (0, 0, 0, 0), short=True)
    film = T.film(random.Random(8), 1, 1, 1, msg)
    for max_clients, default_client, ok in ((19, -1, False), (255, 0, False), (18, 18, False), (4, -2, False),
                                            (18, 17, True), (18, -1, True), (0, -1, True)):
        got = run(ctx, ctx.enhanced(NAME), film, handle=0, max_clients=max_clients, default_client=default_client)
        assert not isinstance(got[0], str), got[0]
        assert bool(got[0]) == ok, (max_clients, default_client, got[0])


CHECKS = [check_valid_footers_unchanged, check_header_outside_the_players_is_rejected, check_too_many_patches_is_rejected, check_other_counts_are_rejected,
          check_long_block_is_rejected, check_footer_size_outside_the_film_is_rejected]
