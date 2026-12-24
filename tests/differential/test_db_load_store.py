"""database/db_load.cpp, Store MP: the pointers of a zone's assets.

Each Load_XPtr reads a pointer that is an offset, DB_INLINE, DB_INSERT or nothing, in made-up stream memory. The
stream's own functions are replaced by ones that move the stream as the real ones would to an address of their own, so
the order of pushes, allocations and loads shows in what is allocated; the asset's loader moves the pointer's variable
now and then, as one that loads a pointer of the same type inside it does.
"""
import functools
import struct

import symbols
from auto import POOL, auto
from unicorn import x86_const as X

BUILD = "t6mp_msstore"
auto = functools.partial(auto, builds=[BUILD])
STREAM, POINTERS, ENTRY, ALIAS = POOL + 0x3000, POOL + 0x2000, POOL + 0x2800, POOL + 0x2C00
S = {}


STATICS = {"g_streamPos": "database/db_stream.cpp", "g_isRecoveringLostDevice": "database/db_registry.cpp",
           "g_zoneIndex": "database/db_registry.cpp", "s_sortTable": "universal/com_stringtable.cpp"}


@functools.lru_cache(None)
def va(name):
    return symbols.resolve(BUILD, f"t6s@{STATICS[name]}@@{name}" if name in STATICS else name)[0]


def reg(mu, r):
    return mu.reg_read(getattr(X, "UC_X86_REG_" + r))


def stream_to(value):
    S["m"].program_write(va("g_streamPos"), struct.pack("<Q", value))


def push(mu):
    S["pushes"] += 1
    stream_to(STREAM + 0x100 * S["pushes"] + S["rnd"].randrange(1, 16))


def pop(mu):
    stream_to(STREAM + 0x80 + S["rnd"].randrange(16))


def link(mu):
    asset = bytes(mu.mem_read(reg(mu, "RCX"), 16))
    S["m"].observed.append(("asset", asset[:4], asset[8:]))
    S["m"].program_write(ENTRY + 8, struct.pack("<Q", S["kept"]))
    return ENTRY


def lock(name):
    def run(m, mu):
        m.observed.append((name, reg(mu, "RCX")))
    return run


def sleep(m, mu):
    S["m"].observed.append(("Sleep", reg(mu, "RCX") & 0xFFFFFFFF))
    S["sleeps"] -= 1
    if S["sleeps"] <= 0:
        S["m"].program_write(va("g_isRecoveringLostDevice"), b"\0")


def sort(m, mu):
    S["m"].observed.append(("qsort", *(reg(mu, r) for r in ("RCX", "RDX", "R8")),
                            bytes(mu.mem_read(va("s_sortTable"), 8))))


IMPORTS = {"kernel32.dll!EnterCriticalSection": (lock("enter"), 1), "kernel32.dll!Sleep": (sleep, 1),
           "kernel32.dll!LeaveCriticalSection": (lock("leave"), 1),
           "api-ms-win-crt-utility-l1-1-0.dll!qsort": (sort, 0)}


def kinds(pointer, asset):
    """The pointer's variable holds POINTERS; what is there covers every kind of pointer."""
    def setup(w, rnd):
        S.clear()
        S.update(m=w.m, rnd=rnd, pushes=0, sleeps=rnd.randrange(1, 4), kept=POOL + 0x100 * rnd.randrange(1, 8))
        w.u64(va(pointer), POINTERS)
        block, offset = rnd.randrange(8), 8 * rnd.randrange(8)
        if rnd.random() < 0.1:
            block, offset = 7, 0x1FFFFFFC  # the largest offset, one below DB_INSERT
        offsets = block << 29 | offset
        kind = rnd.choice((0, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFFE, offsets + 1, offsets + 1))
        w.u64(POINTERS, kind | (0 if not kind else rnd.choice((0, 0, 0x100000000))))
        w.u64(POINTERS + 0x40, POOL + 0x777)
        blocks = POOL + 0x2400
        w.u64(va("g_streamBlocks"), blocks)
        for i in range(8):
            w.write(blocks + 16 * i, struct.pack("<QQ", ALIAS + 0x40 * i - (offset if offset > 0x1000 else 0), 0))
        w.u64(va("g_streamPos"), STREAM + rnd.randrange(16))
        w.write(va("g_isRecoveringLostDevice"), bytes((rnd.random() < 0.4,)))
        w.write(va("win_noSound"), bytes((rnd.random() < 0.25,)))
        w.write(va("g_zoneIndex"), struct.pack("<I", rnd.randrange(65)))
        if asset == "varmenuDef_t":  # the menu loaded has items; the one kept may be another
            items = POOL + 0x5000
            S["menu"] = struct.pack("<I", rnd.randrange(4)), struct.pack("<Q", items)
            w.write(items, struct.pack("<4Q", *(POOL + 0x5100 + 0x200 * i for i in range(4))))
    return setup


def load(pointer):
    def run(mu):
        S["m"].observed.append(("loading", bytes(mu.mem_read(va(pointer), 8))))
        if "menu" in S:
            menu = struct.unpack("<Q", bytes(mu.mem_read(POINTERS, 8)))[0]
            S["m"].program_write(menu + 0xC0, S["menu"][0])
            S["m"].program_write(menu + 0x1C0, S["menu"][1])
        elif S["rnd"].random() < 0.3:
            S["m"].program_write(va(pointer), struct.pack("<Q", POINTERS + 0x40))
        S["pushes"] += 4
        stream_to(STREAM + 0x100 * S["pushes"])
    return run


STREAMS = {"DB_PushStreamPos": push, "DB_PopStreamPos": pop, "DB_LinkXAssetEntry": link}


def asset(name, pointer, variable, loader=None, **more):
    """Load_`name`: the pointer's variable, the asset's, and the function that loads what it points to when that isn't
    inlined."""
    calls = {"DB_LinkXAssetEntry": "q:xi", **more.pop("calls", {})}
    fakes = {**STREAMS, **more.pop("fakes", {})}
    if loader:
        calls[loader] = "v:x"
        fakes[loader] = load(pointer)
    return auto(name, "0", calls=calls, fakes=fakes, setup=kinds(pointer, variable), seeds=160, imports=IMPORTS, **more)


PLAIN = """
Load_XAnimPartsPtr varXAnimPartsPtr varXAnimParts Load_XAnimParts
Load_GfxImagePtr varGfxImagePtr varGfxImage Load_GfxImage
Load_MaterialTechniqueSetPtr varMaterialTechniqueSetPtr varMaterialTechniqueSet Load_MaterialTechniqueSet
Load_MaterialHandle varMaterialHandle varMaterial Load_Material
Load_GfxLightDefPtr varGfxLightDefPtr varGfxLightDef Load_GfxLightDef
Load_PhysPresetPtr varPhysPresetPtr varPhysPreset Load_PhysPreset
Load_PhysConstraintsPtr varPhysConstraintsPtr varPhysConstraints Load_PhysConstraints
Load_XModelPtr varXModelPtr varXModel Load_XModel
Load_FxEffectDefHandle varFxEffectDefHandle varFxEffectDef Load_FxEffectDef
Load_MapEntsPtr varMapEntsPtr varMapEnts Load_MapEnts
Load_AddonMapEntsPtr varAddonMapEntsPtr varAddonMapEnts Load_AddonMapEnts
Load_clipMap_ptr varclipMap_ptr varclipMap_t Load_clipMap_t
Load_ComWorldPtr varComWorldPtr varComWorld Load_ComWorld
Load_ZBarrierDefPtr varZBarrierDefPtr varZBarrierDef Load_ZBarrierDef
Load_MenuListPtr varMenuListPtr varMenuList Load_MenuList
Load_FxImpactTablePtr varFxImpactTablePtr varFxImpactTable Load_FxImpactTable
Load_FootstepFXTableDefPtr varFootstepFXTableDefPtr varFootstepFXTableDef Load_FootstepFXTableDef
Load_DestructibleDefPtr varDestructibleDefPtr varDestructibleDef Load_DestructibleDef
Load_TracerDefPtr varTracerDefPtr varTracerDef Load_TracerDef
Load_WeaponCamoPtr varWeaponCamoPtr varWeaponCamo Load_WeaponCamo
Load_WeaponAttachmentUniquePtr varWeaponAttachmentUniquePtr varWeaponAttachmentUnique Load_WeaponAttachmentUnique
Load_WeaponVariantDefPtr varWeaponVariantDefPtr varWeaponVariantDef Load_WeaponVariantDef
Load_EmblemSetPtr varEmblemSetPtr varEmblemSet Load_EmblemSet
Load_VehicleDefPtr varVehicleDefPtr varVehicleDef Load_VehicleDef
Load_RawFilePtr varRawFilePtr varRawFile Load_RawFile
Load_XGlobalsPtr varXGlobalsPtr varXGlobals Load_XGlobals
Load_ScriptParseTreePtr varScriptParseTreePtr varScriptParseTree Load_ScriptParseTree
Load_QdbPtr varQdbPtr varQdb Load_Qdb
Load_SlugPtr varSlugPtr varSlug Load_Slug
Load_ddlRoot_ptr varddlRoot_ptr varddlRoot_t Load_ddlRoot_t
Load_LeaderboardDefPtr varLeaderboardDefPtr varLeaderboardDef Load_LeaderboardDef
Load_GfxWorldPtr varGfxWorldPtr varGfxWorld Load_GfxWorld
Load_FontHandle varFontHandle varFont Load_Font
Load_FontIconHandle varFontIconHandle varFontIcon Load_FontIcon
Load_GlassesPtr varGlassesPtr varGlasses Load_Glasses
""".split("\n")[1:-1]
CASES = [asset(*line.split()) for line in PLAIN]
XSTRING = {"calls": {"Load_XString": "v:x"},
           "fakes": {"Load_XString": lambda mu: S["m"].observed.append(("string", bytes(mu.mem_read(va("varXString"), 8))))}}


def field(name, variable):
    """An inlined structure's own part, loaded by `name` with `variable` set to it."""
    return {"calls": {**XSTRING["calls"], name: "v:x"},
            "fakes": {**XSTRING["fakes"],
                      name: lambda mu: S["m"].observed.append((name, bytes(mu.mem_read(va(variable), 8))))}}


SOUND = {"calls": {"Com_IsDedicatedServer": "b:"}}
CASES += [
    asset("Load_FootstepTableDefPtr", "varFootstepTableDefPtr", "varFootstepTableDef", **XSTRING),
    asset("Load_SkinnedVertsDefPtr", "varSkinnedVertsDefPtr", "varSkinnedVertsDef", **XSTRING),
    asset("Load_LocalizeEntryPtr", "varLocalizeEntryPtr", "varLocalizeEntry", **XSTRING),
    asset("Load_WeaponAttachmentPtr", "varWeaponAttachmentPtr", "varWeaponAttachment", **XSTRING),
    asset("Load_GameWorldSpPtr", "varGameWorldSpPtr", "varGameWorldSp", **field("Load_PathData", "varPathData")),
    asset("Load_GameWorldMpPtr", "varGameWorldMpPtr", "varGameWorldMp", **field("Load_PathData", "varPathData")),
    asset("Load_MemoryBlockPtr", "varMemoryBlockPtr", "varMemoryBlock", **field("Load_MemoryBlockData", "varMemoryBlockData")),
    asset("Load_KeyValuePairsPtr", "varKeyValuePairsPtr", "varKeyValuePairs", "Load_KeyValuePairs"),
    asset("Load_StringTablePtr", "varStringTablePtr", "varStringTable", "Load_StringTable"),
    asset("Load_menuDef_ptr", "varmenuDef_ptr", "varmenuDef_t", "Load_menuDef_t"),
    asset("Load_SndBankPtr", "varSndBankPtr", "varSndBank", "Load_SndBank", **SOUND),
    asset("Load_SndPatchPtr", "varSndPatchPtr", "varSndPatch", "Load_SndPatch", **SOUND),
    asset("Load_SndDriverGlobalsPtr", "varSndDriverGlobalsPtr", "varSndDriverGlobals", "Load_SndDriverGlobals", **SOUND),
]
