"""P0109 (B0116): the high-resolution screenshot when something it needs can't be made (Store MP, Direct3D build).

No crash, no picture, nothing left behind, and every setting the capture changed put back. The pictures that work are
P0040's checks (test_jpeg_bounds.py).
"""
import struct

import test_jpeg_bounds as bounds
import test_jpeg_screenshot as js

BUILDS = ["t6mp_msstore"]
PATCH = "P0109"
NAME = "Demo_HiResScreenshotInternal"


def shoot(ctx, fails=(), event=True, height=16, tile=(16, 8)):
    """fails: which CreateTexture2D calls fail (0 the tile, 1 its staging copy)."""
    p = bounds.params(0x2000, 0x20, [0x10], tile=tile, height=height)
    setup = js.demo_setup(p)
    made, released = [], []

    def run(w):
        setup(w)
        model = js.ComModel(js.DEMO_SIGS, dumps={("ID3D11Device", 5 * 8): {0: 0x2C}})
        model.install(w.m)

        def create(call):
            made.append(len(made))
            if made[-1] % 2 in fails:
                return -1
            call.out_object(2, "ID3D11Resource")
            return 0
        model.results[("ID3D11Device", 5 * 8)] = create
        w.write(js.DEVICE, struct.pack("<Q", model.new("ID3D11Device")))
    ctx.m.reset_imports()
    imports = dict(bounds.IMPORTS)
    if not event:
        name = next(n for n in imports if n.endswith("!CreateEventA"))
        imports[name] = (lambda m, mu: js.result(mu, 0), imports[name][1])
    ctx.imports(imports)
    got = ctx.m.call(ctx.enhanced(NAME), [0, height, bytes(4), js.OUT, 0x2000, 0], "bool", run,
                     ctx.hooks(bounds.FAKES), ctx.hooks(js.SEEN))
    assert not isinstance(got[0], str), got[0]
    return got, made


def left(got, a):
    return b"".join(got[2].get(a + i, b"\0") for i in range(8))


def check_screenshot_failures(ctx):
    draw = ctx.hooks({"HiResScreenshot_draw": ""})
    dvars = ctx.hooks({"Dvar_SetVec4": ""})
    good, _ = shoot(ctx)
    assert good[0] == 1
    count = lambda got, hooks: sum(1 for c in got[3] if c[0] in hooks)
    for kw in ({"fails": (0,)}, {"fails": (1,)}, {"fails": (0, 1)}, {"event": False}, {"height": 0}, {"tile": (0, 8)}):
        got, made = shoot(ctx, **kw)
        assert got[0] == 0, kw
        assert count(got, draw) == 0 and len(made) <= 2, (kw, made)  # one attempt, given up at once
        assert count(got, dvars) == count(good, dvars) == 8, kw       # set and put back
        for slot in (js.TILE, js.TILE + 8, js.TILE + 16, js.YUV):
            assert left(got, slot) == bytes(8), (kw, hex(slot))


CHECKS = [check_screenshot_failures]
