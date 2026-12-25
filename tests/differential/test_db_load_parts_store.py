"""database/db_load.cpp, Store MP: what the parts of an asset point to (db_load_menus_store.cpp, db_load_parts_store.cpp), and
marking the assets that stay in use (db_mark_store.cpp).

The loads' structures are made up as test_db_load_assets_store.py's are: Load_Stream, the pushes and pops and every
nested loader are replaced, the stream moves at each, and a loader is compared by where its variable points when it is
called. Now and then it leaves the caller's own variable at another structure, as one that loads the same kind inside it
does.

For the marks a graph of structures is made up, each pointer there or not; DB_GetXAsset and the nested marks are replaced
and compared the same way, and the script strings' users are in memory.
"""
import functools
import struct

from auto import POOL, auto as _auto
from harness import OBJECTS
from test_db_load_assets_store import VARIABLES
from test_db_load_store import BUILD, STREAM, S, pop, push, stream_to, va

auto = functools.partial(_auto, builds=[BUILD])
ASSET, OTHER = POOL + 0x5000, POOL + 0x7000
LIST, STRINGS = POOL + 0x9800, POOL + 0x9900  # varXAssetList's, and its strings: numbers here
BLOCKS = POOL + 0x2400
NODES, NODES_END = POOL + 0x8000, POOL + 0x20000  # of a mark's graph
TREE = OBJECTS + 0x70000  # scrMemTreePub.mt_buffer, 24 bytes a string
FROM_ARGUMENT = {"Load_ScriptCondition", "Load_GenericEventScript", "Load_GenericEventHandler", "Load_ItemKeyHandler",
                 "Load_cbrushside_t", "Load_cbrush_t", "Load_ClipInfo", "Load_pathnode_tree_nodes_t", "Load_GfxCell"}


def variable(loader):
    return VARIABLES.get(loader) or "var" + loader.split("_", 1)[1]


def child(name):
    """A nested loader: what it is to load, and what it leaves."""
    def run(mu):
        S["m"].observed.append((name, bytes(mu.mem_read(va(variable(name)), 8))))
        S["pushes"] += 1
        stream_to(STREAM + 0x100 * (S["pushes"] % 32) + S["rnd"].randrange(64))
        if S["rnd"].random() < 0.04:
            S["m"].program_write(va(S["own"]), struct.pack("<Q", OTHER))
    return run


def ints(*values):
    return lambda rnd: struct.pack("<i", rnd.choice(values))


def small(rnd):
    return struct.pack("<i", rnd.choice((0, 1, 2, 3, 4, -1)))


def byte(*values):
    return lambda rnd: bytes((rnd.choice(values),))


def number(form, *values):
    return lambda rnd: struct.pack("<" + form, rnd.choice(values))


def part(name, loaders=(), counts=(), pointers=(), shorts=(), size=0x100, fields=None, own=None, also=None,
         functions=None, seeds=160, **more):
    """counts: offsets of 32-bit counts; pointers: of what follows, is an offset or isn't there; shorts: of script strings'
    numbers; fields: {offset: what makes it}; own: the variable that points to the structure; also: other variables,
    {name: offset from the structure}; functions: {name: "ret:args"} of others it calls."""
    own = own or variable(name)

    def structure(w, rnd, at):
        w.write(at, bytes(rnd.randrange(256) for _ in range(size)))
        for offset in counts:
            w.write(at + offset, small(rnd))
        for offset in pointers:
            w.u64(at + offset, rnd.choice((0, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, rnd.randrange(8) << 29 | rnd.randrange(1, 64), 0x100000000)))
        for offset in shorts:
            w.write(at + offset, struct.pack("<H", rnd.randrange(64)))
        for offset, make in (fields or {}).items():
            w.write(at + offset, make(rnd))

    def place(w, rnd):
        S.clear()
        S.update(m=w.m, rnd=rnd, pushes=0, own=own)
        w.u64(va("g_streamPos"), STREAM + rnd.randrange(64))
        w.u64(va("g_streamBlocks"), BLOCKS)
        for i in range(8):
            w.write(BLOCKS + 16 * i, struct.pack("<QQ", POOL + 0x2C00 + 0x40 * i, 0))
        w.u64(va("varXAssetList"), LIST)
        w.u64(LIST + 8, STRINGS)
        for i in range(64):
            w.u64(STRINGS + 8 * i, rnd.getrandbits(17))
        structure(w, rnd, ASSET)
        structure(w, rnd, OTHER)
        w.u64(va(own), ASSET)
        for other, offset in (also or {}).items():
            w.u64(va(other), ASSET + offset)

    def load(mu):
        if S["rnd"].random() < 0.12:
            return False
        return True

    fakes = {"Load_Stream": load, "DB_PushStreamPos": push, "DB_PopStreamPos": pop, **{l: child(l) for l in loaders}}
    calls = {l: "v:b" if l in FROM_ARGUMENT else "v:x" for l in loaders}
    case = auto(name, "0", setup=place, seeds=seeds, fakes={**fakes, **more.pop("fakes", {})}, calls={**calls, **(functions or {})}, **more)
    for i, one in enumerate(case["inputs"]):
        one["args"] = [i % 5 == 0]
        if name == "Load_VehicleEngineSoundArray":
            one["args"] = [0, 5]
        if name == "Load_ScriptStringArray":
            one["args"] = [i % 2, (0, 1, 3, -1, 5)[i % 5]]
    return case


TEXT, MATERIAL, EFFECT, MODEL = "Load_XString", "Load_MaterialHandle", "Load_FxEffectDefHandle", "Load_XModelPtr"
EXPRESSION = "Load_ExpressionStatement"
ITEM_TYPE = {0xB0: ints(*range(-1, 0x20))}


def item_data(name, loaders):
    return part(name, loaders, fields=ITEM_TYPE, own="varitemDef_t", also={variable(name): 0xE8}, pointers=(0xE8,), size=0x158, seeds=500)


CASES = [
    part("Load_expressionRpn", (TEXT,), fields={0: ints(0, 0, 0, 1, 2), 8: ints(0, 1, 2, 2, 3)}, size=0x20),
    part(EXPRESSION, (TEXT, "Load_expressionRpn"), counts=(0xC,), pointers=(0x10,)),
    part("Load_ScriptCondition", pointers=(0x10,)),
    part("Load_GenericEventScript", ("Load_ScriptCondition", EXPRESSION, TEXT), pointers=(0, 0x38)),
    part("Load_GenericEventHandler", (TEXT, "Load_GenericEventScript"), pointers=(8, 0x10)),
    part("Load_ItemKeyHandler", ("Load_GenericEventScript",), pointers=(8, 0x10)),
    part("Load_editFieldDef_ptr", pointers=(0,)),
    part("Load_multiDef_t", (TEXT,), size=0x290),
    part("Load_multiDef_ptr", ("Load_multiDef_t",), pointers=(0,)),
    part("Load_profileMultiDef_t", (TEXT,), size=0x290),
    part("Load_profileMultiDef_ptr", ("Load_profileMultiDef_t",), pointers=(0,)),
    part("Load_enumDvarDef_ptr", (TEXT,), pointers=(0,)),
    part("Load_MenuRow", pointers=(0, 8, 0x10), counts=(0x11C,), size=0x300, also={"varlistBoxDef_t": 0x100}),
    part("Load_windowDef_t", (TEXT, MATERIAL)),
    part("Load_animParamsDef_ptr", (TEXT, "Load_GenericEventHandler"), pointers=(0,)),
    part("Load_imageDef_ptr", (EXPRESSION,), pointers=(0,)),
    part("Load_ownerDrawDef_ptr", (EXPRESSION,), pointers=(0,)),
    part("Load_listBoxDef_t", (MATERIAL, "Load_MenuRow"), counts=(0x2A8, 0x2AC), pointers=(0x2A0,), size=0x2B0),
    part("Load_listBoxDef_ptr", ("Load_listBoxDef_t",), pointers=(0,)),
    item_data("Load_focusDefData_t", ("Load_listBoxDef_ptr", "Load_multiDef_ptr", "Load_profileMultiDef_ptr", "Load_editFieldDef_ptr",
                                      "Load_enumDvarDef_ptr")),
    part("Load_focusItemDef_t", (TEXT, "Load_ItemKeyHandler", "Load_focusDefData_t"), pointers=(0x20,)),
    part("Load_focusItemDef_ptr", ("Load_focusItemDef_t",), pointers=(0,)),
    part("Load_gameMsgDef_ptr", pointers=(0,)),
    part("Load_textDef_t", (TEXT, EXPRESSION, "Load_focusItemDef_ptr", "Load_gameMsgDef_ptr"), pointers=(0x88,), fields={0x1B0: ints(*range(-1, 0x20))},
         also={"varitemDef_t": 0x100}, size=0x200, seeds=500),
    part("Load_rectData_t", (EXPRESSION,)),
    item_data("Load_itemDefData_t", ("Load_textDef_t", "Load_imageDef_ptr", "Load_focusItemDef_ptr", "Load_ownerDrawDef_ptr")),
    part("Load_UIAnimInfo", ("Load_animParamsDef_ptr",), counts=(0,), pointers=(8,)),
    part("Load_itemDef_t", ("Load_windowDef_t", TEXT, "Load_itemDefData_t", "Load_rectData_t", EXPRESSION, "Load_GenericEventHandler",
                            "Load_UIAnimInfo"), pointers=(0xF8, 0x148, 0x150), size=0x158),
    part("Load_menuDef_t", ("Load_windowDef_t", TEXT, "Load_GenericEventHandler", "Load_ItemKeyHandler", EXPRESSION, "Load_itemDef_t"),
         counts=(0xC0,), pointers=(0x120, 0x128, 0x1C0), size=0x1C8),
]

# ---- sounds, surfaces, shaders
FIND = {"DB_FindXAssetHeader": "q:isbi"}


def bytes_small(rnd):
    return bytes(rnd.randrange(4) for _ in range(4))


def words(rnd):
    return struct.pack("<4h", *(rnd.choice((0, 1, 2, 300, -3)) for _ in range(4)))


CASES += [
    part("Load_SndAlias", (TEXT,)),
    part("Load_SndAliasList", (TEXT, "Load_SndAlias"), counts=(0x18, 0x1C), pointers=(0x10,)),
    part("Load_SndLoadedAssets", (TEXT,), counts=(0x10, 0x14, 0x20), pointers=(0x18, 0x24)),
    part("Load_XSurfaceCollisionTree", counts=(0x18, 0x28), pointers=(0x20, 0x30)),
    part("Load_XRigidVertList", ("Load_XSurfaceCollisionTree",), pointers=(8,)),
    part("Load_XSurfaceVertexInfo", fields={0: words}, pointers=(8, 0x10)),
    part("Load_GfxPackedVertex0Union", own="varXSurface", also={"varGfxPackedVertex0Union": 0x30}, pointers=(0x30,)),
    part("Load_XSurface", ("Load_XSurfaceVertexInfo", "Load_GfxPackedVertex0Union", "Load_XRigidVertList"), pointers=(0x10, 0x40), fields={0: byte(1), 1: byte(0, 1, 2, 3)}),
    part("Load_MaterialVertexShaderProgram", pointers=(8,), also={"varMaterialVertexShader": 0x80}),
    part("Load_MaterialPixelShaderProgram", pointers=(8,), also={"varMaterialPixelShader": 0x80}),
    part("Load_MaterialVertexShaderPtr", (TEXT, "Load_MaterialVertexShaderProgram"), pointers=(0,)),
    part("Load_MaterialPixelShaderPtr", (TEXT, "Load_MaterialPixelShaderProgram"), pointers=(0,)),
    part("Load_MaterialArgumentDef", own="varMaterialShaderArgument", also={"varMaterialArgumentDef": 8}, pointers=(8,),
         fields={0: lambda rnd: struct.pack("<H", rnd.choice((0, 1, 1, 2, 6, 7, 7, 8, 257)))}),
    part("Load_MaterialPass", ("Load_MaterialVertexShaderPtr", "Load_MaterialPixelShaderPtr", "Load_MaterialArgumentDef"), pointers=(0, 0x20), fields={0x18: bytes_small}),
    part("Load_MaterialTechniquePtr", ("Load_MaterialTechnique",), pointers=(0,)),
    # physics
    part("Load_PhysConstraint", (TEXT, MATERIAL), shorts=(0, 0x10, 0x28)),
    part("Load_PhysConstraints", (TEXT, "Load_PhysConstraint"), size=0x20),
    part("Load_cbrushside_t", pointers=(0,)),
    part("Load_BrushWrapper", ("Load_cbrushside_t",), counts=(0x1C, 0x58), pointers=(0x20, 0x60, 0x68)),
    part("Load_PhysGeomInfo", ("Load_BrushWrapper",), pointers=(0,)),
    part("Load_PhysGeomList", ("Load_PhysGeomInfo",), counts=(0,), pointers=(8,)),
    part("Load_XModelPieces", (TEXT, MODEL), counts=(8,), pointers=(0x10,)),
    part("Load_XModelPiecesPtr", ("Load_XModelPieces",), pointers=(0,)),
    # nodes
    part("Load_pathnode_constant_t", shorts=(8, 0xA, 0xC, 0xE, 0x10), pointers=(0x48,)),
    part("Load_pathnode_tree_nodes_t", counts=(0,), pointers=(8,)),
    part("Load_pathnode_tree_ptr", ("Load_pathnode_tree_info_t",), pointers=(0,)),
    part("Load_pathnode_tree_info_t", ("Load_pathnode_tree_nodes_t", "Load_pathnode_tree_ptr"), own="varpathnode_tree_t", also={"varpathnode_tree_info_t": 8},
         fields={0: ints(0, 1, 2, -1, -2)}),
]


# ---- effects
def element(count=(0, 1, 2, 3)):
    return {0xB8: byte(*range(14), 5, 9, 11, 11), 0xB9: byte(*count)}


CASES += [
    part("Load_FxElemMarkVisuals", (MATERIAL,)),
    part("Load_FxElemVisuals", (MODEL, TEXT, "Load_GfxLightDefPtr", MATERIAL), own="varFxElemDef", also={"varFxElemVisuals": 0xD0}, fields=element(),
         pointers=(0xD0,), functions=FIND, seeds=400),
    part("Load_FxElemDefVisuals", ("Load_FxElemMarkVisuals", "Load_FxElemVisuals"), own="varFxElemDef", also={"varFxElemDefVisuals": 0xD0}, fields=element(),
         pointers=(0xD0,), seeds=300),
    part("Load_FxTrailDef", counts=(0xC, 0x18), pointers=(0x10, 0x20)),
    part("Load_FxElemExtendedDefPtr", ("Load_FxTrailDef",), own="varFxElemDef", also={"varFxElemExtendedDefPtr": 0x120}, fields=element(), pointers=(0x120,),
         size=0x150, seeds=300),
    part("Load_FxElemDef", ("Load_FxElemDefVisuals", TEXT, "Load_FxElemExtendedDefPtr"), pointers=(0xC0, 0xC8, 0xF0, 0xF8, 0x100, 0x118), size=0x150,
         functions=FIND),
    part("Load_FxEffectDef", (TEXT, "Load_FxElemDef"), pointers=(0x20,),
         fields={0xC: lambda rnd: struct.pack("<3h", *(rnd.choice((0, 0, 1, 2, -1)) for _ in range(3)))}),
    # the clip map
    part("Load_DynEntityDef", (MODEL, EFFECT, "Load_XModelPiecesPtr", "Load_PhysPresetPtr"), shorts=(0x6C, 0x6E)),
    part("Load_cNode_t", pointers=(0,)),
    part("Load_cLeafBrushNodeLeaf_t", own="varcLeafBrushNode_t", also={"varcLeafBrushNodeLeaf_t": 8}, pointers=(8,)),
    part("Load_ClipInfo", (TEXT, "Load_cbrushside_t", "Load_cLeafBrushNodeLeaf_t", "Load_cbrush_t"), counts=(0, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60),
         fields={0x70: lambda rnd: struct.pack("<H", rnd.randrange(4))}, pointers=(8, 0x18, 0x28, 0x38, 0x48, 0x58, 0x68, 0x78, 0x80, 0x88), seeds=240),
    part("Load_cmodel_t", ("Load_ClipInfo",), pointers=(),
         fields={0x20: lambda rnd: struct.pack("<Q", rnd.choice((0, 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFFE, rnd.randrange(8) << 29 | rnd.randrange(1, 57), 0x1FFFFFFFF)))}),
    part("Load_cmodel2_t", ("Load_ClipInfo",), pointers=(0x20,)),
    part("Load_MapTriggers", counts=(0, 0x10, 0x20), pointers=(8, 0x18, 0x28)),
    part("Load_AddonMapEnts", (TEXT, "Load_MapTriggers", "Load_ClipInfo", "Load_cmodel2_t"), counts=(0x10, 0x50), pointers=(8, 0x48, 0x58, 0x60)),
    part("Load_cbrush_t", ("Load_cbrushside_t",), pointers=(0x20, 0x60)),
    # barriers, destructibles, weapons
    part("Load_ZBarrierBoard", (MODEL, TEXT, EFFECT), shorts=(0x64, 0x66)),
    part("Load_ZBarrierDef", (TEXT, "Load_ZBarrierBoard"), shorts=(0x48, 0x4A), size=0x60),
    part("Load_FxImpactEntry", (EFFECT,), size=0x120),
    part("Load_DestructibleStage", (EFFECT, TEXT, MODEL, "Load_PhysPresetPtr"), shorts=(0,)),
    part("Load_DestructiblePiece", ("Load_DestructibleStage", "Load_PhysConstraintsPtr", TEXT, EFFECT), shorts=(0x1D8,), size=0x1F0),
    part("Load_WeaponCamoMaterial", (MATERIAL,), pointers=(8, 0x10), fields={2: lambda rnd: struct.pack("<H", rnd.randrange(4))}),
    part("Load_WeaponCamoMaterialSet", ("Load_WeaponCamoMaterial",), counts=(0,), pointers=(8,)),
    part("Load_VehicleEngineSoundArray", (TEXT,), own="varVehicleEngineSound"),
    # ddl, fonts, glass
    part("Load_ddlStructDef_t", (TEXT,), counts=(8, 0xC), pointers=(0x10, 0x18)),
    part("Load_ddlEnumDef_t", (TEXT,), counts=(8, 0xC), pointers=(0x10, 0x18)),
    part("Load_Font", (TEXT, MATERIAL), counts=(0x10, 0x14), pointers=(0x28, 0x30)),
    part("Load_FontIcon", (TEXT, MATERIAL), counts=(8, 0xC), pointers=(0x10, 0x18)),
    part("Load_GlassDef", (TEXT, MATERIAL, EFFECT)),
    part("Load_Glass", ("Load_GlassDef",), pointers=(0x10, 0x58)),
]


# ---- marks
def graph(w, rnd, spec, count=1):
    """`count` structures made up after spec, one behind the other. {"size":, offset: another spec (a pointer to one, or
    to what "many": (count's offset, its format) says), "strings": [offsets], "fields": {offset: maker}}"""
    size = spec["size"]
    at = S["next"]
    S["next"] += (size * count + 0x1F) & ~0xF
    assert S["next"] < NODES_END
    for i in range(count):
        here = at + size * i
        w.write(here, bytes(rnd.randrange(256) for _ in range(size)))
        for offset in spec.get("strings", ()):
            w.write(here + offset, struct.pack("<H", rnd.choice((0, *range(1, 32)))))
        for offset, make in spec.get("fields", {}).items():
            w.write(here + offset, make(rnd))
        for offset, below in spec.items():
            if isinstance(offset, str):
                continue
            there = rnd.random() < 0.8
            if "many" in below:
                where, form = below["many"]
                number = below.get("number") or rnd.randrange(-1 if form == "i" else 0, 4)
                if where is not None:
                    w.write(here + where, struct.pack("<" + form, number))
                w.u64(here + offset, there and graph(w, rnd, below, max(number, 1) + below.get("more", 0)))
            else:
                w.u64(here + offset, there and graph(w, rnd, below))
    return at


def left(name):
    """A nested mark: what it is to mark."""
    def run(mu):
        S["m"].observed.append((name, bytes(mu.mem_read(va(MARKED[name]), 8))))
    return run


MARKED = {"Mark_Material": "varMaterial", "Mark_MaterialHandle": "varMaterialHandle", "Mark_MaterialHandleArray": "varMaterialHandle",
          "Mark_XModel": "varXModel", "Mark_FxEffectDef": "varFxEffectDef", "Mark_PhysConstraintArray": "varPhysConstraint",
          "Mark_pathnode_constant_t": "varpathnode_constant_t", "Mark_GfxLightDefPtr": "varGfxLightDefPtr", "Mark_FxElemVisuals": "varFxElemVisuals",
          "Mark_FxElemDefVisuals": "varFxElemDefVisuals", "Mark_XModelPiecesPtr": "varXModelPiecesPtr", "Mark_DynEntityDefArray": "varDynEntityDef",
          "Mark_ZBarrierBoardArray": "varZBarrierBoard", "Mark_listBoxDef_t": "varlistBoxDef_t", "Mark_textDefData_t": "vartextDefData_t",
          "Mark_itemDefData_t": "varitemDefData_t", "Mark_menuDef_t": "varmenuDef_t", "Mark_DestructiblePiece": "varDestructiblePiece",
          "Mark_GlassDef": "varGlassDef", "Mark_GfxWorldDraw": "varGfxWorldDraw", "Mark_GfxWorldDpvsStatic": "varGfxWorldDpvsStatic"}


def mark(name, spec, nested=(), own=None, count=1, also=None, args=(), seeds=160, **more):
    own = own or "var" + name[5:]

    def place(w, rnd):
        S.clear()
        S.update(m=w.m, rnd=rnd, next=NODES)
        w.u64(va("scrMemTreePub"), TREE)
        for i in range(32):
            w.write(TREE + 24 * i, struct.pack("<I", rnd.choice((0, 0x40000, 0x20001, 0x60003, 0xFFFF)) + rnd.randrange(3)))
        at = graph(w, rnd, spec, count)
        w.u64(va(own), at)
        for other, offset in (also or {}).items():
            w.u64(va(other), at + offset if isinstance(offset, int) else graph(w, rnd, offset))

    case = auto(name, setup=place, seeds=seeds, fakes={n: left(n) for n in nested}, **more)
    for i, one in enumerate(case["inputs"]):
        one["args"] = [args[i % len(args)]] if args else []
    return case


LEAF = {"size": 0x40}
MATERIALS, MODELS, EFFECTS = "Mark_Material", "Mark_XModel", "Mark_FxEffectDef"
CONSTRAINT = {"size": 0xC8, "strings": (0, 0x10, 0x28), 0xA0: LEAF}
CONSTRAINTS = {"size": 0x20}


def types(*values):
    return {0xB0: ints(*values)}


FOCUS = {"size": 0x30, 0x28: LEAF}
ITEM = {"size": 0x158, "fields": ITEM_TYPE, 0xA8: LEAF, 0xE8: LEAF}
CASES += [
    mark("Mark_XAnimParts", {"size": 0x98, 0x48: {"size": 2, "strings": (0,), "many": (0x25, "B")}, 0x88: {"size": 8, "strings": (0,), "many": (0x26, "B")}}),
    mark("Mark_Material", {"size": 0x88, 0x60: LEAF, 0x68: {"size": 0x18, 0x10: LEAF, "many": (0x54, "B")}}, ("Mark_MaterialHandle",), also={"varMaterialHandle": 0x40}),
    mark("Mark_MaterialHandle", {"size": 8, 0: LEAF}, (MATERIALS,), own="varMaterialHandle"),
    mark("Mark_MaterialHandleArray", {"size": 8, 0: LEAF}, (MATERIALS,), own="varMaterialHandle", count=5, args=(0, 1, 5, -1, 3)),
    mark("Mark_GfxLightDefPtr", {"size": 8, 0: {"size": 0x20, 8: LEAF}}),
    mark("Mark_PhysConstraintArray", CONSTRAINT, (MATERIALS,), own="varPhysConstraint", count=3, args=(0, 1, 3, -1)),
    mark("Mark_XModel", {"size": 0x140, 0x10: {"size": 2, "strings": (0,), "many": (8, "B")}, 0x48: LEAF, 0x110: LEAF, 0x128: CONSTRAINTS},
         ("Mark_MaterialHandleArray", "Mark_PhysConstraintArray")),
    mark("Mark_XModelPiecesPtr", {"size": 8, 0: {"size": 0x18, 0x10: {"size": 0x18, 0: LEAF, "many": (8, "i")}}}, (MODELS,)),
    mark("Mark_pathnode_constant_t", {"size": 0x50, "strings": (8, 0xA, 0xC, 0xE, 0x10)}),
    mark("Mark_GameWorldSpPtr", {"size": 8, 0: {"size": 0x50, "fields": {8: ints(-128, -127, -126, -129)}, 0x10: LEAF}}, ("Mark_pathnode_constant_t",)),
    mark("Mark_GameWorldMpPtr", {"size": 8, 0: {"size": 0x50, "fields": {8: ints(-128, -127, -126, -129)}, 0x10: LEAF}}, ("Mark_pathnode_constant_t",)),
    mark("Mark_FxEffectDefHandle", {"size": 8, 0: LEAF}, (EFFECTS,)),
    mark("Mark_FxElemVisuals", {"size": 0x150, "fields": element(), 0xD0: LEAF}, (MODELS, MATERIALS, "Mark_GfxLightDefPtr"), own="varFxElemDef",
         also={"varFxElemVisuals": 0xD0}, seeds=300),
    mark("Mark_FxElemDefVisuals", {"size": 0x150, "fields": element(), 0xD0: {"size": 0x10, 0: LEAF, 8: LEAF, "many": (0xB9, "B")}}, (MATERIALS, "Mark_FxElemVisuals"),
         own="varFxElemDef", also={"varFxElemDefVisuals": 0xD0}, seeds=300),
    mark("Mark_FxEffectDef", {"size": 0x58, "fields": {0xC: lambda rnd: struct.pack("<3h", *(rnd.choice((0, 0, 1, 2, -1)) for _ in range(3)))}, 0x20: LEAF},
         ("Mark_FxElemDefVisuals",)),
    mark("Mark_DynEntityDefArray", {"size": 0x70, 0x20: LEAF, 0x28: LEAF, 0x38: LEAF, 0x50: LEAF, "strings": (0x6C, 0x6E)}, (MODELS, EFFECTS, "Mark_XModelPiecesPtr"),
         own="varDynEntityDef", count=3, args=(0, 1, 3, -1)),
    mark("Mark_clipMap_t", {"size": 0x248, 0xB0: {"size": 0x60, 8: LEAF, "many": (0xA8, "i")}, 0x148: LEAF, 0x1C0: LEAF, 0x1C8: LEAF, 0x228: LEAF},
         (MODELS, "Mark_DynEntityDefArray", "Mark_PhysConstraintArray")),
    mark("Mark_ZBarrierBoardArray", {"size": 0x70, 0: LEAF, 8: LEAF, 0x10: LEAF, 0x28: LEAF, 0x30: LEAF, "strings": (0x64, 0x66)}, (MODELS, EFFECTS),
         own="varZBarrierBoard", count=6, args=(6,)),
    mark("Mark_ZBarrierDef", {"size": 0x60, "strings": (0x48, 0x4A)}, ("Mark_ZBarrierBoardArray",),
         calls={"Mark_ZBarrierBoardArray": "v:x"}),
    mark("Mark_listBoxDef_t", {"size": 0x2B0, 0x280: LEAF, 0x288: LEAF, 0x290: LEAF}, (MATERIALS,)),
    mark("Mark_textDefData_t", {"size": 0x158, "fields": types(*range(-1, 0x20), 4, 4, 4, 4, 4, 4), 0xE8: FOCUS}, ("Mark_listBoxDef_t",), own="varitemDef_t",
         also={"vartextDefData_t": 0xE8}, seeds=400),
    mark("Mark_itemDefData_t", {"size": 0x158, "fields": ITEM_TYPE, 0xE8: {"size": 0x98}}, ("Mark_textDefData_t",), own="varitemDef_t",
         also={"varitemDefData_t": 0xE8}, seeds=400),
    mark("Mark_menuDef_t", {"size": 0x1C8, 0xA8: LEAF, 0x1C0: {"size": 8, 0: ITEM, "many": (0xC0, "i")}}, (MATERIALS, "Mark_itemDefData_t")),
    mark("Mark_MenuListPtr", {"size": 8, 0: {"size": 0x18, 0x10: {"size": 8, 0: LEAF, "many": (8, "i")}}}, ("Mark_menuDef_t",)),
    mark("Mark_FxImpactTable", {"size": 0x10, 8: {"size": 0x120, "many": (None, "i"), "number": 21, **{8 * i: LEAF for i in range(0, 36, 5)}}}, (EFFECTS,), seeds=8),
    mark("Mark_FootstepFXTableDefPtr", {"size": 8, 0: {"size": 0x108, **{8 + 8 * i: LEAF for i in range(32)}}}, (EFFECTS,), seeds=60),
    mark("Mark_DestructiblePiece", {"size": 0x1F0, 0x1B0: CONSTRAINTS, 0x1C8: LEAF, "strings": (0x1D8, *(0x50 * i for i in range(5))),
                                    **{0x50 * i + o: LEAF for i in range(5) for o in (0x10, 0x30, 0x38, 0x40, 0x48)}},
         (MODELS, EFFECTS, "Mark_PhysConstraintArray")),
    mark("Mark_DestructibleDef", {"size": 0x30, 8: LEAF, 0x10: LEAF, 0x20: {"size": 8, "many": (0x18, "i")}}, (MODELS, "Mark_DestructiblePiece")),
    mark("Mark_TracerDefPtr", {"size": 8, 0: {"size": 0x90, 0x10: LEAF}}, (MATERIALS,)),
    mark("Mark_WeaponCamo", {"size": 0x38, 8: LEAF, 0x10: LEAF, 0x18: {"size": 0x20, 0: LEAF, 8: LEAF, "many": (0x20, "i")},
                             0x28: {"size": 0x10, 8: {"size": 0x38, 8: LEAF, 0x10: LEAF, "many": (0, "i")}, "many": (0x30, "i")}}, ("Mark_MaterialHandleArray",)),
    mark("Mark_flameTable", {"size": 0x218, **{0x1B8 + 8 * i: LEAF for i in range(8)}}, (MATERIALS,)),
    mark("Mark_EmblemSet", {"size": 0x70, 0x48: {"size": 0x30, 0: LEAF, "many": (0x40, "i")}, 0x58: {"size": 0x28, 0: LEAF, "many": (0x50, "i")}}, (MATERIALS,)),
    mark("Mark_FontHandle", {"size": 8, 0: {"size": 0x38, 0x18: LEAF, 0x20: LEAF}}, (MATERIALS,)),
    mark("Mark_FontIcon", {"size": 0x20, 0x10: {"size": 0x28, 0x10: LEAF, "many": (8, "i")}}, (MATERIALS,)),
    mark("Mark_GlassDef", {"size": 0x60, 0x20: LEAF, 0x28: LEAF, 0x30: LEAF, 0x50: LEAF, 0x58: LEAF}, (MATERIALS, EFFECTS)),
    mark("Mark_GlassesPtr", {"size": 8, 0: {"size": 0x48, 0x10: {"size": 0x98, 0x10: LEAF, "many": (8, "i")}}}, ("Mark_GlassDef",)),
]

# ---- whole assets, and the renderer's world
IMAGE = "Load_GfxImagePtr"


def string_array(mu):
    S["m"].observed.append(("strings", bytes(mu.mem_read(va("varScriptString"), 8))))


RAW = [(0x10, 8), (0x20, 0x18), (0x30, 0x28), (0x40, 0x38), (0x50, 0x48), (0x60, 0x58), (0x70, 0x68), (0x80, 0x78)]
CASES += [
    part("Load_ScriptStringArray", own="varScriptString", shorts=(0, 2, 4, 6, 8)),
    part("Load_XAnimParts", (TEXT, "Load_XAnimDeltaPart", "Load_XAnimIndices"), pointers=(0x48, 0x50, 0x58, 0x60, 0x68, 0x70, 0x78, 0x88, 0x90), size=0x98, counts=(0x2C,),
         fields={0x25: byte(0, 1, 2, 3), 0x26: byte(0, 1, 2)}, fakes={"Load_ScriptStringArray": string_array}),
    part("Load_XAnimDeltaPart", ("Load_XAnimPartTrans", "Load_XAnimDeltaPartQuat2", "Load_XAnimDeltaPartQuat"), pointers=(0, 8, 0x10)),
    part("Load_XAnimIndices", own="varXAnimParts", also={"varXAnimIndices": 0x80}, pointers=(0x80,), counts=(0x30,), fields={0x12: number("H", 0, 1, 255, 256, 257, 40000)}),
    part("Load_SndDuck", pointers=(0x40, 0x48)),
    part("Load_SndDriverGlobals", (TEXT,), pointers=[p for p, _ in RAW], counts=[c for _, c in RAW]),
    part("Load_SndBank", (TEXT, "Load_SndAliasList", "Load_SndDuck", "Load_SndLoadedAssets"), pointers=(0x10, 0x18, 0x28, 0x38, 0x12C8),
         counts=(8, 0x20, 0x30, 0x12C0), size=0x12E0),
    part("Load_Material", (TEXT, "Load_MaterialTechniqueSetPtr", IMAGE, MATERIAL), pointers=(0x68, 0x70, 0x78), size=0x88, also={"varMaterialHandle": 0x40},
         fields={0x54: byte(0, 1, 2, 3), 0x55: byte(0, 1, 2), 0x56: byte(0, 1, 2, 3)}),
    part("Load_PathData", ("Load_pathnode_constant_t", "Load_pathnode_tree_info_t"), pointers=(8, 0x10, 0x20, 0x30, 0x40), counts=(0x18, 0x28, 0x38),
         fields={0: number("i", -128, -127, -125, -129)}),
    part("Load_flameTable", (TEXT, MATERIAL), size=0x218),
    part("Load_EmblemSet", (TEXT, IMAGE, MATERIAL), pointers=(8, 0x18, 0x28, 0x38, 0x48, 0x58, 0x68), counts=(4, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60), size=0x70, seeds=300),
    # the world
    part("Load_GfxStaticModelLmapVertexInfo", pointers=(0,)),
    part("Load_GfxStaticModelDrawInst", (MODEL, "Load_GfxStaticModelLmapVertexInfo")),
    part("Load_GfxReflectionProbe", (IMAGE,), pointers=(0x48,), counts=(0x50,)),
    part("Load_SSkinModel", pointers=(8, 0x10), counts=(0, 4)),
    part("Load_SSkinShaders", pointers=(0, 8, 0x10), counts=(0x18, 0x1C)),
    part("Load_SSkinInstance", ("Load_SSkinShaders", "Load_SSkinModel"), pointers=(0x40, 0x48, 0x50, 0x58), seeds=300),
    part("Load_GfxAabbTree", pointers=(0x20,)),
    part("Load_GfxCell", ("Load_GfxAabbTree", "Load_GfxPortal"), pointers=(0x20, 0x30, 0x40), counts=(0x18, 0x28)),
    part("Load_GfxPortal", ("Load_GfxCell",), pointers=(0x30, 0x38)),
    part("Load_GfxWorldVertexData0", pointers=(0,), also={"varGfxWorldDraw": 0x40}),
    part("Load_GfxWorldVertexData1", pointers=(0,), also={"varGfxWorldDraw": 0x40}),
    part("Load_GfxLightGrid", pointers=(0x20, 0x30, 0x40, 0x50, 0x60, 0x70), counts=(0x28, 0x38, 0x48, 0x58, 0x68), fields={0x14: ints(0, 1, 2)}),
    part("Load_GfxWorldStreamInfo", pointers=(8, 0x18), counts=(0, 0x10)),
    part("Load_GfxShadowGeometry", pointers=(8, 0x10)),
    part("Load_GfxLightRegion", pointers=(8,), counts=(0,)),
    part("Load_GfxWorldDpvsDynamic", pointers=range(0x10, 0x50, 8), counts=(0, 4), also={"varGfxWorld": 0x80}, size=0x300),
    part("Load_GfxWorldDpvsPlanes", pointers=(8, 0x10, 0x18), counts=(0,), also={"varGfxWorld": 0x80}, size=0x300),
    part("Load_GfxWorldDraw", ("Load_GfxReflectionProbe", IMAGE, "Load_GfxWorldVertexData0", "Load_GfxWorldVertexData1"),
         pointers=(8, 0x10, 0x20, 0x28, 0x30, 0x70), counts=(0, 0x18, 0x68)),
    mark("Mark_GfxWorldDpvsStatic", {"size": 0xB8, 0x80: {"size": 0x60, 0x30: LEAF, "many": (None, "i"), "number": 3},
                                     0x88: {"size": 0xD0, 0x38: LEAF, "many": (0, "i")}}, (MATERIALS, MODELS),
         also={"varGfxWorld": {"size": 0x100, "fields": {0x18: ints(-1, 0, 1, 2, 3)}}}),
    mark("Mark_GfxWorldDraw", {"size": 0x80, 8: {"size": 0x58, 0x40: LEAF, "many": (0, "i")}, 0x20: {"size": 0x10, 0: LEAF, 8: LEAF, "many": (0x18, "i")}}),
    mark("Mark_GfxWorld", {"size": 0x5E8, 0x120: {"size": 0x160}, 0x348: {"size": 0x10, 0: LEAF, "many": (0x344, "i")}, 0x358: LEAF, 0x360: LEAF, 0x400: LEAF,
                           0x590: LEAF, 0x598: LEAF, 0x5A0: LEAF, 0x5A8: LEAF},
         ("Mark_GfxLightDefPtr", MATERIALS, "Mark_GfxWorldDraw", "Mark_GfxWorldDpvsStatic")),
]
