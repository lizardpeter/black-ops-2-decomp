"""P0040 (B0115): the high-resolution screenshot never writes past its buffer (Store MP, Direct3D build).

Demo_HiResScreenshotInternal in the enhanced build against the original, with tests/differential/test_jpeg_screenshot.py's
models, its encoder fakes writing a pattern of the length they return (so the JPEG's bytes can be compared):
- pictures that fit (each attempt's header, stripes and end within the buffer): the same result, size, bytes in the
  buffer, calls (less the encoder's output pointer, scratch memory here) and other writes;
- pictures that don't: no byte written past the buffer's end, where the original writes up to the whole overrun; a
  retry at lower quality whenever a piece doesn't fit, so a later attempt that fits gives the same picture as the
  original's; never Com_Error, which the original raises once the overrun reaches 32 KB.
"""
import random
import struct

import test_jpeg_screenshot as js

BUILDS = ["t6mp_msstore"]  # the faithful test's models are the MP build's
PATCH = "P0040"
SCRATCH = js.OBJECTS + 0x160000  # what VirtualAlloc gives the enhanced build's scratch
SCRATCH_END = js.OBJECTS + 0x1E0000
ALLOCS = []


def pattern(attempt, piece, n):
    return bytes((attempt * 31 + piece * 7 + i) & 0xFF for i in range(n))


def begin_writing(mu):
    st = js.STATE
    attempt = st["attempt"]
    header = st["begins"][min(attempt, len(st["begins"]) - 1)][0]
    out = js.arg(mu, 1)
    res = js.begin(mu)
    st["m"].program_write(out, pattern(attempt, 0, header))
    return res


def chunk_writing(mu):
    st = js.STATE
    piece = st["chunk"] + 1
    n = st["chunks"][(st["attempt"] - 1 + st["chunk"]) % len(st["chunks"])]
    out = js.arg(mu, 0)
    res = js.chunk(mu)
    st["m"].program_write(out, pattern(st["attempt"], piece, n))
    return res


def virtual_alloc(m, mu):
    ALLOCS.append(js.arg(mu, 1))
    js.result(mu, SCRATCH)


FAKES = dict(js.FAKES, **{"?begin@jpeg_encode@@QEAAPEAEPEAEHHH@Z": begin_writing,
                          "jpeg_screenshot_chunk": chunk_writing})
IMPORTS = dict(js.IMPORTS, **{"kernel32.dll!VirtualAlloc": (virtual_alloc, 4)})
ENCODER = ("?begin@jpeg_encode@@QEAAPEAEPEAEHHH@Z", "jpeg_screenshot_chunk")


def params(size, header, chunks, tile=(16, 8), height=16, later=0x20):
    bools = (1, 0)
    return {"begins": [(header, 0x12345678, 8), (later, 0x12345678, 8), (later, 0x12345678, 8)], "chunks": chunks,
            "alloc": js.FRAME, "have_textures": 0, "have_event": 0, "have_yuv": 0, "hide_game": 0, "hide_demo": 0,
            "tile_w": tile[0], "tile_h": tile[1], "aspect": 1.0,
            "dvars": {"r_bloomTweaks": bools, "vc_RGBH": (None, 0), "vc_RGBL": (None, 0), "vc_YH": (None, 0),
                      "vc_YL": (None, 0), "r_poisonFX_debug_enable": bools, "r_superFlareDraw": bools,
                      "r_forceLod": (6, 2)}}


def run(ctx, fn, size, p, height=16):
    ctx.imports(IMPORTS)
    ALLOCS.clear()
    got = ctx.m.call(fn, [0, height, bytes(4), js.OUT, size, 0], "bool", js.demo_setup(p), ctx.hooks(FAKES),
                     ctx.hooks(js.SEEN))
    assert not isinstance(got[0], str), got[0]
    return got


def outside_logs(ctx, got):
    """The call's writes, less the import log and the scratch memory (the enhanced build's own)."""
    return {a: v for a, v in ctx.canon.writes(got[2]).items()
            if not js.LOG <= a < js.LOG + 0x10000 and not SCRATCH <= a < SCRATCH_END}


def calls(ctx, got):
    """The calls, the encoder's output pointer left out (the buffer in the original, scratch here)."""
    begins, chunks = ctx.hooks({ENCODER[0]: ""}), ctx.hooks({ENCODER[1]: ""})
    out = []
    for c in got[3]:
        if not isinstance(c[0], int):
            out.append(tuple(c))
            continue
        args = list(c[1:])
        if c[0] in begins:
            del args[1]
        elif c[0] in chunks:
            del args[0]
        out.append((ctx.canon.code(c[0]),) + tuple(args))
    return out


def fitting():
    r = random.Random(0x5DF940)
    out = []
    for _ in range(40):
        size = r.choice([0x400, 0x2000, 0x4000])
        tile = r.choice([(16, 8), (20, 16), (64, 48), (12, 10)])
        height = r.choice([16, 32, 48, tile[1]])
        stripes = (height + 15) // 16
        budget = size - 0x40 - 16
        chunks = [r.randrange(0, max(1, budget // max(stripes, 1))) for _ in range(r.randrange(1, 4))]
        out.append((size, params(size, r.choice([0x10, 0x20, 0x40]), chunks, tile), height))
    return out


def check_fitting_pictures_match(ctx):
    original, enhanced = ctx.original("Demo_HiResScreenshotInternal"), ctx.enhanced("Demo_HiResScreenshotInternal")
    for size, p, height in fitting():
        want, got = run(ctx, original, size, p, height), run(ctx, enhanced, size, p, height)
        assert got[0] == want[0] == 1, (got[0], want[0], p["chunks"])
        assert outside_logs(ctx, got) == outside_logs(ctx, want), p["chunks"]
        assert calls(ctx, got) == calls(ctx, want), (got[3], want[3])


def check_overruns_stay_in_the_buffer(ctx):
    original, enhanced = ctx.original("Demo_HiResScreenshotInternal"), ctx.enhanced("Demo_HiResScreenshotInternal")
    error = ctx.hooks({"Com_Error": ""})
    size = 0x400
    cases = [
        (size + 4, [0x10], 0x20),        # the header alone doesn't fit, the next attempt does
        (0x20, [size], 0x20),            # a stripe that doesn't fit: every attempt
        (0x20, [size + 0x9000], 0x20),   # an overrun past 32 KB: the original's Com_Error
        (0x20, [0x100, size], 0x20),     # the first stripe fits, the second doesn't
        (0x20, [size - 0x20 - 1], 0x20),  # the stripe fits, the end marker doesn't
    ]
    for header, chunks, later in cases:
        p = params(size, header, chunks, later=later)
        want, got = run(ctx, original, size, p), run(ctx, enhanced, size, p)
        past = [a for a in got[2] if js.OUT + size <= a < js.OUT + size + 0x20000]
        assert not past, (header, chunks, f"{len(past)} bytes past the buffer")
        assert not any(isinstance(c[0], int) and c[0] in error for c in got[3]), (header, chunks)
        if chunks[-1] >= size + 0x8000:  # the fault being fixed: written past the end, then the error
            assert any(isinstance(c[0], int) and c[0] in error for c in want[3]), want[3]
        if header > size:  # the original writes the header past the end too, then retries
            assert any(js.OUT + size <= a < js.OUT + size + 0x20000 for a in want[2])
            assert got[0] == want[0] == 1, (got[0], want[0])
    # the scratch is one allocation sized for the frame's stripes, given back once
    assert len(ALLOCS) == 1 and ALLOCS[0] >= 0x1000, ALLOCS


CHECKS = [check_fitting_pictures_match, check_overruns_stay_in_the_buffer]
