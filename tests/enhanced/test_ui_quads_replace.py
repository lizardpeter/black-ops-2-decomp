"""P0050 (B0039): UI quads with a replacement image batch only with quads of the same image (Store MP).

RB_DrawUIQuadsReplaceImageCmd in the original and the enhanced build on tests/differential/test_r_state.py's
command buffer (two one-quad commands that could share a batch, then an end command). The second command's
replacement material is the first's, another material with the same image, or one with another image:
- the faithful inputs and the first two: the same writes and calls (both commands in one batch);
- another image: the enhanced build stops the batch after the first command, leaving the command pointer at the
  second (which the next call then draws with its own image), where the original drew both with the first image.
"""
import struct

import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machine is the MP build's
PATCH = "P0050"
NAME = "RB_DrawUIQuadsReplaceImageCmd"
FAKES = {"RB_SetTessTechnique": lambda mu: None, "R_SetupPass": lambda mu: None,
         "RB_DrawUIQuadsInternal": lambda mu: None, "RB_SetUIStencilState": lambda mu: None,
         "RB_EndTessSurface": lambda mu: None}
SECOND = rs.CMD_BUF_DATA_OBJ + 0x74                  # the second command
OTHER_MAT, OTHER_TABLE = rs.OBJECTS + 0xE000, rs.OBJECTS + 0xE080  # a second replacement material


def setup(second_image=None, same_material=True, stencil=False):
    base = rs.batch7_draw_setup("ui_quads_repl", False, True, False, stencil, 1, True)

    def run(w):
        base(w)
        if not same_material:
            w.write(OTHER_MAT + 0x68, struct.pack("<Q", OTHER_TABLE))
            w.write(OTHER_TABLE + 0x10, struct.pack("<Q", second_image))
            w.write(SECOND + 0x10, struct.pack("<Q", OTHER_MAT))  # GfxCmdDrawUIQuadsReplaceImage.replacement
    return run


def command_pointer(writes):
    return struct.unpack("<Q", b"".join(writes[rs.EXEC_STATE_OBJ + i] for i in range(8)))[0]


def call(ctx, fn, s):
    got = ctx.m.call(fn, [rs.EXEC_STATE_OBJ], "void", s, ctx.hooks(FAKES), {})
    assert not isinstance(got[0], str), got[0]
    return got


def check_same_image_same_batch(ctx):
    for stencil in (False, True):
        for s in (setup(stencil=stencil), setup(0xBEEF1234, False, stencil)):
            want, got = call(ctx, ctx.original(NAME), s), call(ctx, ctx.enhanced(NAME), s)
            assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), stencil
            assert got[3] == want[3], stencil
            assert command_pointer(got[2]) == rs.CMD_BUF_DATA_OBJ + 0xE8, hex(command_pointer(got[2]))
    # the faithful inputs
    for ui3d, sw, coal, ov in ((True, False, False, False), (True, True, False, False), (False, True, True, False),
                               (False, False, False, True)):
        s = rs.batch7_draw_setup("ui_quads_repl", ov, True, ui3d, sw, 1, coal)
        want, got = call(ctx, ctx.original(NAME), s), call(ctx, ctx.enhanced(NAME), s)
        assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), (ui3d, sw, coal, ov)
        assert got[3] == want[3], (ui3d, sw, coal, ov)


def check_other_image_new_batch(ctx):
    for stencil in (False, True):
        s = setup(0xBEEF5678, False, stencil)
        want, got = call(ctx, ctx.original(NAME), s), call(ctx, ctx.enhanced(NAME), s)
        assert command_pointer(want[2]) == rs.CMD_BUF_DATA_OBJ + 0xE8, hex(command_pointer(want[2]))  # merged
        assert command_pointer(got[2]) == SECOND, hex(command_pointer(got[2]))  # stopped before the second


CHECKS = [check_same_image_same_batch, check_other_image_new_batch]
