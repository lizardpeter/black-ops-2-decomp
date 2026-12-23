"""P0125: static models don't leave a stale shader clock (B0036), and a full draw list costs no mesh slot (B0043)
(Store MP).

- R_TessStaticModelRigidList and R_DrawSurfsDepthOnly put the scene's time in the shader clock and now also say so in
  materialTime; otherwise the outcome is the original's. After the original, an entity whose materialTime is the stale one
  keeps the scene's clock; after ours it gets its own.
- R_AddCodeMeshDrawSurf, R_AddCodeMeshDrawSurf_UseIndices and R_AddGlassDrawSurf: with room, the original's outcome; with
  the list full, codeMeshCount and the list's count stay as they were, where the original's codeMeshCount grew.
"""
import struct
import faithful_cases as F
import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machines are the MP build's
PATCH = "P0125"
MATERIAL_TIME = 0x1B48
MESH_COUNT = rs.B10_BACKEND_LARGE_OBJ + 0x4B59B4
ADDS = ("R_AddCodeMeshDrawSurf", "R_AddCodeMeshDrawSurf_UseIndices", "R_AddGlassDrawSurf")


def u32(ctx, got, va):
    """What a run left at va, 0 if it wrote nothing there"""
    return struct.unpack("<I", b"".join(got[2].get(va + i, b"\0") for i in range(4)))[0]


def check_static_models(ctx):
    c = F.case(rs, "R_TessStaticModelRigidList")
    time = rs.SOURCE_STATE_OBJ + MATERIAL_TIME
    for inp in c["inputs"]:
        for stale in (0.0, 1.5, -2.0):
            def setup(w):
                inp["setup"](w)
                w.write(time, struct.pack("<f", stale))
            want = F.run(ctx, ctx.original(c["name"]), c, inp["args"], setup)
            got = F.run(ctx, ctx.enhanced(c["name"]), c, inp["args"], setup)
            assert not isinstance(got[0], str), got[0]
            keep = lambda w: {a: v for a, v in w.items() if not time <= a < time + 8}  # writes are logged in eights
            g, k = keep(got[2]), keep(want[2])
            assert got[0] == want[0] and got[3] == want[3], stale
            assert g == k, (stale, [(hex(a), g.get(a), k.get(a)) for a in sorted(set(g) | set(k)) if g.get(a) != k.get(a)][:8])
            if stale:
                assert u32(ctx, got, time + 4) == 0x3E800000, stale  # the burn amount beside it, as set up
                assert u32(ctx, got, time) == 0 and any(a in got[2] for a in range(time, time + 4)), stale
                assert not any(a in want[2] for a in range(time, time + 4)), stale


def check_depth_pass(ctx):
    """Whatever time was left standing, the pass draws as from none (the original, from none: P0108's test)."""
    c = F.case(rs, "R_DrawSurfsDepthOnly")
    fn = ctx.enhanced(c["name"])
    surfaces, = rs._depth_inputs(([(6, 1, 1, 65), (8, 1, 1, 81)], {}))

    def run(function, stale):
        def setup(w):
            surfaces["setup"](w)
            w.write(rs.SOURCE_STATE + MATERIAL_TIME, struct.pack("<f", stale))
        got = F.run(ctx, function, c, surfaces["args"], setup)
        assert not isinstance(got[0], str), got[0]
        return [got[2].get(rs.SOURCE_STATE + 0x800 + 16 * 25 + i) for i in range(16)], got[3]
    clean = run(fn, 0.0)
    for stale in (0.5, 0.25, -3.0):
        assert run(fn, stale) == clean, stale
    assert run(ctx.original(c["name"]), 0.0) == clean


def check_mesh_slots(ctx):
    full = 0
    for name in ADDS:
        c = F.case(rs, name)
        for i, inp in enumerate(c["inputs"]):
            want = F.run(ctx, ctx.original(name), c, inp["args"], inp["setup"])
            got = F.run(ctx, ctx.enhanced(name), c, inp["args"], inp["setup"])
            assert not isinstance(got[0], str), (name, i, got[0])
            overflow = i == len(c["inputs"]) - 1  # each case's last input has a full list
            if overflow:
                assert u32(ctx, want, MESH_COUNT) == 1 and u32(ctx, got, MESH_COUNT) == 0, (name, i)
                assert got[0] == want[0] or c["ret"] == "void", (name, i)
                full += 1
            else:
                assert F.outcome(ctx, got) == F.outcome(ctx, want), (name, i)
    assert full == 3


CHECKS = [check_static_models, check_depth_pass, check_mesh_slots]
