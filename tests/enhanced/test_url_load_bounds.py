"""P0039 (B0106, B0105): Url_Load_Work reads a download at most to its 1 MB buffer (Store MP, Direct3D build).

The worker in the enhanced build against the original, with tests/differential/test_r_state.py's models (the URL's
open, read and close, the JPEG decoder, the device):
- every input of that test (content lengths up to 3000, failed opens and reads, the bandwidth measurement): the same
  calls and writes;
- a content length over the buffer (1 MB + 1, 2 GB): refused unread, nothing decoded or uploaded, the request done and
  freed as for a failed read; the original asks the read for that many bytes into the 1 MB buffer;
- exactly 1 MB: read and decoded as the original does;
- an unknown length (-1): read to the buffer's size, decoded when the picture is smaller, refused when it fills the
  buffer; the original passes -1, which the read takes as the content length, unbounded;
- Map refused (B0105): the picture isn't written through it and it isn't unmapped; the resource is still released.
"""
import struct

import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's Url_Load_Work models are the MP build's
PATCH = "P0039"
BUFFER = 0x100000


def run(ctx, fn, **kw):
    ctx.imports(rs.WORK_IMPORTS)
    got = ctx.m.call(fn, [], "void", rs.work_setup(**kw), ctx.hooks(rs.WORK_FAKES))
    assert not isinstance(got[0], str), got[0]
    return got


def log(got):
    """The models' log (test_r_state.py's PLAY_LOG): (tag, value) in order."""
    raw = b"".join(got[2].get(rs.PLAY_LOG + k, b"\0") for k in range(0x1000))
    out = []
    for i in range(0x100):
        tag, n, value = struct.unpack("<4sIQ", raw[16 * i:16 * i + 16])
        if tag == b"\0\0\0\0":
            break
        out.append((tag, value))
    return out


def reads(got):
    return [(v >> 16) & 0xFFFFFFFF for t, v in log(got) if t == b"READ"]


def decoded(got):
    return any(t == b"JPEG" for t, _ in log(got))


def outside(ctx, got):
    """What the call wrote outside the models' log."""
    return {a: v for a, v in ctx.canon.writes(got[2]).items() if not rs.PLAY_LOG <= a < rs.PLAY_LOG + 0x1000}


def check_same_as_original(ctx):
    original, enhanced = ctx.original("Url_Load_Work"), ctx.enhanced("Url_Load_Work")
    for inp in rs.CASES:
        if inp["name"] != "Url_Load_Work":
            continue
        for case in inp["inputs"]:
            ctx.imports(rs.WORK_IMPORTS)
            fakes = ctx.hooks(rs.WORK_FAKES)
            want = ctx.m.call(original, [], "void", case["setup"], fakes)
            got = ctx.m.call(enhanced, [], "void", case["setup"], fakes)
            assert isinstance(got[0], type(want[0])), (got[0], want[0])
            assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2])


def check_oversized_is_refused_unread(ctx):
    original, enhanced = ctx.original("Url_Load_Work"), ctx.enhanced("Url_Load_Work")
    failed_read = run(ctx, enhanced, reads=(-1,))
    for length in (BUFFER + 1, 0x7FFFFFFF):
        want = run(ctx, original, opens=((True, length, 1),), reads=(3000,))
        assert reads(want) == [length], reads(want)  # the fault being fixed: that many bytes into 1 MB
        got = run(ctx, enhanced, opens=((True, length, 1),), reads=(3000,))
        assert reads(got) == [] and not decoded(got), log(got)
        # done and freed as a failed read leaves it: everything outside the models' log is the same
        assert outside(ctx, got) == outside(ctx, failed_read), length


def check_exactly_the_buffer(ctx):
    want = run(ctx, ctx.original("Url_Load_Work"), opens=((True, BUFFER, 1),), reads=(BUFFER,))
    got = run(ctx, ctx.enhanced("Url_Load_Work"), opens=((True, BUFFER, 1),), reads=(BUFFER,))
    assert reads(got) == [BUFFER] and decoded(got)
    assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2])


def check_unknown_length(ctx):
    enhanced = ctx.enhanced("Url_Load_Work")
    want = run(ctx, ctx.original("Url_Load_Work"), opens=((True, -1, 1),), reads=(3000,))
    assert reads(want) == [0xFFFFFFFF], reads(want)  # the original: unbounded
    got = run(ctx, enhanced, opens=((True, -1, 1),), reads=(3000,))
    assert reads(got) == [BUFFER] and decoded(got), log(got)
    got = run(ctx, enhanced, opens=((True, -1, 1),), reads=(BUFFER,))
    assert reads(got) == [BUFFER] and not decoded(got), log(got)


def check_refused_map_writes_nothing(ctx):
    """B0105: with Map refused the picture isn't written and Unmap isn't called; the resource is still released."""
    want = run(ctx, ctx.original("Url_Load_Work"), map_hr=0x887A0005)
    got = run(ctx, ctx.enhanced("Url_Load_Work"), map_hr=0x887A0005)
    mapped = lambda w: any(rs.PLAY_MAPPED <= a < rs.PLAY_MAPPED + 0x800 for a in w[2])
    assert mapped(want) and not mapped(got), "wrote the picture through a refused Map"
    unmaps = lambda w: [c for c in w[3] if c[:3] == ("com", "ID3D11DeviceContext", 15 * 8)]
    releases = lambda w: [c for c in w[3] if c[:2] == ("com", "ID3D11Resource") and c[2] == 2 * 8]
    assert unmaps(want) and not unmaps(got), (unmaps(want), unmaps(got))
    assert len(releases(got)) == len(releases(want)), (releases(got), releases(want))


CHECKS = [check_refused_map_writes_nothing, check_same_as_original, check_oversized_is_refused_unread, check_exactly_the_buffer, check_unknown_length]
