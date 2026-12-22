"""P0113: what the renderer makes with its device is checked, and given back once (Store MP, Direct3D).

B0055, B0057, B0058 (creation), B0056 (the brightness), B0123 (release), B0082, B0083 (shutdown).
"""
import struct

import faithful_cases as F
import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's device is the MP build's
PATCH = "P0113"

DX = 0x1427F1D80
WINDOW_COUNT, SWAP_CHAIN, BACK_BUFFER = DX + 247764, DX + 247776, DX + 247808
CODE_MESH, BACK_END, FULL_SCENE = 0x1427E72A0, 0x14324B400, 0x142C403B0 + 16
MARK_MESH, GLASS_MESH, BACK_END_SIZE = 1190928, 1190992, 6265360 - 1190928
VERTEX_POOL, INDEX_POOL, LIGHTING = 0x142C3E768, 0x142C3E700, 0x14444EA30
MESH_IB, MESH_VB = 0x10, 0x28
FAIL = 0x80070057
SIGS = {**rs.PIPE_SIGS, ("IDXGISwapChain", 2 * 8): ""}


def call(ctx, name, fn, setup, args=(), fakes=None):
    c = F.case(rs, name)
    ctx.m.reset_imports()
    ctx.imports(c.get("imports", {}))
    return ctx.m.call(fn(name), list(args), c["ret"], setup, ctx.hooks(dict(c.get("fakes", {}), **(fakes or {}))),
                      ctx.hooks(c.get("observe", {})))


def releases(got):
    """How often each object was released, by its number in the model."""
    n = {}
    for x in got[3]:
        if x[0] == "com" and x[2] == 2 * 8:
            n[x[3]] = n.get(x[3], 0) + 1
    return n


def check_release_balances(ctx):
    names = {}

    def setup(w):
        model = rs.ComModel(SIGS, dumps=rs.PIPE_DUMPS)
        model.install(w.m)
        names.clear()

        def put(name, va, kind="ID3D11Resource"):
            w.u64(va, model.new(kind))
            names[name] = len(model.objects)
        w.u32(rs.RETRY_VA, 0)
        w.u32(WINDOW_COUNT, 1)
        put("swapChain", SWAP_CHAIN, "IDXGISwapChain")
        put("backBuffer", BACK_BUFFER)
        for i in range(2):
            put(f"staging{i}", LIGHTING + 0xB0 + 8 * i)
            put(f"index{i}", INDEX_POOL + 24 * i + 8)
            put(f"vertex{i}", VERTEX_POOL + 24 * i + 8)
    want = releases(call(ctx, "R_ReleaseDxResources", ctx.original, setup))
    got = releases(call(ctx, "R_ReleaseDxResources", ctx.enhanced, setup))
    ids = dict(names)
    # the original: none of the staging volumes and index buffers
    assert {k for k, n in ids.items() if want.get(n)} == {"swapChain", "backBuffer", "vertex0", "vertex1"}, want
    assert {k: got.get(n, 0) for k, n in ids.items()} == {k: 1 for k in ids}, got


def check_released_pointers_are_cleared(ctx):
    def setup(w):
        model = rs.ComModel(SIGS, dumps=rs.PIPE_DUMPS)
        model.install(w.m)
        w.u32(rs.RETRY_VA, 0)
        w.u32(WINDOW_COUNT, 1)
        w.u64(SWAP_CHAIN, model.new("IDXGISwapChain"))
        for i in range(2):
            w.u64(LIGHTING + 0xB0 + 8 * i, model.new("ID3D11Resource"))
            w.u64(INDEX_POOL + 24 * i + 8, model.new("ID3D11Resource"))
    got = call(ctx, "R_ReleaseDxResources", ctx.enhanced, setup)
    for va in (SWAP_CHAIN, LIGHTING + 0xB0, LIGHTING + 0xB8, INDEX_POOL + 8, INDEX_POOL + 32):
        assert b"".join(got[2].get(va + k, b"?") for k in range(8)) == bytes(8), hex(va)


def check_mesh_index_buffers(ctx):
    meshes = [CODE_MESH + 64 * i for i in range(2)] + [FULL_SCENE + 80 * i for i in range(4)]
    meshes += [BACK_END + BACK_END_SIZE * i + m for i in range(2) for m in (MARK_MESH, GLASS_MESH)]
    ib, vb = [], []

    def setup(w):
        model = rs.ComModel(SIGS, dumps=rs.PIPE_DUMPS)
        model.install(w.m)
        w.u32(rs.RETRY_VA, 0)
        ib.clear()
        vb.clear()
        for m in meshes:
            w.u64(m + MESH_IB, model.new("ID3D11Resource"))
            ib.append(len(model.objects))
            w.u64(m + MESH_VB, model.new("ID3D11Resource"))
            vb.append(len(model.objects))
    want = releases(call(ctx, "R_FreeRenderBuffers", ctx.original, setup))
    assert want == {n: 1 for n in vb}, want
    got = releases(call(ctx, "R_FreeRenderBuffers", ctx.enhanced, setup))
    assert got == {n: 1 for n in ib + vb}, got


def check_create_the_rest_is_the_original(ctx):
    assert F.same(ctx, rs, "R_CreateForInitOrReset") == 13


def check_create_failures(ctx):
    for slot, count in ((6, 2), (3, 2)):  # CreateTexture3D: the staging volumes; CreateBuffer: the index buffers
        for at in range(count):
            for fn, passes in ((ctx.original, 1), (ctx.enhanced, 0)):
                base = rs.create_for_init_setup()

                def setup(w):
                    base(w)
                    model, seen = w.m._com, []
                    made = model.results[("ID3D11Device", slot * 8)]
                    model.results[("ID3D11Device", slot * 8)] = \
                        lambda c: (seen.append(1), FAIL if len(seen) - 1 == at else made(c))[1]
                got = call(ctx, "R_CreateForInitOrReset", fn, setup)
                assert got[0] == passes, (slot, at, got[0])


def check_create_missing_image(ctx):
    stopped, printed = [], []

    def no_image(mu):
        va = rs._create_next_image(mu)
        return 0 if va == rs.CREATE_IMAGES + 0x40 * 7 else va

    def fatal(mu):
        stopped.append(True)
        mu.emu_stop()
    call(ctx, "R_CreateForInitOrReset", ctx.enhanced, rs.create_for_init_setup(),
         fakes={"Image_Register": no_image, "R_FatalInitError": fatal, "Com_Printf": lambda mu: printed.append(True)})
    assert stopped and printed


def brightness(got):
    raw = b"".join(got[2].get(0x1427F1D68 + k, b"?") for k in range(4))
    return None if b"?" in raw else round(struct.unpack("<f", raw)[0], 3)


def check_brightness_survives(ctx):
    c = F.case(rs, "R_InitHardware")
    args = c["inputs"][0]["args"]
    set_to = []

    def dvar_set(mu):
        set_to.append(struct.unpack("<f", struct.pack("<I", mu.reg_read(rs.x86.UC_X86_REG_XMM1) & 0xFFFFFFFF))[0])
    for fn, before, after in ((ctx.original, 0.5, 0.9), (ctx.enhanced, 0.5, 0.5), (ctx.enhanced, 1.25, 1.25),
                              (ctx.enhanced, 0.0, 0.9)):
        set_to.clear()
        got = call(ctx, "R_InitHardware", fn, rs.init_hardware_setup(brightness=before), args,
                   {"Dvar_SetFloatFromSource": dvar_set})
        assert got[0] == 1 and [round(x, 3) for x in set_to] == [after], (before, set_to)
        assert got[2].get(0x1427F1D66) == b"\1"  # the display's gamma is set again


def check_init_hardware(ctx):
    c = F.case(rs, "R_InitHardware")
    skip = {ctx.canon.code(a) for a in ctx.hooks({"Dvar_SetFloatFromSource": None,
                                                 "R_UpdateWindowStyle": None})}  # P0119: windowed mode too
    same = 0
    for inp in c["inputs"]:
        want, got = (F.run(ctx, fn("R_InitHardware"), c, inp["args"], inp["setup"])
                     for fn in (ctx.original, ctx.enhanced))
        assert got[0] == want[0]
        drop = lambda o: [x for x in F.outcome(ctx, o)[3] if x[0] not in skip]
        assert drop(got) == drop(want)
        same += 1
    assert same == len(c["inputs"])
    # a deferred context that can't be made: no renderer
    for at in (0, 40, 131):
        for fn, passes in ((ctx.original, 1), (ctx.enhanced, 0)):
            base = rs.init_hardware_setup()

            def setup(w):
                base(w)
                model, seen = w.m._com, []
                made = model.results[("ID3D11Device", 27 * 8)]
                model.results[("ID3D11Device", 27 * 8)] = \
                    lambda k: (seen.append(1), FAIL if len(seen) - 1 == at else made(k))[1]
            assert call(ctx, "R_InitHardware", fn, setup, c["inputs"][0]["args"])[0] == passes, at


FREED = [0x14444EA88 + 8 * i for i in range(4)] + [0x14444EA68, 0x14444EA70, 0x1427E6A88, 0x1427E6A90]
FREED += [0x1427E6A50 + 8 * i for i in range(7)] + [b + 8 * i for b in (0x14266ADE0, 0x1427E6A98) for i in range(2)]


def check_shutdown(ctx):
    c = F.case(rs, "R_ShutdownInternal")
    for i, inp in enumerate(c["inputs"]):
        want, got = (F.outcome(ctx, F.run(ctx, fn("R_ShutdownInternal"), c, inp["args"], inp["setup"]))
                     for fn in (ctx.original, ctx.enhanced))
        assert got[0] == want[0] and got[3] == want[3], i
    base = rs.shutdown_setup()
    want, got = (call(ctx, "R_ShutdownInternal", fn, base) for fn in (ctx.original, ctx.enhanced))
    for va in FREED:
        assert b"".join(got[2].get(va + k, b"?") for k in range(8)) == bytes(8), hex(va)
        assert va not in want[2], hex(va)
    # a count with no object behind it
    assert isinstance(call(ctx, "R_ShutdownInternal", ctx.original, rs.shutdown_setup(first=False))[0], str)
    assert call(ctx, "R_ShutdownInternal", ctx.enhanced, rs.shutdown_setup(first=False))[0] is None


CHECKS = [check_release_balances, check_released_pointers_are_cleared, check_mesh_index_buffers,
          check_create_the_rest_is_the_original, check_create_failures, check_create_missing_image,
          check_brightness_survives, check_init_hardware, check_shutdown]
