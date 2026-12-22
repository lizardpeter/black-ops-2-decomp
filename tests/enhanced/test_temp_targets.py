"""P0117 (B0201): a scratch image's texture is released only when R_AllocateTempRenderTarget made it for that slot."""
import struct

from com import ComModel
from harness import OBJECTS
from test_mouse import _map

PATCH = "P0117"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
SLOTS = {"t6mp_msstore": 0x14444EB00, "t6zm_msstore": 0x14444CB80}  # 32 of image, pad, in use
DEVICE = {"t6mp_msstore": 0x1427F1D88, "t6zm_msstore": 0x1427EFE08}  # dx.device
RETRY = {"t6mp_msstore": 0x142155DFC, "t6zm_msstore": 0x142153E7C}  # alwaysfails
IMAGE, PIXELS = OBJECTS, OBJECTS + 0x100
SLOT = 3
RELEASE = 2 * 8


def allocate(ctx, function, ours):
    """One allocation from slot 3, whose image already shows a texture: one made here before (ours), or another
    image's. Returns the kinds of object released and whether the slot remembers the new texture."""
    made = _map(ctx)["s_tempTargetTextures"] + SLOT * 8
    released, state = [], {}

    def setup(w):
        model = ComModel({("ID3D11Device", 5 * 8): "ppp", ("ID3D11Device", 7 * 8): "ppp",
                          ("ID3D11Resource", RELEASE): "", ("ID3D11View", RELEASE): ""})
        model.install(w.m)

        def new_view(call):
            state["new"] = call.out_object(2, "ID3D11View")
            return 0

        def release(call):
            released.append(call.kind)
            return 0
        model.results[("ID3D11Device", 5 * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), 0)[1]
        model.results[("ID3D11Device", 7 * 8)] = new_view
        model.results[("ID3D11Resource", RELEASE)] = release
        model.results[("ID3D11View", RELEASE)] = release
        shown = model.new("ID3D11View")
        w.u64(DEVICE[ctx.build], model.new("ID3D11Device"))
        w.u32(RETRY[ctx.build], 0)
        w.write(IMAGE, struct.pack("<Q", shown) + bytes(0x60))
        for i in range(32):
            w.write(SLOTS[ctx.build] + i * 16, struct.pack("<Qii", IMAGE, -1, 2 if i < SLOT else 0))
        w.u64(made, shown if ours else 0)
    result = ctx.m.call(function, [256, 128, PIXELS], "ptr", setup, ctx.hooks({}))
    assert result[0] == IMAGE, result[0]
    return released, state["new"], result[2], made


def written(writes, va):
    """The 8 bytes at va after the call, from its writes."""
    out = {}
    for addr, value in writes.items() if isinstance(writes, dict) else writes:
        for i, b in enumerate(value if isinstance(value, (bytes, bytearray)) else bytes([value])):
            out[addr + i] = b
    return struct.unpack("<Q", bytes(out[va + i] for i in range(8)))[0]


def check_another_images_texture_is_kept(ctx):
    original = ctx.original("R_AllocateTempRenderTarget")
    assert allocate(ctx, original, False)[0] == ["ID3D11View", "ID3D11Resource"]  # B0201
    released, new, writes, made = allocate(ctx, ctx.enhanced("R_AllocateTempRenderTarget"), False)
    assert released == ["ID3D11Resource"], released
    assert written(writes, IMAGE) == new and written(writes, made) == new


def check_its_own_texture_is_released(ctx):
    released, new, writes, made = allocate(ctx, ctx.enhanced("R_AllocateTempRenderTarget"), True)
    assert released == ["ID3D11View", "ID3D11Resource"], released
    assert written(writes, IMAGE) == new and written(writes, made) == new


CHECKS = [check_another_images_texture_is_kept, check_its_own_texture_is_released]
