"""P0051 (B0041): R_DrawEmissiveFXCallback sets its two code images on the source it draws with (Store MP).

On tests/differential/test_r_state.py's inputs (with and without a resolve, an extra camera, the main scene's
render target or another), the original and the enhanced build make the same writes except that the resolved scene
image and the float-Z image land in context->source->input.codeImages[10] and [18], with the same values the
original wrote to the global gfxCmdBufSourceState's, and the global is left alone.
"""
import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machine is the MP build's
PATCH = "P0051"
NAME = "R_DrawEmissiveFXCallback"
CODE_IMAGES = 0x1530  # GfxCmdBufSourceState.input.codeImages
GLOBAL = rs.SOURCE_STATE
FAKES = {"R_SetRenderTarget": lambda mu: None, "R_Resolve": lambda mu: None, "R_DrawSurfs": lambda mu: None}


def qword(writes, va):
    return b"".join(writes[va + i] for i in range(8))


def check_images_on_the_active_source(ctx):
    for nr, extra, rt in ((0, False, 4), (1, False, 5), (1, True, 4), (1, False, 4), (0, True, 5)):
        s = rs.draw_lit_callback_setup(nr, False, extra, rt)
        args = [rs.TREE_DUMMY_OBJ, rs.B9_CTX_OBJ, rs.B9_VIEWINFO_OBJ]
        want = ctx.m.call(ctx.original(NAME), args, "void", s, ctx.hooks(FAKES), {})
        got = ctx.m.call(ctx.enhanced(NAME), args, "void", s, ctx.hooks(FAKES), {})
        assert not isinstance(want[0], str) and not isinstance(got[0], str), (want[0], got[0])
        w, g = dict(want[2]), dict(got[2])
        for slot in (10, 18):
            global_va, source_va = GLOBAL + CODE_IMAGES + slot * 8, rs.B9_SRC_OBJ + CODE_IMAGES + slot * 8
            assert qword(g, source_va) == qword(w, global_va), (nr, extra, rt, slot)
            assert global_va not in g, (nr, extra, rt, slot)
            for i in range(8):
                w.pop(global_va + i)
                g.pop(source_va + i)
        assert ctx.canon.writes(g) == ctx.canon.writes(w), (nr, extra, rt)
        assert got[3] == want[3], (nr, extra, rt)


CHECKS = [check_images_on_the_active_source]
