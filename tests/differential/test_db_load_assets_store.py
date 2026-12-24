"""database/db_load.cpp, db_stream.cpp and db_stream_load.cpp, Store MP: what an asset's structure points to, and where the
zone's stream is.

The structure is made up: counts that are small, pointers that are there or not. Load_Stream, the pushes and pops and
every nested loader are replaced: the stream moves at each as the real one's would, to a place of its own, and a loader is
compared by where its variable points when it is called.
"""
import functools
import struct

import test_db_load_store as base
from auto import POOL, auto
from test_db_load_store import STATICS, STREAM, S, pop, push, reg, stream_to, va

auto = functools.partial(auto, builds=["t6mp_msstore"])
ASSET = POOL + 0x5000
STATICS.update({"g_streamPosStack": "database/db_stream.cpp", "g_streamPosStackIndex": "database/db_stream.cpp"})


def child(name, variable):
    def run(mu):
        S["m"].observed.append((name, bytes(mu.mem_read(va(variable), 8))))
        S["pushes"] += 1
        stream_to(STREAM + 0x100 * S["pushes"] + S["rnd"].randrange(64))
    return run


VARIABLES = {
    "Load_XString": "varXString", "Load_GfxImagePtr": "varGfxImagePtr", "Load_XModelPtr": "varXModelPtr",
    "Load_MaterialHandle": "varMaterialHandle", "Load_FxEffectDefHandle": "varFxEffectDefHandle",
    "Load_menuDef_ptr": "varmenuDef_ptr", "Load_GfxImageLoadDef": "varGfxImageLoadDef", "Load_MapTriggers": "varMapTriggers",
    "Load_ddlDef_t": "varddlDef_t", "Load_MaterialTechniquePtr": "varMaterialTechniquePtr",
    "Load_FxImpactEntry": "varFxImpactEntry", "Load_DestructiblePiece": "varDestructiblePiece",
    "Load_WeaponCamoMaterialSet": "varWeaponCamoMaterialSet", "Load_Glass": "varGlass", "Load_TempString": "varTempString",
    "Load_GfxTextureLoad": "varGfxTextureLoad"}


def asset(name, variable, loaders=("Load_XString",), counts=(), pointers=(), size=0x100, setup=None, **more):
    """counts: offsets of 32-bit counts; pointers: of what may be there or not."""
    def place(w, rnd):
        S.clear()
        S.update(m=w.m, rnd=rnd, pushes=0)
        w.u64(va("g_streamPos"), STREAM + rnd.randrange(64))
        w.write(ASSET, bytes(rnd.randrange(256) for _ in range(size)))
        for offset in counts:
            w.write(ASSET + offset, struct.pack("<I", rnd.randrange(5)))
        for offset in pointers:
            w.u64(ASSET + offset, rnd.choice((0, 0xFFFFFFFF, 0xFFFFFFFF, 0x100000000)))
        w.u64(va(variable), ASSET)
        if setup:
            setup(w, rnd)
    fakes = {"DB_PushStreamPos": push, "DB_PopStreamPos": pop, "Load_Stream": lambda mu: S["rnd"].random() < 0.85}
    fakes.update({l: child(l, VARIABLES[l]) for l in loaders})
    calls = {l: "v:x" for l in loaders if l != "Load_ddlDef_t"}  # the only one that reads its argument
    case = auto(name, "0", setup=place, seeds=120, fakes={**fakes, **more.pop("fakes", {})},
                calls={**calls, **more.pop("calls", {})}, **more)
    for one in case["inputs"]:
        one["args"] = [1]  # the Store compiled the loaders for the only thing they are called with
    return case


def texture(w, rnd):
    """The texture is an offset, or follows, or is nothing."""
    w.u64(va("varGfxImage"), POOL + 0x7000)
    blocks = POOL + 0x2400
    w.u64(va("g_streamBlocks"), blocks)
    for i in range(8):
        w.write(blocks + 16 * i, struct.pack("<QQ", POOL + 0x2C00 + 0x40 * i, 0))
    w.u64(ASSET, rnd.choice((0, 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFFE, rnd.randrange(8) << 29 | 8 * rnd.randrange(8) + 1)))


def made_texture(mu):
    """Load_Texture makes the texture out of the load definition. The Store's takes neither argument: it finds both in the
    loader's variables."""
    at = struct.unpack("<Q", bytes(mu.mem_read(va("varGfxTextureLoad"), 8)))[0]
    S["m"].observed.append(("texture", at, bytes(mu.mem_read(at, 8)), bytes(mu.mem_read(va("varGfxImage"), 8))))
    S["m"].program_write(at, struct.pack("<Q", 0x7E87))


def string(w, rnd):
    """A string follows, or is an offset, or isn't there; what the pointer's upper half says counts."""
    blocks = POOL + 0x2400
    w.u64(va("g_streamBlocks"), blocks)
    for i in range(8):
        w.write(blocks + 16 * i, struct.pack("<QQ", POOL + 0x2C00 + 0x40 * i, 0))
    w.u64(ASSET, rnd.choice((0, 0xFFFFFFFF, 0xFFFFFFFF, 0x1FFFFFFFF, 0xFFFFFFFE, rnd.randrange(1 << 32), 1)))


def filled(mu):
    """Load_XStringCustom reads the text to where the pointer points; the pointer may be cleared too."""
    at = struct.unpack("<Q", bytes(mu.mem_read(reg(mu, "RCX"), 8)))[0]
    S["m"].program_write(at, S["rnd"].choice((b"", b"a", b"some text")) + b"\0")
    if S["rnd"].random() < 0.15:
        S["m"].program_write(reg(mu, "RCX"), bytes(8))


def block(w, rnd):
    w.write(ASSET + 8, bytes(rnd.choice((0, 0, 1)) for _ in range(3)))
    w.write(ASSET + 0x10, struct.pack("<I", rnd.choice((1, 4, 0x80, 0x1000, 0))))
    w.u64(va("varMemoryBlockData"), ASSET + 0x18)


XGLOBALS = {"counts": (0x2C, 0x234), "size": 0x438}
TEXT = ("Load_XString",)

# the stream's own three, on made-up places


def stream(w, rnd):
    S.clear()
    S.update(m=w.m, rnd=rnd)
    index = rnd.randrange(8)
    w.write(va("g_streamPosIndex"), struct.pack("<I", index))
    w.u64(va("g_streamPos"), STREAM + rnd.randrange(64))
    for i in range(8):
        w.u64(va("g_streamPosArray") + 8 * i, POOL + 0x8000 + 0x100 * i)
    height = rnd.randrange(1, 9)
    w.write(va("g_streamPosStackIndex"), struct.pack("<I", height))
    for i in range(10):
        w.write(va("g_streamPosStack") + 16 * i, struct.pack("<QQ", POOL + 0x9000 + i, rnd.choice((index, rnd.randrange(8)))))
    w.write(va("g_streamDelayIndex"), struct.pack("<I", rnd.randrange(5)))


def memset(m, mu):
    m.observed.append(("memset", reg(mu, "RCX"), reg(mu, "RDX") & 0xFF, reg(mu, "R8")))


CASES = [
    asset("Load_XString", "varXString", (), setup=string, calls={"Load_XStringCustom": "v:q"}, fakes={"Load_XStringCustom": filled}),
    asset("Load_TempString", "varTempString", (), setup=string, calls={"Load_XStringCustom": "v:q"},
          fakes={"Load_XStringCustom": filled}),
    asset("Load_ScriptStringList", "varScriptStringList", ("Load_TempString",), counts=(0,), pointers=(8,)),
    asset("Load_SndPatch", "varSndPatch", counts=(8,), pointers=(0x10,)),
    asset("Load_GfxImage", "varGfxImage", ("Load_XString", "Load_GfxTextureLoad")),
    asset("Load_GfxTextureLoad", "varGfxTextureLoad", ("Load_GfxImageLoadDef",), setup=texture, 
          calls={"Load_Texture": "v:xx"}, fakes={"Load_Texture": made_texture}),
    asset("Load_MaterialTechniqueSet", "varMaterialTechniqueSet", ("Load_XString", "Load_MaterialTechniquePtr"), size=0x130),
    asset("Load_GfxLightDef", "varGfxLightDef", ("Load_XString", "Load_GfxImagePtr")),
    asset("Load_PhysPreset", "varPhysPreset"),
    asset("Load_MapEnts", "varMapEnts", ("Load_XString", "Load_MapTriggers"), counts=(0x10,), pointers=(8,)),
    asset("Load_ComWorld", "varComWorld", counts=(0xC,), pointers=(0x10,)),
    asset("Load_MenuList", "varMenuList", ("Load_XString", "Load_menuDef_ptr"), counts=(8,), pointers=(0x10,)),
    asset("Load_FxImpactTable", "varFxImpactTable", ("Load_XString", "Load_FxImpactEntry"), pointers=(8,)),
    asset("Load_FootstepFXTableDef", "varFootstepFXTableDef", ("Load_XString", "Load_FxEffectDefHandle"), size=0x108),
    asset("Load_DestructibleDef", "varDestructibleDef", ("Load_XString", "Load_XModelPtr", "Load_DestructiblePiece"),
          counts=(0x18,), pointers=(0x20,)),
    asset("Load_TracerDef", "varTracerDef", ("Load_XString", "Load_MaterialHandle")),
    asset("Load_WeaponCamo", "varWeaponCamo", ("Load_XString", "Load_GfxImagePtr", "Load_WeaponCamoMaterialSet"),
          counts=(0x20, 0x30), pointers=(0x18, 0x28)),
    asset("Load_MemoryBlockData", "varMemoryBlock", (), pointers=(0x18,), setup=block),
    asset("Load_KeyValuePairs", "varKeyValuePairs", counts=(8,), pointers=(0x10,)),
    asset("Load_RawFile", "varRawFile", counts=(8,), pointers=(0x10,)),
    asset("Load_XGlobals", "varXGlobals", **XGLOBALS),
    asset("Load_ScriptParseTree", "varScriptParseTree", counts=(8,), pointers=(0x10,)),
    asset("Load_Qdb", "varQdb", counts=(8,), pointers=(0x10,)),
    asset("Load_Slug", "varSlug", counts=(8,), pointers=(0x10,)),
    asset("Load_StringTable", "varStringTable", counts=(8, 0xC), pointers=(0x10, 0x18)),
    asset("Load_ddlRoot_t", "varddlRoot_t", ("Load_XString", "Load_ddlDef_t"), pointers=(8,)),
    asset("Load_LeaderboardDef", "varLeaderboardDef", counts=(0xC,), pointers=(0x20,)),
    asset("Load_Glasses", "varGlasses", ("Load_XString", "Load_Glass"), counts=(8,), pointers=(0x10,)),
    auto("DB_PushStreamPos", "u", setup=stream, seeds=120, ranges={0: (0, 7)}),
    auto("DB_PopStreamPos", "", setup=stream, seeds=120),
    auto("Load_Stream", "bpi", setup=stream, seeds=400, ranges={2: (0, 40)},
         imports={"vcruntime140.dll!memset": (memset, 0)}),
]
