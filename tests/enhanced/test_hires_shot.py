"""P0133 (B0181): a high-resolution screenshot's tiles are the frames handed over for them (Store build).

- R_ToggleSmpFrameCmd notes whether the frame it hands over is a tile (s_hiResShot.active then), before it wakes the
  render thread; RB_RenderThreadDrawFrame takes the note as it starts the frame, and drops it after.
- RB_SwapBuffers copies the back buffer into the tile's textures for such a frame, as the original does, and presents
  any other, even when a screenshot has begun since (the original took it for a tile, with no textures to copy to).
"""
from store_globals import at  # Store MP globals at the build under test
import struct

import test_flip as flip
import test_rb_backend as rb
import test_threads as th
from test_mouse import _map

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0133"
ACTIVE = rb.ADDR[rb.STORE]["capture"]
PRESENT, RESOLVE = ("com", "IDXGISwapChain", 8 * 8), ("com", "ID3D11DeviceContext", 57 * 8)


def swap(ctx, active, tile):
    p = dict(rb.inputs(rb.STORE, 3, seed=5)[1]["params"], capture=active)
    base = flip._present_setup(ctx, p, 1, 0, 0)

    def setup(w):
        base(w)
        w.write(_map(ctx)["s_frameIsHiResTile"], bytes([tile]))
    ctx.imports(rb.IMPORTS)
    ret, _, _, calls = ctx.m.call(ctx.enhanced("RB_SwapBuffers"), [], "void", setup, ctx.hooks(rb.STORE_FAKES),
                                  ctx.hooks(rb.STORE_SEEN))[:4]
    assert not isinstance(ret, str), ret
    kinds = [tuple(c[:3]) for c in calls]
    return PRESENT in kinds, RESOLVE in kinds


def check_swap_goes_by_its_own_frame(ctx):
    for active in (0, 1):
        assert swap(ctx, active, 0) == (True, False), f"an ordinary frame, screenshot {active}"
        assert swap(ctx, active, 1) == (False, True), f"a tile, screenshot {active}"


def check_hand_over_notes_the_tile(ctx):
    case = th.CASES[-1]
    assert case["name"] == "R_ToggleSmpFrameCmd"
    ctx.imports(th.IMPORTS)
    note = _map(ctx)["s_handedHiResTile"]
    for active in (0, 1):
        for inp in case["inputs"][:4]:
            seen = []
            fakes = dict(case["fakes"])
            fakes["Sys_WakeRenderer"] = lambda mu: seen.append(mu.mem_read(note, 1)[0])

            def setup(w, inp=inp):
                inp["setup"](w)
                w.write(note, bytes([1 - active]))
                w.write(ACTIVE, struct.pack("<i", active))
            got = ctx.m.call(ctx.enhanced("R_ToggleSmpFrameCmd"), inp["args"], "void", setup, ctx.hooks(fakes),
                             ctx.hooks(case["observe"]))
            assert not isinstance(got[0], str), got[0]
            assert seen == [active], (active, seen)


def check_render_thread_takes_the_note(ctx):
    dll = _map(ctx)
    note, tile = dll["s_handedHiResTile"], dll["s_frameIsHiResTile"]
    for handed in (0, 1):
        seen = []

        def frame(mu):
            seen.append(mu.mem_read(tile, 1)[0])
            mu.mem_write(note, bytes([1 - handed]))  # the main thread hands over the next while this one is drawn

        def setup(w):
            th.toggle_setup({"polls": [], "allocated": 0, "total": 0, "used": 0, "view": 0})(w)  # maps the frame's data
            w.write(at(0x14449ED18), struct.pack("<Q", th.DATA))
            w.write(note, bytes([handed]))
            w.write(tile, bytes([1 - handed]))
        fakes = dict(th.CASES[-1]["fakes"], RB_RenderThreadFrame=frame, RB_UploadDynamicBuffers=lambda mu: None)
        ctx.imports(rb.IMPORTS)
        ctx.imports(th.IMPORTS)
        got = ctx.m.call(dll["?RB_RenderThreadDrawFrame@@YAXXZ"], [], "void", setup, ctx.hooks(fakes), {})
        assert not isinstance(got[0], str), got[0]
        assert seen == [handed] and got[2].get(tile, (0,))[0] == 0, (handed, seen)


CHECKS = [check_swap_goes_by_its_own_frame, check_hand_over_notes_the_tile, check_render_thread_takes_the_note]
