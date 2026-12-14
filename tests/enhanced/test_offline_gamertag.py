"""P0035 (B0136): the offline player's gamertag is its name setting (Store MP and ZM).

GdkUserGetGamertag (XUserGetGamertag's dispatch) in the enhanced build against the original:
- no user (the offline player): no GDK query; the buffer gets the `name` setting (P0025's dvar), cut to the buffer's
  size less its null, "Player" when the setting is empty, the length written with its null, and S_OK;
- no user and no buffer room: E_INVALIDARG, nothing written;
- a user: the original's call to the GDK, with the same arguments and result.
"""
import struct

import test_demonware_auth as da
import test_offline_name as on
from test_mouse import _map, read
from test_service_lifecycle import METHOD, RELEASE, user_setup

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0035"
BUF, USED = 0x31000000 + 0x1EE000, 0x31000000 + 0x1EE100


QUERIES = []


def counted_query(mu):
    QUERIES.append(1)
    return da.query_user_gamertag(mu)


def call(ctx, fn, user, size, value=None):
    dll = _map(ctx)
    s_name = next(k for k in dll if "s_name@" in k)

    def setup(w):
        user_setup(3, True)(w)
        w.write(BUF, b"\xEE" * 64)
        w.write(USED, b"\xEE" * 8)
        if value is not None:
            on.dvar_with(w, value)
            w.write(dll[s_name], struct.pack("<Q", on.DVAR))
        else:
            w.write(dll[s_name], bytes(8))
    fakes = ctx.hooks({"GdkQueryApi": counted_query, METHOD: lambda _: 0x80070057, RELEASE: lambda _: 0})
    # the GDK method's call; the query's arguments are the interface ids, wherever each build keeps them
    # (query_user_gamertag checks their bytes), so they are counted rather than compared
    seen = ctx.hooks({METHOD: "qqiqqq"})
    QUERIES.clear()
    got = ctx.m.call(fn, [user, 0, size, BUF, USED], "uint", setup, fakes, seen)
    assert not isinstance(got[0], str), got[0]
    return got


def check_offline_player_gets_its_name(ctx):
    fn = ctx.enhanced("GdkUserGetGamertag")
    for value, size, want in (("Lizard", 16, b"Lizard"), ("", 16, b"Player"), (None, 16, b"Player"),
                              ("ABCDEFGHIJKLMNOPQRSTU", 16, b"ABCDEFGHIJKLMNO"), ("Lizard", 4, b"Liz")):
        got = call(ctx, fn, 0, size, value)
        assert got[0] == 0, (value, size, hex(got[0]))
        assert not got[3] and not QUERIES, f"asked the GDK for the offline player: {got[3]}"
        text = read(got[2], BUF, len(want) + 1, b"\xEE" * (len(want) + 1))
        assert text == want + b"\0", (value, size, text)
        assert struct.unpack("<Q", read(got[2], USED, 8, b"\xEE" * 8))[0] == len(want) + 1, (value, size)


def check_no_room_is_refused(ctx):
    got = call(ctx, ctx.enhanced("GdkUserGetGamertag"), 0, 0, "Lizard")
    assert got[0] == 0x80070057, hex(got[0])
    assert not any(BUF <= a < BUF + 64 or USED <= a < USED + 8 for a in got[2]), "wrote with no room"


def check_xbox_user_is_the_gdks(ctx):
    for user in (0x1234, 0x5678):
        want = call(ctx, ctx.original("GdkUserGetGamertag"), user, 16, "Lizard")
        got = call(ctx, ctx.enhanced("GdkUserGetGamertag"), user, 16, "Lizard")
        assert got[0] == want[0], (hex(got[0]), hex(want[0]))
        canon = lambda obs: [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in obs]
        assert canon(got[3]) == canon(want[3]), (got[3], want[3])
        assert canon(got[3]), "no GDK call for a user"


CHECKS = [check_offline_player_gets_its_name, check_no_room_is_refused, check_xbox_user_is_the_gdks]
