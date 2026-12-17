"""P0046 (B0042): the screenshot resamplers honour bytesPerPixel and write nothing past the image (Store MP).

R_ResampleImage, R_UpsampleImage1D and R_ResampleImageDown1D in the enhanced build against the original:
- 3 bytes a pixel (the only caller's): R_ResampleImage in place over many sizes, larger and smaller each way, gives
  the original's image byte for byte;
- the original's upsampler writes a pixel past its source; the enhanced one writes only the destination's pixels;
- 4 bytes a pixel: each channel resampled as the first three are (the fourth equal to a 3-byte run over the fourth
  channel), where the original treats the pixels as 3 bytes apart.
"""
import random

from harness import OBJECTS

BUILDS = ["t6mp_msstore"]
PATCH = "P0046"
IMG = OBJECTS + 0x100000
SIZE = 0x20000


def image(n, seed):
    r = random.Random(seed)
    return bytes(r.randrange(256) for _ in range(n))


def run(ctx, fn, args, data):
    def setup(w):
        w.write(IMG, data + bytes(SIZE - len(data)))
    got = ctx.m.call(fn, args, "void", setup, {}, {})
    assert not isinstance(got[0], str), got[0]
    return got


def after(got, data, n):
    full = data + bytes(SIZE - len(data))
    return bytes(got[2][IMG + i][0] if IMG + i in got[2] else full[i] for i in range(n))



def check_three_bytes_matches(ctx):
    original, enhanced = ctx.original("R_ResampleImage"), ctx.enhanced("R_ResampleImage")
    r = random.Random(0x14073CA60)
    sizes = [(4, 4, 2, 2), (2, 2, 4, 4), (5, 3, 9, 7), (9, 7, 5, 3), (16, 9, 12, 7), (12, 7, 16, 9), (1, 1, 3, 2),
             (3, 2, 1, 1), (7, 7, 8, 8), (8, 8, 7, 7), (6, 4, 6, 9), (6, 9, 6, 4), (10, 3, 3, 10)]
    sizes += [(r.randrange(1, 40), r.randrange(1, 30), r.randrange(1, 40), r.randrange(1, 30)) for _ in range(40)]
    for ow, oh, nw, nh in sizes:
        n = max(ow, nw) * max(oh, nh) * 3
        data = image(ow * oh * 3, ow * 1000 + oh)
        args = [ow, oh, nw, nh, 3, IMG]
        want, got = run(ctx, original, args, data), run(ctx, enhanced, args, data)
        assert after(got, data, nw * nh * 3) == after(want, data, nw * nh * 3), (ow, oh, nw, nh)


def check_upsample_stays_in_its_image(ctx):
    """Compared by value (the journal records whole 8-byte words): outside the destination's pixels every byte keeps
    its value in the enhanced build, where the original's copy changes the pixel after the source."""
    for old, new in ((4, 8), (3, 7), (1, 5), (10, 11)):
        data = image(old * 3, old)
        args = [old, new, 1, 3, IMG, IMG + 0x1000]
        n = 0x1000 + new * 3 + 16
        before = (data + bytes(SIZE))[:n]
        want = after(run(ctx, ctx.original("R_UpsampleImage1D"), args, data), data, n)
        got = after(run(ctx, ctx.enhanced("R_UpsampleImage1D"), args, data), data, n)
        if old > 1 or data[0:3] != bytes(3):
            assert want[old * 3:old * 3 + 3] != before[old * 3:old * 3 + 3], "the original's copy past the source"
        outside = [i for i in range(n) if not 0x1000 <= i < 0x1000 + new * 3 and got[i] != before[i]]
        assert not outside, (old, new, outside)
        assert got[0x1000:0x1000 + new * 3] == want[0x1000:0x1000 + new * 3], (old, new)


def check_four_bytes_a_pixel(ctx):
    enhanced = ctx.enhanced("R_ResampleImage")
    for ow, oh, nw, nh in ((5, 3, 9, 7), (9, 7, 5, 3), (4, 4, 4, 8)):
        rgba = image(ow * oh * 4, ow * 7 + oh)
        got = after(run(ctx, enhanced, [ow, oh, nw, nh, 4, IMG], rgba), rgba, nw * nh * 4)
        # the same image as three bytes (the first three channels) and as the fourth channel padded to three
        rgb = b"".join(rgba[i:i + 3] for i in range(0, len(rgba), 4))
        alpha = b"".join(bytes([rgba[i + 3]]) * 3 for i in range(0, len(rgba), 4))
        want_rgb = after(run(ctx, enhanced, [ow, oh, nw, nh, 3, IMG], rgb), rgb, nw * nh * 3)
        want_a = after(run(ctx, enhanced, [ow, oh, nw, nh, 3, IMG], alpha), alpha, nw * nh * 3)
        assert b"".join(got[i:i + 3] for i in range(0, len(got), 4)) == want_rgb, (ow, oh, nw, nh)
        assert bytes(got[i + 3] for i in range(0, len(got), 4)) == want_a[::3], (ow, oh, nw, nh)


CHECKS = [check_three_bytes_matches, check_upsample_stays_in_its_image, check_four_bytes_a_pixel]
