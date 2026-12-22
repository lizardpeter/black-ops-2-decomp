"""P0116: RB_BloomLDR draws one pass less and r_bloomHiQuality's first pass is even (Store MP).

- B0079: the original's convolution of target 40 into 42, which the blur overwrites unread, is not drawn. Every other
  pass has the original's target, material, images and tap constants, in the same order.
- B0078: the sixteen taps are at 0.875 and 2.625 texels on all four sides (the original has 2.875 for two of them).
"""
import struct
import faithful_cases as F
import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machines are the MP build's
PATCH = "P0116"
NAME = "RB_BloomLDR"
STATE = 5 * 16 + 5 * 2 + 7 * 8 + 12


def passes(ctx, fn, inp):
    """[(target, material, constants 85 and 107-110, images, viewport state)] as each pass was drawn; other calls"""
    c = F.case(rs, NAME)
    got = F.run(ctx, fn, c, inp["args"], inp["setup"])
    assert not isinstance(got[0], str), got[0]
    log = b"".join(got[2].get(rs.BLOOM_LOG + i, b"\0") for i in range(rs._bloom["used"]))
    names = ctx.hooks({n: n for n in c["observe"]})
    out, other, target, at = [], [], None, 0
    for call in got[3]:
        name = names.get(call[0])
        if name == "R_SetRenderTarget":
            target = call[2]
        elif name == "RB_FullScreenColoredFilter":
            at = log.index(b"FLTR", at) + 4
            s = log[at:at + STATE]
            at += STATE
            out.append((target, call[1], struct.unpack("<20f", s[:80]), s[90:146], s[146:]))
        else:
            other.append((name,) + tuple(call[1:]))
    return out, other


def check_passes(ctx):
    n = hq = 0
    for i, inp in enumerate(F.case(rs, NAME)["inputs"]):
        want, others = passes(ctx, ctx.original(NAME), inp)
        got, got_others = passes(ctx, ctx.enhanced(NAME), inp)
        drop = [k for k in range(len(want) - 1) if want[k][0] == 42 and want[k + 1][0] == 43]
        assert len(drop) == 1, (i, [w[0] for w in want])
        del want[drop[0]]
        assert [w[:2] for w in got] == [w[:2] for w in want], i
        assert got_others == others, i
        for k, (g, w) in enumerate(zip(got, want)):
            assert g[3:] == w[3:], (i, k)
            # the first pass sets 107-110, the convolution 107-109, the rest 107 and 108 at most; what is left in
            # the others is an earlier pass's
            used = {0: 20, 1: 16}.get(k, 12)
            gc, wc = g[2][:used], w[2][:used]
            if k == 0 and abs(wc[4]) > 0 and want[0][1] == 0x6200 + 0x10 * HQ:
                taps = [abs(v) for v in gc[4:]]
                if not all(0 < v < float("inf") for v in taps):
                    continue  # no screen, no taps
                for axis in (0, 2):
                    far, near = {round(taps[4 * r + axis] / taps[4 * r + axis + 1], 4) for r in range(4)}, None
                    assert far == {3.0}, (i, far)
                even = [v for v in range(16) if gc[4 + v] != wc[4 + v] and gc[4 + v] == gc[4 + v]]
                assert all(v % 4 == 2 for v in even), (i, even)
                hq += 1
                continue
            assert struct.pack("<%df" % used, *gc) == struct.pack("<%df" % used, *wc), (i, k, gc, wc)
        n += 1
    assert n == len(F.case(rs, NAME)["inputs"]) and hq >= 5, (n, hq)


HQ = 1
CHECKS = [check_passes]
