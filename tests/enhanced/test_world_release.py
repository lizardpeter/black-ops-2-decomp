"""P0094 (B0186): a map's buffers are released when its zone goes (DB_RemoveGfxWorld; the original releases none).

Every buffer of a world built here (both vertex streams, the indices, each static model's vertex colours per level of
detail, any of them null) is released once and its pointer cleared; nothing is released, and the original's error
raised, while a world is still set.
"""
import random
import struct

import test_asset_release_store as A
import test_r_bsp as B
from com import ComModel

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0094"
NAME = "DB_RemoveGfxWorld"
SMODELS = B.OBJECTS + 0x8000
SMODEL_SIZE, COLOURS = 0xD0, 0x70      # GfxStaticModelDrawInst, its lmapVertexInfo[4] (0x18 each, the buffer at +8)
DRAW, DPVS = B.WORLD + 0x220, B.WORLD + 0x458
STREAMS = [DRAW + 0x48, DRAW + 0x60, DRAW + 0x78]  # vd0.vb, vd1.vb, indexBuffer


def run(ctx, present, models, fn=None, in_use=False, table=True, header=B.WORLD):
    """present: one flag per buffer."""
    fields = STREAMS + [SMODELS + SMODEL_SIZE * i + COLOURS + 0x18 * k + 8 for i in range(models) for k in range(4)]
    objects = {}

    def setup(w):
        A.STATE["m"] = w.m
        com = ComModel({("IUnknown", 2 * 8): ""})
        com.install(w.m)
        rgp = A.va(ctx.build, "rgp")
        w.write(rgp + 0x9C01, b"\1")
        w.u64(rgp + 0x9DF8, B.WORLD if in_use else 0)
        w.write(DPVS, struct.pack("<I", models))
        w.u64(DPVS + 0x88, SMODELS if table else 0)
        for at, there in zip(fields, present):
            objects[at] = com.new("IUnknown") if there else 0
            w.u64(at, objects[at])

    fakes = {"Sys_Error": A.sys_error}
    got = ctx.m.call((fn or ctx.enhanced)(NAME), [header], "void", setup, ctx.hooks(fakes),
                     ctx.hooks({"Sys_Error": "s"}))
    assert not (isinstance(got[0], str) and got[0].startswith("fault")), got[0]
    released = [c[3] for c in got[3] if c[0] == "com"]
    errors = [c for c in got[3] if c[0] != "com"]
    cleared = {at for at in fields if objects[at] and all(got[2].get(at + i, None) == b"\0" for i in range(8)
                                                          if objects[at] >> 8 * i & 0xFF)}
    return released, errors, cleared, {at for at in fields if objects[at]}, got[2]


def check_every_buffer_is_released_once(ctx):
    r = random.Random(186)
    cases = [([1] * 3, 0), ([0] * 3, 0), ([1] * 43, 10)]
    cases += [([r.randrange(2) for _ in range(3 + 4 * n)], n) for n in [r.randrange(1, 60) for _ in range(20)]]
    for present, models in cases:
        released, errors, cleared, there, _ = run(ctx, present, models)
        assert sorted(released) == list(range(1, sum(present) + 1)) and not errors, (released, errors)
        assert cleared == there
        assert run(ctx, present, models, fn=ctx.original)[0] == []


def check_a_world_in_use_is_refused(ctx):
    for fn in (ctx.original, ctx.enhanced):
        released, errors, cleared, _, _ = run(ctx, [1] * 11, 2, fn=fn, in_use=True)
        assert released == [] and not cleared and len(errors) == 1, (released, errors)


def check_no_world_and_no_models(ctx):
    assert run(ctx, [1] * 3, 0, header=0)[0] == []
    assert run(ctx, [1] * 3 + [0] * 20, 5, table=False)[0] == [1, 2, 3]


CHECKS = [check_every_buffer_is_released_once, check_a_world_in_use_is_refused, check_no_world_and_no_models]
