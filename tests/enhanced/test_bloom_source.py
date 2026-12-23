"""P0124 (B0205): above 720 lines the bloom starts from the scene brought to 720 lines (Store MP, Direct3D).

- R_InitRenderTargets makes target 71, 720 lines high at the scene's shape, only for a scene of more lines, and leaves it
  empty when the device refuses; every other call is the original's.
- RB_BloomLDR with that target draws one pass more, first: the scene into target 71 with the averaging material. Every
  pass after it is the one drawn at 720 lines without the target, so the bloom's look is the original's at 720.
- That pass's taps, through a bilinear sampler, read every pixel of scenes of up to 2880 lines about evenly. The original's
  first pass never reads a third of the lines and columns of a 1080 or a 2160-line scene.
"""
import struct
import test_bloom
import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machines are the MP build's
PATCH = "P0124"
TARGET, LINES = 71, 720
SCENE = 1280 - 37 * 7, 720 - 11 * 7  # what bloom_setup makes of target 7 for a size of 1280 by 720


def bloom_case(size, source, **kw):
    base = rs.bloom_setup(size=size, **kw)

    def setup(w):
        base(w)
        if source:
            for t in range(58):  # the chain's targets don't follow the scene's size
                if t != 7:
                    w.write(rs.RENDER_TARGETS + 0x20 * t + 0x18, struct.pack("<HH", max(0, 1280 - 37 * t), max(0, 720 - 11 * t)))
            w.write(rs.RENDER_TARGETS + 0x20 * TARGET, struct.pack("<QQQHHI", 0x7000 + TARGET, 0x8000 + TARGET, 0,
                                                                   source[0], source[1], 0))
    return {"args": [rs.LUT_VIEW], "setup": setup}


def check_bloom(ctx):
    fn = ctx.enhanced("RB_BloomLDR")
    for kw in ({}, {"hq": 1}, {"dof": 1}, {"txaa": 1}, {"fxaa": 1, "darkness": 1}, {"infrared": 1}, {"gpus": 2}):
        plain, plain_other = test_bloom.passes(ctx, fn, bloom_case((1280, 720), None, **kw))
        got, other = test_bloom.passes(ctx, fn, bloom_case((2560, 1440), SCENE, **kw))
        first, rest = got[0], got[1:]
        convolution = plain[1][1] if not kw.get("hq") else None
        assert first[0] == TARGET and (convolution is None or first[1] == convolution), (kw, first[:2])
        x, y = 0.25 / SCENE[0], 0.25 / SCENE[1]
        want = struct.unpack("<4f", struct.pack("<4f", -x, -y, x, y))
        assert all(abs(a - b) < 1e-9 for a, b in zip(first[2][4:8], want)), (kw, first[2][4:8])
        assert [r[:2] for r in rest] == [p[:2] for p in plain], kw
        # the tap constants of the first two passes are for the source's size, which is the plain one's scene
        for k in range(2):
            assert rest[k][2][4:8] == plain[k][2][4:8], (kw, k, rest[k][2], plain[k][2])
        if kw.get("hq"):
            assert rest[0][2][4:20] == plain[0][2][4:20]
        images = lambda p: struct.unpack("<7Q", p[3])
        assert 0x7000 + TARGET in images(rest[0]) and 0x7000 + TARGET not in images(first), kw
        assert len(other) == len(plain_other) + (kw.get("gpus") == 2), kw  # its clear, once, with more than one GPU


def check_targets(ctx):
    c = next(c for c in rs.CASES if c["name"] == "R_InitRenderTargets")
    made = []

    def image_setup(mu):
        reg = rs.x86
        image = mu.reg_read(reg.UC_X86_REG_RCX)
        made.append((image, mu.reg_read(reg.UC_X86_REG_EDX), mu.reg_read(reg.UC_X86_REG_R8D)))
        mu.mem_write(image, struct.pack("<Q", state["view"]))
        name, = struct.unpack("<Q", bytes(mu.mem_read(image + 0x58, 8)))
        assert bytes(mu.mem_read(name, 12)) == b"$bloom_mip0\0"
    state = {}
    fakes = dict(c["fakes"], Store_ImageSetup=image_setup, Image_Release=lambda mu: state.update(released=True))
    for scene, width in (((1280, 720), 0), ((1024, 600), 0), ((1920, 1080), 1280), ((2560, 1440), 1280), ((3440, 1440), 1720),
                         ((3840, 2160), 1280), ((1600, 1200), 960)):
        for refuse in (False, True):
            base = rs.init_render_targets_setup(scene=scene)

            def setup(w):
                base(w)
                state.clear()
                state["view"] = w.m._com.new("ID3D11View")
                if refuse:
                    normal = w.m._com.results[("ID3D11Device", 9 * 8)]
                    count = [0]

                    def views(call):
                        count[0] += 1
                        return normal(call) if count[0] == 1 else 0x8007000E  # E_OUTOFMEMORY, after the back buffer's
                    w.m._com.results[("ID3D11Device", 9 * 8)] = views
            made.clear()
            ctx.imports(c["imports"])
            seen = {}
            fakes["R_CreateDepthReadImage"] = lambda mu: seen.update(t=bytes(mu.mem_read(rs.RENDER_TARGETS + 0x20 * TARGET, 32)))
            got = ctx.m.call(ctx.enhanced("R_InitRenderTargets"), [], "void", setup, ctx.hooks(fakes), ctx.hooks(c["observe"]))
            assert not isinstance(got[0], str), got[0]
            image, view, _, w_, h_, _ = struct.unpack("<QQQHHI", seen["t"])
            if not width:
                assert not made and not image and not view, (scene, made)
            else:
                assert [m[1:] for m in made] == [(width, LINES)], (scene, made)
                if refuse:
                    assert not image and state.get("released"), scene
                else:
                    assert image == made[0][0] and view and (w_, h_) == (width, LINES), (scene, w_, h_)


def weights(source, target, offsets):
    """How much of `target` pixels' average each of `source` pixels is, along one axis, with taps at offsets (in the
    axis's length) through a bilinear sampler"""
    out = [0.0] * source
    for i in range(target):
        for o in offsets:
            at = ((i + 0.5) / target + o) * source - 0.5
            low = int(at // 1)
            for k, part in ((low, 1 - (at - low)), (low + 1, at - low)):
                out[min(max(k, 0), source - 1)] += part / len(offsets)
    return [v * source / target for v in out]


def check_every_pixel_read(ctx):
    for lines in (900, 1080, 1200, 1440, 1600, 2160, 2880):
        w = weights(lines, LINES, (-0.25 / LINES, 0.25 / LINES))[4:-4]
        assert min(w) > 0.6 and max(w) < 1.6, (lines, min(w), max(w))
        old = weights(lines, 360, (-1 / lines, 1 / lines))[12:-12]
        unread = sum(v < 1e-6 for v in old) / len(old)
        assert abs(unread - {1080: 1 / 3, 1600: 0.1, 2160: 1 / 3, 2880: 0.5}.get(lines, 0)) < 0.01, (lines, unread)


CHECKS = [check_bloom, check_targets, check_every_pixel_read]
