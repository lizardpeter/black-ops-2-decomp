"""Visibility workers for static surfaces, scene entities and dynamic models."""
import struct

from harness import OBJECTS, TLS_BLOCK, X
from test_r_portals import DPVS, KEEP_XYZ, WORLD
from test_r_worker_batch import BATCH, WORKER, EXTERNAL, SCENE, lighting_setup, LIGHTS

WORLD_STATIC = {"t6mp_msstore": 0x1427E7380, "t6zm_msstore": 0x1427E5400, "t6sp_msstore": 0x1423773B0}
STATIC = OBJECTS + 0x1000
CELLS = OBJECTS + 0x2000
TREE = OBJECTS + 0x3000
MODELS = OBJECTS + 0x4000
SURFS = OBJECTS + 0x5000
INDEX = OBJECTS + 0x6000
CLIP = OBJECTS + 0x7000
PLANES = OBJECTS + 0x8000


def cell_command(w, build, external, cached, view):
    d = DPVS[build]
    w.u64(BATCH + 8, EXTERNAL)
    w.u64(BATCH + 0x34, WORKER)
    w.u32(WORKER + 8, 0xD1 if external else 0xD0)
    cmd = EXTERNAL if external else BATCH + 0x40
    w.write(cmd, struct.pack("<4B4xQQHH", int(cached >= 0), view, 1, 1, CLIP, CELLS, 3, max(0, cached)))
    # Two visits to cell zero with different clip sources, then a second cell.
    w.write(d + 0xC4C4 + 3 * 4, struct.pack("<3I", 1 << 27 | 1 << 22, 1 << 22 | 2 << 10, 1))
    w.write(d + 0x94 + 2 * 20, struct.pack("<4fI", -1, 0, 0, -1, 0))
    return cmd


def tree_setup(build, offset, occluder=None, children=False, view=0, external=False, cached=-1):
    def init(w):
        d = DPVS[build]
        sp = build == "t6sp_msstore"
        cell_command(w, build, external, cached, view)
        w.u64(WORLD_STATIC[build], STATIC)
        w.u64(TLS_BLOCK + (0x78 if sp else 0x90), d + 0x3000)
        w.u64(TLS_BLOCK + (0x90 if sp else 0xB8), d + 0x3100)
        w.u64(STATIC + 0x30 + 8 * view, d + 0x3020)
        w.u64(STATIC + 0x48 + 8 * view, d + 0x3120)
        for dest in (0x3000, 0x3020, 0x3100, 0x3120):
            w.write(d + dest, bytes([0, 2, 0, 0]))
        w.u64(STATIC + 0x70, INDEX)
        w.u64(STATIC + 0x78, MODELS)
        w.u64(STATIC + 0x80, SURFS)
        w.write(INDEX, struct.pack("<6H", 0, 2, 0, 1, 0, 0))
        w.write(INDEX + 0x20, struct.pack("<4H", 0, 1, 2, 0))
        w.u64(CELLS + 0x20, TREE if offset is not None else 0)
        w.write(CLIP, struct.pack("<4fI", 1, 0, 0, offset or 0, 0))
        w.u32(CLIP + 0x140, 1)
        w.write(PLANES, struct.pack("<QI", CLIP, 1))
        w.write(KEEP_XYZ[build], struct.pack("<4I", 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0))
        w.u32(d + 0xC4A0, int(occluder is not None))
        if occluder is not None:
            w.write(d + 0xB050, struct.pack("<4f", 1, 0, 0, occluder) * 5)
        for i, (lo, hi) in enumerate([(-10, 10), (-8, -1), (1, 8)]):
            w.write(TREE + 0x30 * i, struct.pack("<6f4HQi", lo, -1, -1, hi, 1, 1,
                    2 if children and not i else 0, 3 if not i else 1, 1 + i, 3 if not i else 1, INDEX + 0x20 + 2 * i, 0x30))
        for i, x in enumerate([-4, 0, 4]):
            box = struct.pack("<6f", x - 1, -1, -1, x + 1, 1, 1)
            w.write(MODELS + 36 * i, box)
            w.write(SURFS + 96 * i + 60, box)
    return init


CASES = [
    {"name": "R_AddAabbTreeSurfacesInFrustum_r", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [TREE, CLIP, 5, int(occ is not None), d + 0xB050],
                 "setup": tree_setup(b, offset, occ, children)}
                for b, d in DPVS.items() for offset in (-12, -10, 0, 10, 12)
                for occ in (None, -12, 0, 12) for children in (False, True)]},
    {"name": "R_AddCellStaticSurfacesInFrustum", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [CELLS, PLANES, view], "setup": tree_setup(b, offset, occ)}
                for b in DPVS for offset in (None, 0, 12) for view in (0, 1) for occ in (None, 12)]},
    {"name": "r_dpvs_staticCallback", "builds": list(DPVS), "ret": "int",
     "fakes": {"jqFreeBatchData": lambda mu: None}, "observe": {"jqFreeBatchData": "q"},
     "inputs": [{"builds": [b], "args": [BATCH], "setup": tree_setup(b, 0, 0, False, view, external, cached)}
                for b in DPVS for view in (0, 2) for external in (False, True) for cached in (-1, 0, 1, 3)]},
]


def scene_command(build, external, cached, view):
    def init(w):
        cmd = cell_command(w, build, external, cached, view)
        w.u32(cmd + 0x10, 13)
        w.u32(SCENE[build] + 0x179548, 2)
    return init


def box_setup(offset):
    def init(w):
        w.write(TREE, struct.pack("<6f", -1, -2, -3, 1, 2, 3))
        w.write(CLIP, struct.pack("<4fI4fI", 1, 0, 0, offset, 0, -1, 1, -2, -9, 0))
    return init


CASES.extend([
    {"name": "r_dpvs_sceneentCallback", "builds": list(DPVS), "ret": "int",
     "fakes": {"R_AddCellSceneEntSurfacesInFrustum": lambda mu: None, "jqFreeBatchData": lambda mu: None},
     "observe": {"R_AddCellSceneEntSurfacesInFrustum": "iiqiii", "jqFreeBatchData": "q"},
     "inputs": [{"builds": [b], "args": [BATCH], "setup": scene_command(b, external, cached, view)}
                for b in DPVS for external in (False, True) for cached in (-1, 0, 1, 3) for view in (0, 2)]},
    {"name": "R_CullBoxDpvs", "builds": list(DPVS), "ret": "int",
     "inputs": [{"args": [TREE, TREE + 12, CLIP, n], "setup": box_setup(offset)}
                for n in (-1, 0, 1, 2) for offset in (-2, -1, -0.999, 0, 1)]},
])


SKY_MODEL = {"t6mp_msstore": 0x142C402E0, "t6zm_msstore": 0x142C3E360, "t6sp_msstore": 0x1427D0418}


def alloc_lighting(mu):
    out, = struct.unpack("<Q", mu.mem_read(mu.reg_read(X.UC_X86_REG_RSP) + 40, 8))
    handle, = struct.unpack("<H", mu.mem_read(mu.reg_read(X.UC_X86_REG_R9), 2))
    mu.mem_write(out, struct.pack("<BBH", 3, 5, 100 + handle))
    return int(handle != 3)


def entity_setup(build, dobj, external, count, extra, lightmap):
    def init(w):
        d = DPVS[build]
        lighting_setup((5, 2), 0, False)(w)
        w.u64(SKY_MODEL[build], MODELS + 2)
        w.u64(BATCH + 8, EXTERNAL)
        w.u64(BATCH + 0x34, WORKER)
        w.u32(WORKER + 8, 0xD1 if external else 0xD0)
        cmd = EXTERNAL if external else BATCH + 0x40
        w.u64(cmd, LIGHTS)
        w.u32(cmd + 8, 2)
        w.u64(cmd + 0x10, CLIP)
        for i, addr in enumerate((INDEX, INDEX + 0x100, d + 0x2000, d + 0x3000, d + 0x3040, d + 0x3080)):
            w.u64(cmd + 0x20 + 8 * i, addr)
        w.write(cmd + 0x50, struct.pack("<II3B", 1, count, extra, not extra, lightmap))
        w.write(d + 0x3001, bytes([0, 1, 3, 1, 1]))
        w.u8(d + 0x3044, 1)
        for i in range(1, 6):
            ent = d + 0x2000 + i * (0xA0 if dobj else 0x70)
            handle = d + 0x3100 + 2 * i
            w.write(handle, struct.pack("<H", i))
            if dobj:
                w.u64(ent + 0x80, handle)
                w.write(ent + 0x34, struct.pack("<6f", -1, -1, -1, 1, 1, 1))
                w.write(ent + 0x88, struct.pack("<f", i * 0.5))
                w.u8(ent + 0x9A, i % 2)
            else:
                w.u64(ent + 8, MODELS + i)
                w.write(ent + 0x30, struct.pack("<3f", 0, 0, 0))
                w.write(ent + 0x40, struct.pack("<3f", i * 0.5, 1, 2))
                w.u64(ent + 0x58, handle)
                w.u32(ent + 0x60, 42 + i)
                w.u8(ent + 0x64, i + 7)
                w.u8(ent + 0x67, i % 2)
    return init


for dobj in (False, True):
    submit = "R_AddDObjSurfacesCamera" if dobj else "R_AddXModelSurfacesCamera"
    CASES.append({
        "name": "r_sceneents_dobjCallback" if dobj else "R_AddSceneEntSurfs_SceneModels",
        "builds": list(DPVS), "ret": "int" if dobj else "void",
        "fakes": {"R_AllocModelLighting": alloc_lighting, submit: lambda mu: None, "jqFreeBatchData": lambda mu: None},
        # x covers stack-local outputs and unused camera arguments removed by LTCG.
        "observe": {"R_AllocModelLighting": "qfbqx", "jqFreeBatchData": "q",
                    submit: "qiiqqixbxxb" if dobj else "qqxiiixqqiiib"},
        "inputs": [{"builds": [b], "args": [BATCH if dobj else EXTERNAL if external else BATCH + 0x40],
                    "setup": entity_setup(b, dobj, external, count, extra, lightmap)}
                   for b in DPVS for external in (False, True) for count in (0, 5)
                   for extra, lightmap in [(0, 0), (0, 1), (1, 1)]],
    })


MODEL_LIGHT = {"t6mp_msstore": 0x14444EA30, "t6zm_msstore": 0x14444CAB0, "t6sp_msstore": 0x1440E8BC0}


def allocation_setup(build, cached, dx, primary, mode):
    def init(w):
        d = DPVS[build]
        g = MODEL_LIGHT[build]
        w.u64(WORLD[build], STATIC)
        w.write(MODELS, struct.pack("<3f", 1, 2, 3))
        w.write(d + 0x1000, struct.pack("<H", 37 if cached else 0))
        w.u32(d + 0x1010, 0xDEADBEEF)
        w.u32(g + 4, 4)
        w.u64(g + 0x38, d + 0x2000)
        w.u64(g + 0x40, d + 0x3000)
        w.u64(g + 0x48, d + 0x4000)
        w.u32(g + 0x50, int(mode == "failed"))
        w.write(d + 0x2000 + 32 * 4, struct.pack("<BBH", primary, 31, 37))
        w.write(d + 0x3000 + 32 * 12, struct.pack("<3f", 1 + dx, 2, 3))
        w.write(d + 0x4000, b"\xEE" * (52 * 64))
        for i in range(3):
            bits = d + 0x6000 + 8 * i
            w.u64(g + 0x78 + 8 * i, bits)
            w.u32(bits, 0 if mode == "full" else (0xFFFFFFFF, 0x7FFFFFFF, 0x3FFFFFFF)[i])
            w.u32(bits + 4, 0x80000010 if mode == "last" or i != 1 else 0)
        w.u32(g + 0x94, 2)
        w.u32(g + 0x98, 1)
    return init


CASES.append({
    "name": "R_AllocModelLighting", "builds": list(DPVS), "ret": "uint",
    "fakes": {"R_CalcReflectionProbeIndex": lambda mu: 0x109, "R_GetLightingAtPoint": lambda mu: 0x103},
    "observe": {"R_CalcReflectionProbeIndex": "q", "R_GetLightingAtPoint": "qqhqqxb"},
    "inputs": [{"builds": [b], "args": [MODELS, ("f", tol), hero, d + 0x1000, d + 0x1010],
                "setup": allocation_setup(b, cached, dx, primary, mode)}
               for b, d in DPVS.items() for hero in (0, 1) for mode in ("wrap", "last", "full", "failed")
               for cached, dx, primary, tol in [(False, 0, 7, 0), (True, 0, 7, 0), (True, 0, 255, 0),
                                               (True, 1, 7, 1), (True, 1, 7, 1.01), (True, float("nan"), 7, 0)]],
})
