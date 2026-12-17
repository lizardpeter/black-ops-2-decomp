"""P0049 (B0034, B0035): an XModel draw batch breaks on any change of texture override, and the camera pass on the
batch's own depth range (Store MP).

R_DrawXModelSurfCameraInternal and R_TessXModelSkinnedDrawSurfList, in the original and the enhanced build, on
tests/differential/test_r_state.py's two-surface machine: the first surface's entity and the second's (texture
override, depth-hack flag, or a world surface) are varied, and the count of surfaces drawn in the batch (1: broken,
2: shared) is checked against a model of each. The original's model compares only the override's lowest bit and, in
the camera pass, takes the batch's depth-hack flags as 0; the enhanced build's compares the whole index and the
flags the batch was set up with. Every other input gives the same count in both, and the same writes.
"""
import struct

import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machine is the MP build's
PATCH = "P0049"
ENTS = rs.BACKEND_BSS_OBJ + 0x4A6DA8  # backEndData->gfxEnts, 0x10 each
HACK = 0x40000000
TIME, BURN = 0.5, 0.25  # the entities' and the source's material time and burn amount (the setups' values)
OVERRIDES = (-1, 0, 1, 2, 3, 5)


def bits(f):
    return struct.unpack("<I", struct.pack("<f", f))[0]


def breaks_original(first_ov, batch_hack, nxt):
    if nxt is None:
        return bool((~first_ov & 1) | bits(TIME) | bits(BURN) | batch_hack)
    fx, ov = nxt
    return bool(((first_ov ^ ov) & 1) | ((fx & HACK) ^ batch_hack))


def breaks_enhanced(first_ov, batch_hack, nxt):
    if nxt is None:
        return first_ov != -1 or batch_hack != 0 or bits(TIME) != 0 or bits(BURN) != 0
    fx, ov = nxt
    return ov != first_ov or (fx & HACK) != batch_hack


def entities(first, second):
    def post(w):
        w.write(ENTS + 0x10, struct.pack("<Iffi", first[0], TIME, BURN, first[1]))
        if second is not None:
            w.write(ENTS + 0x20, struct.pack("<Iffi", second[0], TIME, BURN, second[1]))
    return post


def cases():
    for first_fx in (0, HACK):
        for first_ov in OVERRIDES:
            yield (first_fx, first_ov), None
            for fx in (0, HACK):
                for ov in OVERRIDES:
                    yield (first_fx, first_ov), (fx, ov)


def run_both(ctx, name, args, setup_for, fakes, ret="uint"):
    hooks = ctx.hooks(fakes)
    out = []
    for first, second in cases():
        s = setup_for(first, second)
        want = ctx.m.call(ctx.original(name), args, ret, s, hooks, {})
        got = ctx.m.call(ctx.enhanced(name), args, ret, s, hooks, {})
        assert not isinstance(want[0], str) and not isinstance(got[0], str), (first, second, want[0], got[0])
        out.append((first, second, want, got))
    return out


def check_camera_pass(ctx):
    def setup_for(first, second):
        base = rs.xmodel_surf_setup(1, 2 if second is not None else 0, True, 2)

        def run(w):
            base(w)
            entities(first, second)(w)
            # the caller sets the batch's depth-hack flags from its first entity (R_TessXModelRigidDrawSurfList)
            w.write(rs.SOURCE_STATE_OBJ + 0x1AE8, struct.pack("<I", first[0] & HACK))
            w.write(rs.SOURCE_STATE_OBJ + 0x1B48, struct.pack("<ff", TIME, BURN))
        return run

    for first, second, want, got in run_both(ctx, "R_DrawXModelSurfCameraInternal",
                                             [rs.DRAWSURF_LIST_OBJ, 2, rs.CMD_CTX_OBJ, rs.DRAWSURF_INFO_OBJ],
                                             setup_for, {"R_DrawTriangles": lambda mu: None}):
        # the original's camera pass: the batch's flags read as 0
        assert want[0] == (1 if breaks_original(first[1], 0, second) else 2), ("original", first, second, want[0])
        assert got[0] == (1 if breaks_enhanced(first[1], first[0] & HACK, second) else 2), \
            ("enhanced", first, second, got[0])
        if want[0] == got[0]:
            assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), (first, second)


SKINNED_FAKES = {"R_SetVertexShaderConstantFromCode": lambda mu: None, "R_SetObjectPlacement": lambda mu: None,
                 "R_TextureOverride": lambda mu: None, "R_UpdateMaterialTime": lambda mu: 0,
                 "R_SetPassPixelShaderStableArguments": lambda mu: None, "R_SetupPassPerObjectArgs": lambda mu: None,
                 "R_SetReflectionProbe": lambda mu: None, "R_DrawXModelSkinnedModelSurf": lambda mu: None}


def check_skinned_list(ctx):
    def setup_for(first, second):
        return rs.tess_variant(rs.tess_skinned_setup(4, 1, True), ent2=2 if second is not None else 0,
                               post=entities(first, second))

    for first, second, want, got in run_both(ctx, "R_TessXModelSkinnedDrawSurfList", [rs.LIST_ARGS_OBJ],
                                             setup_for, SKINNED_FAKES):
        batch_hack = first[0] & HACK  # this list takes its flags from the first entity, as it should
        assert want[0] == (1 if breaks_original(first[1], batch_hack, second) else 2), \
            ("original", first, second, want[0])
        assert got[0] == (1 if breaks_enhanced(first[1], batch_hack, second) else 2), \
            ("enhanced", first, second, got[0])
        if want[0] == got[0]:
            assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), (first, second)


CHECKS = [check_camera_pass, check_skinned_list]
