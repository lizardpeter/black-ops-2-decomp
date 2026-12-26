"""P0194: the HDR picture (docs/hdr.md; Store MP and ZM).

The shaders (tools/shaders/hdr.hlsl), run from the bytes in enhanced/hdr_dxbc.h by tools/shaders/sm4.py:
- apply_ps and apply_hq_ps against the game's last pass over the scene, written out here: what it gives where the light is
  0.75 or less; above that, the same graded colour, brighter by what the game's squeeze took away; the alpha the game's;
- present_ps's signal, decoded: white where it is set, twice the value four times the light, nothing past the display's
  peak, brighter light never darker, the colour of a highlight kept, and not a number shown as black;
- sdr_ps: the frame, cut off at white.
The header is of this hdr.hlsl (compile_d3d12.py --check).
Hdr_PixelShader: any shader is left as it is without HDR; with it the game's own two passes, known by their containers'
checksums, and only those, give way.
"""
import re
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
from unicorn import x86_const as x86

from harness import OBJECTS

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "shaders"))
import sm4  # noqa: E402

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0194"
LANES = 512


def shader(name):
    text = (ROOT / "enhanced" / "include" / "enhanced" / "hdr_dxbc.h").read_text()
    body = re.search(rf"{name}\[\] = \{{(.*?)\}};", text, re.S).group(1)
    return bytes(int(n) for n in re.findall(r"\d+", body))


class Sampling(sm4.Interpreter):
    """Textures are functions of the coordinates."""

    def _texture(self, ins, k, dest):
        at = self._read(ins.operands[1], ins.operands[1].comps_for_mask(3))
        o = ins.operands[k]
        at = at.view(np.int32) if ins.name.startswith("LD") else at.view(np.float32)
        colour = self.samplers[o.indices[0][0]](at).astype(np.float32).view(np.uint32)
        return colour[:, o.comps_for_mask(dest.dest_mask())]


def run(name, inputs, constants, textures, lanes=LANES):
    s = Sampling(sm4.Shader(shader(name)), lanes)
    s.samplers = textures
    small, sm4.TEXTURE_SIZE = sm4.TEXTURE_SIZE, 1 << 14  # the shaders' own tests have 4x4 textures
    try:
        s.run(inputs, constants, {r: [0, 0, 0, 0] for r in textures})
    finally:
        sm4.TEXTURE_SIZE = small
    return s.outputs[0].view(np.float32).astype(np.float64)


def bilinear(image):
    h, w = image.shape[:2]

    def sample(at):
        x, y = np.clip(at[:, 0].astype(np.float64) * w - 0.5, 0, w - 1), np.clip(at[:, 1].astype(np.float64) * h - 0.5, 0, h - 1)
        x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
        x1, y1 = np.minimum(x0 + 1, w - 1), np.minimum(y0 + 1, h - 1)
        fx, fy = (x - x0)[:, None], (y - y0)[:, None]
        return (image[y0, x0] * (1 - fx) + image[y0, x1] * fx) * (1 - fy) + (image[y1, x0] * (1 - fx) + image[y1, x1] * fx) * fy
    return sample


def cubic(image, at):
    """The bloom by a cubic B-spline over sixteen texels, as bloom_apply_hq's four bilinear reads make it"""
    h, w = image.shape[:2]
    x, y = at[:, 0].astype(np.float64) * w - 0.5, at[:, 1].astype(np.float64) * h - 0.5
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)

    def weights(f):
        return [(1 - f) ** 3 / 6, (3 * f ** 3 - 6 * f ** 2 + 4) / 6, (-3 * f ** 3 + 3 * f ** 2 + 3 * f + 1) / 6, f ** 3 / 6]
    wx, wy = weights(x - x0), weights(y - y0)
    return sum((wx[i] * wy[j])[:, None] * image[np.clip(y0 + j - 1, 0, h - 1), np.clip(x0 + i - 1, 0, w - 1)] for i in range(4) for j in range(4))


def check_header(ctx):
    subprocess.run([sys.executable, ROOT / "tools" / "shaders" / "compile_d3d12.py", "--check"], check=True, capture_output=True)


def check_last_pass(ctx):
    rng = np.random.default_rng(1)
    axis = np.linspace(0, 1, 32)
    blue, green, red = np.meshgrid(axis, axis, axis, indexing="ij")
    cube = np.stack([red ** 1.2, 0.05 + green * 0.9, blue * 0.7 + red * 0.2, red * 0 + 1], -1)  # [blue][green][red]
    table = cube.transpose(1, 0, 2, 3).reshape(32, 1024, 4)

    def graded(c):
        at = np.clip(c, 0, 1) * 31
        low = np.minimum(np.floor(at).astype(int), 30)
        f = at - low
        out = 0
        for k in range(8):
            i = [low[:, n] + (k >> n & 1) for n in range(3)]
            weight = np.prod([f[:, n] if k >> n & 1 else 1 - f[:, n] for n in range(3)], 0)
            out = out + weight[:, None] * cube[i[2], i[1], i[0], :3]
        return out
    for name, hq in (("HDR_APPLY_PS", False), ("HDR_APPLY_HQ_PS", True)):
        scene = np.concatenate([rng.random((LANES, 3)), np.ones((LANES, 1))], 1)
        scene[:LANES // 2, :3] *= 0.36  # half of them all below the squeeze
        glow = rng.random((23, 40, 4)) ** 4 * np.where(rng.random() < 2, 0.05, 0)
        at = np.zeros((LANES, 4), dtype=np.float32)
        at[:, :2] = rng.random((LANES, 2)) * 0.8 + 0.1
        constants = {0: np.zeros((121, 4), dtype=np.float32)}
        constants[0][120] = [40, 23, 1 / 40, 1 / 23]
        got = run(name, {0: np.zeros((LANES, 4), dtype=np.float32), 1: at}, constants if hq else {},
                  {0: lambda _: scene, 1: bilinear(glow), 2: bilinear(table)})
        light = np.sqrt(4 * scene[:, :3] ** 2 + (cubic(glow, at) if hq else bilinear(glow)(at))[:, :3])
        squeezed = np.where(light > 0.75, 0.75 + 0.25 * (1 - 2 ** (light * -5.77078009 + 4.32808495)), light)
        game = graded(squeezed)
        want = np.where(light > 0.75, game * light / squeezed, game)
        assert np.abs(got[:, :3] - want).max() < 2e-3, (name, np.abs(got[:, :3] - want).max())
        assert np.abs(got[:, 3] - game @ [0.299, 0.587, 0.114]).max() < 1e-3, name
        assert (light < 0.75).all(1).any() and (light > 1.5).any() and got[:, :3].max() > 1.3


def nits(signal):
    m1, m2, c1, c2, c3 = 0.1593017578125, 78.84375, 0.8359375, 18.8515625, 18.6875
    x = np.clip(signal, 0, None) ** (1 / m2)
    wide = 10000 * (np.maximum(x - c1, 0) / (c2 - c3 * x)) ** (1 / m1)
    return wide @ np.linalg.inv([[.627404, .329283, .043313], [.069097, .919540, .011362], [.016391, .088013, .895595]]).T


def check_signal(ctx):
    def show(values, white, peak, step=0.0, name="HDR_PRESENT_PS"):
        values = np.asarray(values, dtype=np.float64)
        frame = np.concatenate([values, np.ones((len(values), 1))], 1)
        position = np.zeros((len(values), 4), dtype=np.float32)
        position[:, 0] = np.arange(len(values)) + 0.5
        return run(name, {0: position}, {0: np.array([[white, peak, step, 0]], dtype=np.float32)},
                   {0: lambda at: frame[at[:, 0]]}, len(values))
    grey = np.repeat(np.linspace(0, 4, 400)[:, None], 3, 1)
    for white, peak in ((200, 1000), (100, 400), (480, 1500)):
        got = nits(show(grey, white, peak)[:, :3])[:, 1]
        want = white * grey[:, 0] ** 2
        below = (want < peak * 0.8) & (want > 5)
        assert below.sum() > 50 and np.abs(got[below] / want[below] - 1).max() < 0.03, (white, peak)  # (half a step of noise)
        assert got.max() < peak * 1.02 and got[-1] > peak * 0.97, (white, peak, got.max())
        assert np.diff(np.convolve(got, np.ones(9) / 9, "valid")).min() > -0.004 * peak, "brighter light is darker"
    coloured = nits(show([[3.0, 1.5, 0.75]], 200, 1000)[:, :3])[0]
    assert np.abs(coloured / coloured[0] - [1, 0.25, 0.0625]).max() < 0.02, coloured
    assert abs(nits(show([[1.0, 1.0, 1.0]], 200, 1000, -0.02)[:, :3])[0, 1] - 200 * 0.98 ** 2) < 3
    assert nits(show([[np.nan] * 3, [-1.0] * 3], 200, 1000)[:, :3]).max() < 0.01
    sdr = show([[0.0, 0.5, 1.0], [2.0, -1.0, 0.25]], 200, 1000, name="HDR_SDR_PS")
    assert np.allclose(sdr, [[0, 0.5, 1, 1], [1, 0, 0.25, 1]]), sdr


def memcmp(m, mu):
    a, b, n = (mu.reg_read(r) for r in (x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8))
    mu.reg_write(x86.UC_X86_REG_RAX, int(bytes(mu.mem_read(a, n)) != bytes(mu.mem_read(b, n))))


def check_shader_swap(ctx):
    ctx.imports({"vcruntime140.dll!memcmp": (memcmp, 3)})
    source = (ROOT / "enhanced" / "gfx_d3d" / "hdr.cpp").read_text()
    known = [(int(size), bytes(int(b, 16) for b in sums.split(",")))
             for size, sums in re.findall(r"\{(\d+), \{((?:0x[0-9a-f]{2}(?:, )?){16})\}", source)]
    assert len(known) == 3, known
    program, size_at = OBJECTS + 0x100, OBJECTS
    settled = {}

    def ask(size, checksum):
        def setup(w):
            for address, value in settled.items():
                w.write(address, value)
            w.write(size_at, struct.pack("<I", size))
            w.write(program, b"DXBC" + checksum)
        got = ctx.m.call(ctx.enhanced("Hdr_PixelShader"), [program, size_at], "uint64", setup, ctx.hooks({}))
        assert not isinstance(got[0], str), got[0]
        after = b"".join(got[2].get(size_at + i, bytes(ctx.m.mu.mem_read(size_at + i, 1)) if size_at + i not in got[2] else b"") for i in range(4))
        after = struct.unpack("<I", after)[0] if any(size_at + i in got[2] for i in range(4)) else size
        code = bytes(ctx.m.mu.mem_read(got[0], after)) if got[0] != program else None
        return code, after
    for size, checksum in known:
        assert ask(size, checksum) == (None, size)
    got = ctx.m.call(ctx.enhanced("Hdr_Settled"), [1], "void", lambda w: None,
                     ctx.hooks({"Dvar_SetIntFromSource": lambda mu: None, "Com_Printf": lambda mu: None}))
    assert not (isinstance(got[0], str) and got[0]), got[0]
    settled.update({a: v if isinstance(v, bytes) else bytes([v]) for a, v in got[2].items()})
    for (size, checksum), name in zip(known, ("HDR_APPLY_PS", "HDR_APPLY_PS", "HDR_APPLY_HQ_PS")):
        assert ask(size, checksum) == (shader(name), len(shader(name))), name
        assert ask(size + 4, checksum) == (None, size + 4)
        assert ask(size, bytes([checksum[0] ^ 1]) + checksum[1:]) == (None, size)


CHECKS = [check_header, check_last_pass, check_signal, check_shader_swap]
