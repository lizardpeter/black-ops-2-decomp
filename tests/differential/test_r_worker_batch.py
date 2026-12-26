"""Store renderer job-queue dispatch, scheduling and input lifetime."""
import struct

from harness import OBJECTS, X

BATCH = OBJECTS
WORKER = OBJECTS + 0x200
EXTERNAL = OBJECTS + 0x400
SYSTEM = OBJECTS + 0x800
SHARED = OBJECTS + 0xC00
RESULT = OBJECTS + 0xD00
REPLACE = RESULT + 4


def setup(size, result=0, replace=False, effect_range=None):
    def init(w):
        w.u64(BATCH + 8, EXTERNAL)
        w.u64(BATCH + 0x34, WORKER)
        w.u32(WORKER + 8, size)
        w.u32(WORKER + 0x28, 0 if size > 0xD0 else 0xD1)
        w.u32(RESULT, result)
        w.u8(REPLACE, replace)
        cmd = EXTERNAL if size > 0xD0 else BATCH + 0x40
        if effect_range is None:
            # Partition index 255 must be widened before adding one in va().
            w.write(cmd + 0x20, bytes([255, 17, 0, 4]))
        else:
            w.u64(cmd, SYSTEM)
            w.u32(cmd + 0x1C, effect_range[0])
            w.u32(cmd + 0x20, effect_range[1])
            w.u64(SYSTEM + 0x3B0, SHARED)
            w.u32(SHARED + 0x18, 1019)
            w.u32(SHARED + 0x1C, 1041)
    return init


def result(mu):
    return struct.unpack("<I", mu.mem_read(RESULT, 4))[0]


def execute(mu):
    if mu.mem_read(REPLACE, 1)[0]:
        # Cleanup must consult the batch again, even if the input was inline.
        mu.mem_write(BATCH + 0x34, struct.pack("<Q", WORKER + 0x20))
        mu.mem_write(BATCH + 8, struct.pack("<Q", EXTERNAL + 0x100))
    return result(mu)


def case(name, target, signature="q", *, lit=False, poll=False):
    fakes = {target: execute, "jqFreeBatchData": lambda mu: None}
    observe = {target: signature, "jqFreeBatchData": "q"}
    if lit:
        fakes["va"] = lambda mu: 0
        observe["va"] = "sqii"
    if poll:
        fakes["jqPoll"] = result
        observe["jqPoll"] = "q"
    ranges = [(0, 0), (1, 0), (0, 4), (12, 19)] if target == "FX_UpdateBatch" else [None]
    results = (0, 1, -1) if poll or signature == "qq" else (0,)
    return {"name": name, "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"], "ret": "int", "fakes": fakes, "observe": observe,
            "inputs": [{"args": [BATCH], "setup": setup(size, value, replace, bounds)}
                       for size in (0, 0xD0, 0xD1, 0xFFFFFFFF) for value in results
                       for replace in (False, True) for bounds in ranges]}


CASES = [
    case("r_sceneents_modelCallback", "R_AddSceneEntSurfs_SceneModels"),
    case("r_sceneents_dynentCallback", "R_AddSceneEntSurfs_SceneDynEnts"),
    case("r_model_skinCallback", "R_SkinXModelCmd"),
    case("r_draw_litCallback", "R_DrawLitCmd", lit=True),
    case("r_draw_lit_bspCallback", "R_DrawLitBspCmd", lit=True),
    case("r_dpvs_dynbrushCallback", "R_AddCellDynBrushSurfacesInFrustumCmd"),
    case("fx_drawCallback", "FX_GenerateVerts"),
    case("fx_marks_drawCallback", "fx_marks_drawCallback_Implementation", "qq"),
    # Store FX_UpdateBatch ignores the original second FxSystem pointer (RDX).
    case("fx_updateCallback", "FX_UpdateBatch", "qxiii"),
    case("fx_update_remainingCallback", "FX_UpdateBatch", "qxiii", poll=True),
    case("fx_update_portalledCallback", "FX_UpdateBatch", "qxiii"),
    case("fx_update_nonspriteCallback", "FX_UpdateBatch", "qxiii"),
]


def dependencies(name, target, groups):
    def poll(mu):
        remaining = result(mu)
        if remaining:
            mu.mem_write(RESULT, struct.pack("<I", remaining - 1))
        return int(remaining == 1)

    post = name == "fx_post_updateCallback"
    return {"name": name, "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"], "ret": "int",
            "fakes": {"jqPoll": poll, target: execute, "jqFreeBatchData": lambda mu: None},
            "observe": {"jqPoll": "q", target: "q" if post else "", "jqFreeBatchData": "q"},
            "imports": {"kernel32.dll!Sleep": (lambda m, mu: None, 1)} if post else {},
            "inputs": [{"args": [BATCH], "setup": setup(size, busy)}
                       for size in (0xD0, 0xD1) for busy in range(groups + 1)]}


CASES += [
    dependencies("r_add_draw_callsCallback", "R_AddDrawCalls", 4),
    dependencies("fx_post_updateCallback", "R_ProcessCmd_FxPostUpdate", 3),
]

# Use image-backed memory for the two entities so the harness compares their
# final states, including the case where the original and local pointers differ.
SCENE = {"t6mp_msstore": 0x14266D500, "t6zm_msstore": 0x14266B580, "t6sp_msstore": 0x1421F0000}
FX_POOL = {"t6mp_msstore": 0x143E19760, "t6zm_msstore": 0x143E177E0, "t6sp_msstore": 0x14366B708}
LOCAL = OBJECTS + 0xE00
MODEL = OBJECTS + 0x1000
MATRICES = OBJECTS + 0x1200


def entity_setup(build, size, state, local_state, has_matrices):
    def init(w):
        setup(size, has_matrices)(w)
        ent = SCENE[build]
        local = ent if local_state is None else ent + 0x100
        w.u64(EXTERNAL if size > 0xD0 else BATCH + 0x40, ent)
        w.u32(ent + 0x30, state)
        if local_state is not None:
            w.u32(local + 0x30, local_state)
        w.u64(LOCAL, local)
    return init


def update_bounds(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), bytes(mu.mem_read(LOCAL, 8)))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<Q", MODEL))
    return MATRICES if result(mu) else 0


def entity_case(name, skin):
    fakes = {"R_UpdateSceneEntBounds": update_bounds, "jqFreeBatchData": lambda mu: None}
    observe = {"R_UpdateSceneEntBounds": "qxxi", "jqFreeBatchData": "q"}
    states = [(2, None, False), (2, None, True)]
    if skin:
        fakes["R_SkinSceneDObjModels"] = lambda mu: 17
        observe["R_SkinSceneDObjModels"] = "qqq"
        states.extend([(1, None, True), (3, None, True), (4, None, True),
                       (2, 1, True), (2, 4, True), (1, 2, True), (2, 0xFFFFFFFF, True)])
    return {"name": name, "builds": list(SCENE), "ret": "int", "fakes": fakes, "observe": observe,
            "inputs": [{"builds": [b], "args": [BATCH], "setup": entity_setup(b, size, *state)}
                       for b in SCENE for size in (0xD0, 0xD1) for state in states]}


def spawn_setup(build, size, hold, fields):
    def init(w):
        setup(size)(w)
        w.u64(FX_POOL[build], SYSTEM)
        w.u32(SYSTEM + 0x3AC, hold)
        cmd = EXTERNAL if size > 0xD0 else BATCH + 0x40
        w.write(cmd + 0x30, struct.pack("<III", *fields))
    return init


CASES += [
    entity_case("dobj_skelCallback", False),
    entity_case("dobj_skinCallback", True),
    {"name": "fx_spawnCallback", "builds": list(FX_POOL), "ret": "int",
     "fakes": {"FX_ProcessCmd_SpawnEffect": execute, "jqFreeBatchData": lambda mu: None},
     "observe": {"FX_ProcessCmd_SpawnEffect": "q", "jqFreeBatchData": "q"},
     "inputs": [{"builds": [b], "args": [BATCH], "setup": spawn_setup(b, size, hold, fields)}
                for b in FX_POOL for size in (0xD0, 0xD1) for hold in (0, 1)
                for fields in [(0x7FF, 0x1FF, 0x3FF), (0, 0x1FF, 0x3FF),
                               (0x7FF, 0, 0x3FF), (0x7FF, 0x1FF, 0)]]},
]

FRONT_END = {"t6mp_msstore": 0x1427E7320, "t6zm_msstore": 0x1427E53A0, "t6sp_msstore": 0x1423772F8}
SORT_DVAR = {"t6mp_msstore": 0x1427E7068, "t6zm_msstore": 0x1427E50E8, "t6sp_msstore": 0x142369CF0}
VIEW = OBJECTS + 0x2000
DVAR = OBJECTS + 0x3000
LIGHTS = OBJECTS + 0x4000


def scene_setup(build, size, busy, light_type, spot, sort):
    def init(w):
        setup(size, busy)(w)
        cmd = EXTERNAL if size > 0xD0 else BATCH + 0x40
        w.u64(cmd, VIEW)
        w.u8(cmd + 0x14, bool(spot))
        w.u32(VIEW + 0x198, 3)
        w.u32(VIEW + 0x19C, 7)
        w.u8(VIEW + 0x1B0, light_type)
        w.u32(VIEW + 0x730, 2)
        w.u32(VIEW + 0x984, 9)
        w.u64(SORT_DVAR[build], DVAR if sort is not None else 0)
        w.u32(DVAR + 0x18, 1)
        w.u8(DVAR + 0x20, bool(sort))
        # Only the shadowable light array and count of the large backend object are accessed.
        w.u64(FRONT_END[build], LIGHTS - 0x4C0070)
        w.u32(LIGHTS + 0x3C, 2)
        w.u32(LIGHTS + 0x160 + 0x3C, spot)
        w.u32(LIGHTS + 0x160 * 255, 2)
        for stage in (30, 34, 38, 41, 44, 47):
            w.u32(SCENE[build] + 0xDFDD8 + stage * 4, 50 + stage)
            w.u64(SCENE[build] + 0xDFEA0 + stage * 8, MODEL + stage * 8)
    return init


def scene_case(name, calls):
    fakes = {key: (lambda mu: None) for key in calls}
    fakes.update(jqPoll=result, jqFreeBatchData=lambda mu: None)
    return {"name": name, "builds": list(SCENE), "ret": "int", "fakes": fakes,
            "observe": dict(calls, jqPoll="q", jqFreeBatchData="q"),
            "inputs": [{"builds": [b], "args": [BATCH], "setup": scene_setup(b, size, *params)}
                       for b in SCENE for size in (0xD0, 0xD1)
                       for params in [(1, 2, 1, True), (0, 1, 0, False), (0, 2, -1, None),
                                      (0, 2, 0, False), (0, 2, 1, True), (0, 2, 3, True)]]}


CASES += [
    scene_case("r_add_staticmodelCallback", {"R_AddAllStaticModelSurfacesCamera": "iixqiib",
                                            "R_SortAllStaticModelSurfacesCamera": ""}),
    scene_case("r_add_staticmodel_sunCallback", {"R_AddAllStaticModelSurfacesRangeSunShadow": "iii",
                                                "R_SortDrawSurfs": "qi"}),
    scene_case("r_add_bsp_dlightCallback", {"R_GetBspLightSurfs": "q"}),
    scene_case("r_add_smodels_dlightCallback", {"R_GetStaticModelLightSurfs": "iq", "R_SortDrawSurfs": "qi"}),
]

BINK = {"t6mp_msstore": 0x142C64560, "t6zm_msstore": 0x142C625E0, "t6sp_msstore": 0x1427F45E0}


def bink_setup(build, size, started):
    def init(w):
        setup(size)(w)
        w.u64(BINK[build] + 8, MODEL)
        w.u8(BINK[build] + 0x1C, started)
        w.u32(BINK[build] + 0x3FC, 5)
    return init


def model_setup(size, count):
    def init(w):
        setup(size)(w)
        cmd = EXTERNAL if size > 0xD0 else BATCH + 0x40
        w.u32(cmd, count)
        for i in range(count):
            model = OBJECTS + 0x5000 + 0x200 * i
            obj = model + 0x100
            w.u64(cmd + 8 + 8 * i, model)
            w.u64(model + 8, MODEL + 8)  # Deliberately distinct from obj->models[0].
            w.u64(model + 0x10, obj)
            w.u64(model + 0x18, model + 0x190)
            w.f32(model + 0x3C, 0.25 + i)
            w.u32(model + 0x60, 0x1234FFFF - i)
            w.u8(model + 0x68, i & 1)
            w.u8(obj + 0x0D, i)
            if i:
                w.u64(obj + 0x88, obj + 0x90)
                w.u64(obj + 0x90, MODEL + 0x10 * i)
    return init


CASES += [
    {"name": "launch_async_bink_drawCallback", "builds": list(BINK), "ret": "int",
     "fakes": {"R_Cinematic_Lock_textures@BinkMoviePlayer": lambda mu: None, "jqFreeBatchData": lambda mu: None},
     "imports": {"binkw64.dll!BinkDoFrameAsync": (lambda m, mu: 1, 3)},
     "observe": {"R_Cinematic_Lock_textures@BinkMoviePlayer": "", "binkw64.dll!BinkDoFrameAsync": "qii",
                 "jqFreeBatchData": "q"},
     "inputs": [{"builds": [b], "args": [BATCH], "setup": bink_setup(b, size, started)}
                for b in BINK for size in (0xD0, 0xD1) for started in (0, 1)]},
    {"name": "model_skelCallback", "builds": list(SCENE), "ret": "int",
     "fakes": {"R_SkinSceneModel": lambda mu: 9, "jqFreeBatchData": lambda mu: None},
     "observe": {"R_SkinSceneModel": "qqqqqfii", "jqFreeBatchData": "q"},
     "inputs": [{"args": [BATCH], "setup": model_setup(size, count)}
                for size in (0xD0, 0xD1) for count in (-1, 0, 1, 2, 8)]},
]

PLANES = OBJECTS + 0x7000
MINS = PLANES + 0x100
MAXS = MINS + 0x10
BRUSH = OBJECTS + 0x8000
VIS = OBJECTS + 0x9000


def lighting_setup(types, distance, clipped):
    def init(w):
        w.write(MINS, struct.pack("<3f", -1, -1, -1))
        w.write(MAXS, struct.pack("<3f", 1, 1, 1))
        w.write(PLANES, struct.pack("<4f", 0, 1, 0, 3 if clipped else -3) * 6)
        for i, kind in enumerate(types):
            light = LIGHTS + 0x160 * i
            w.u8(light, kind)
            w.write(light + 0x20, struct.pack("<4f", distance, -1, -1, 2))
    return init


def light_case(shape):
    # Sphere center is MINS, so tangent to a light at x=2 with radius 2.
    last = MAXS if shape == "Box" else ("f", 1.0)
    return {"name": "R_GetLightingMask_" + shape, "builds": list(SCENE), "ret": "uint",
            "inputs": [[0, -1, 0, 0, last], [0, 0, 0, 0, last]] +
                      [{"args": [LIGHTS, len(types), PLANES, MINS, last],
                        "setup": lighting_setup(types, dist, clipped)}
                       for types in [(5,), (2,), (5, 2, 5), (4, 5), (2, 2)]
                       for dist in (0, 2, 3, 3.01, float("nan")) for clipped in (False, True)]}


def brush_setup(build, size, glass, count, extra, only):
    def init(w):
        setup(size)(w)
        lighting_setup((5, 2), 0, False)(w)
        cmd = EXTERNAL if size > 0xD0 else BATCH + 0x40
        w.u64(cmd, LIGHTS)
        w.u32(cmd + 8, 2)
        w.u64(cmd + 0x10, PLANES)
        for i, addr in enumerate((MODEL, LOCAL, SCENE[build], VIS, VIS + 16, VIS + 32)):
            w.u64(cmd + 0x20 + 8 * i, addr)
        w.u32(cmd + 0x50, 1)
        w.u32(cmd + 0x54, count)
        w.u8(cmd + 0x58, extra)
        w.u8(cmd + 0x5A, only)
        w.write(VIS + 1, bytes([1, 2, 3, 1]))
        w.u8(VIS + 16 + 3, 1)
        w.u8(VIS + 32 + 4, 1)
        for i in range(1, 5):
            record = SCENE[build] + i * (0x38 if glass else 0x40)
            w.u64(record + (0x20 if glass else 8), BRUSH + i * 0x40)
            w.u8(record + (0x32 if glass else 0x38), 0xCC)
    return init


def brush_case(glass):
    return {"name": "r_sceneents_" + ("glass" if glass else "") + "brushCallback",
            "builds": list(SCENE), "ret": "int",
            "fakes": {"R_CalcReflectionProbeIndex": lambda mu: 0x12A,
                      "R_AddBModelSurfacesCamera": lambda mu: None, "jqFreeBatchData": lambda mu: None},
            "observe": {"R_CalcReflectionProbeIndex": "q", "R_AddBModelSurfacesCamera": "qqqqiib",
                        "jqFreeBatchData": "q"},
            "inputs": [{"builds": [b], "args": [BATCH], "setup": brush_setup(b, size, glass, *params)}
                       for b in SCENE for size in (0xD0, 0xD1)
                       for params in [(0, 0, 0), (4, 0, 0), (4, 1, 1), (4, 0, 1)]]}


CASES += [light_case("Box"), light_case("Sphere"), brush_case(False), brush_case(True)]

WORLD = OBJECTS + 0xA000
DRAW = WORLD + 0x1000
CELLS = WORLD + 0x2000
PROBES = WORLD + 0x3000
VOLUMES = WORLD + 0x4000
NODES = WORLD + 0x5000
WORLD_PTR = {"t6mp_msstore": 0x1428383F8, "t6zm_msstore": 0x142836478, "t6sp_msstore": 0x1423811F8}
DRAW_PTR = {"t6mp_msstore": 0x1427E7328, "t6zm_msstore": 0x1427E53A8, "t6sp_msstore": 0x142377380}


def probes_setup(build, x, indices=(), volume=False, count=8):
    def init(w):
        w.u64(WORLD_PTR[build], WORLD)
        w.u64(DRAW_PTR[build], DRAW)
        w.u32(WORLD + 0x1F0, 2)
        w.u64(WORLD + 0x1F8, PLANES)
        w.u64(WORLD + 0x200, NODES)
        w.u64(WORLD + 0x218, CELLS)
        w.u32(DRAW, count)
        w.u64(DRAW + 8, PROBES)
        w.write(MINS, struct.pack("<3f", x, 0, 0))
        # x > 0 gives cell 0, -2 < x <= 0 gives cell 1 and all else is outside.
        w.write(PLANES, struct.pack("<4fI4fI", 1, 0, 0, 0, 0, 1, 0, 0, -2, 0))
        w.write(NODES, struct.pack("<7H", 3, 3, 1, 4, 3, 2, 0))
        for i, ids in enumerate((indices, (2, 1))):
            w.u8(CELLS + i * 0x48 + 0x38, len(ids))
            w.u64(CELLS + i * 0x48 + 0x40, VIS + 16 * i)
            w.write(VIS + 16 * i, bytes(ids))
        for i, coord in enumerate((0, 1, -1, -2, 2, 0, 1, float("nan"))):
            w.f32(PROBES + 0x58 * i, coord)
        if volume:
            w.u64(PROBES + 3 * 0x58 + 0x48, VOLUMES)
            w.u32(PROBES + 3 * 0x58 + 0x50, 2)
            # First volume rejects at plane six. Second contains points with x >= 1.
            w.write(VOLUMES, struct.pack("<4f", 0, 0, 0, 1) * 5 + bytes(16) +
                    struct.pack("<4f", 1, 0, 0, 0) * 6)
    return init


CASES += [
    {"name": "R_CellForPoint", "builds": list(SCENE), "ret": "int",
     "inputs": [{"builds": [b], "args": [MINS], "setup": probes_setup(b, x)}
                for b in SCENE for x in (-3, -2, -1, 0, 0.01, 1, float("nan"))]},
    {"name": "R_FindNearestReflectionProbeInCell", "builds": list(SCENE), "ret": "uint",
     "inputs": [{"builds": [b], "args": [0, MINS], "setup": probes_setup(b, x, ids)}
                for b in SCENE for x in (-1, 0, 1)
                for ids in [(), (7,), (1, 2), (2, 1), (2, 7, 3, 1), (7, 4, 5, 6, 2)]]},
    {"name": "R_CalcReflectionProbeIndex", "builds": list(SCENE), "ret": "uint",
     "inputs": [{"builds": [b], "args": [MINS], "setup": probes_setup(b, x, (4, 2), volume, count)}
                for b in SCENE for x in (-3, -2, 0, 0.5, 1, 2)
                for volume in (False, True) for count in (7, 8)]},
]

SURFS = OBJECTS + 0x12000
MATERIALS = OBJECTS + 0x14000
TECHNIQUES = OBJECTS + 0x16000
INFO = OBJECTS + 0x18000


def bmodel_setup(build, count, capacity):
    def init(w):
        w.u64(FRONT_END[build], SURFS)
        w.u32(INFO, 2)
        w.u32(BRUSH + 0x38, count)
        for i, region in enumerate((10, 0, 1, 6, 1, 1)):
            surf = MATERIALS + i * 0x200
            material = surf + 0x80
            tech = TECHNIQUES + i * 0x140
            w.u64(SURFS + 2 * 4 + 0x18 * i + 8, surf)
            w.u64(surf + 0x30, material)
            w.u8(surf + 0x38, 0xF0 + i)
            w.u8(surf + 0x3A, i & 1)
            w.u32(material + 8, 0 if i == 1 else 0x40)
            w.u64(material + 0x10, 0xFFFFFFFFFFFFFFFF if i & 1 else 0xA5A500005A5A5A5A)
            w.u8(material + 0x58, region)
            w.u64(material + 0x60, tech)
            w.u64(tech + 0x18, 0 if i == 2 else MODEL)
        # Image-backed cursors and destinations make every write comparable.
        for i in range(10):
            dest = SCENE[build] + 0x200 + i * 0x60
            w.u64(SCENE[build] + i * 8, dest)
            w.u64(SCENE[build] + 0x100 + i * 8, dest + capacity * 8)
    return init


CASES += [
    {"name": "R_AddBModelSurfacesCamera", "builds": list(SCENE), "ret": "void",
     "inputs": [{"builds": [b], "args": [INFO, BRUSH, SCENE[b], SCENE[b] + 0x100, 0x67, 0xA, sun],
                 "setup": bmodel_setup(b, count, cap)}
                for b in SCENE for sun in (0, 1) for count, cap in [(0, 4), (6, 0), (6, 1), (6, 6)]]},
    {"name": "R_AddBModelSurfaces", "builds": list(SCENE), "ret": "uint64",
     "inputs": [{"builds": [b], "args": [INFO, BRUSH, 1, light, SCENE[b] + 0x200, SCENE[b] + 0x200 + cap * 8],
                 "setup": bmodel_setup(b, count, cap)}
                for b in SCENE for light in (0, 1, 255, 0x101) for count, cap in [(0, 4), (6, 0), (6, 1), (6, 6)]]},
]
