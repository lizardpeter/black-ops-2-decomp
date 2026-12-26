"""Store spotlight frustum queries, from BSP nodes down to individual shadow casters."""
import struct

from harness import OBJECTS
from test_r_portals import DPVS, WORLD
from test_r_worker_batch import FRONT_END, SCENE

WORLD_DATA = OBJECTS
TREE = OBJECTS + 0x1000
CELLS = OBJECTS + 0x2000
NODES = OBJECTS + 0x3000
PLANES = OBJECTS + 0x3100
MINS = OBJECTS + 0x3200
MAXS = MINS + 12
INDICES = OBJECTS + 0x3300
CLIP = OBJECTS + 0x3400
CAST = OBJECTS + 0x3500
SURFS = OBJECTS + 0x4000
INST = OBJECTS + 0x5000


def frustum_setup(build, extent=5, plane=0, clipped=False, initial=0, visited=0, nan=False):
    def init(w):
        d = DPVS[build]
        w.u64(WORLD[build], WORLD_DATA)
        w.u32(WORLD_DATA + 0x1F0, 10)
        w.u64(WORLD_DATA + 0x1F8, PLANES)
        w.u64(WORLD_DATA + 0x200, NODES)
        w.u32(WORLD_DATA + 0x210, 2)
        w.u64(WORLD_DATA + 0x218, CELLS)
        w.u64(WORLD_DATA + 0x4C8, INDICES)
        w.u64(WORLD_DATA + 0x4D0, INST)
        w.u64(WORLD_DATA + 0x4D8, SURFS)
        w.u64(WORLD_DATA + 0x4F8, CAST)
        w.u64(WORLD_DATA + 0x500, CAST + 8)
        w.write(CAST, bytes([1, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 1, 1, 0, 0]))
        w.write(MINS, struct.pack("<6f", -extent, -extent, -extent, extent, extent, extent))
        for i in range(6):
            w.write(CLIP + 16 * i, struct.pack("<4f", 1, 0, 0, -12 if clipped and i == 5 else 3))
        w.write(PLANES, struct.pack("<4fBB2x", 1, 0, 0, plane, 0, 0))
        # Both sides cross the plane for the centered query. Cell 1 occurs
        # twice, cell 10 exercises the second visited byte.
        w.write(NODES, struct.pack("<10H", 11, 8, 11, 4, 1, 0, 10, 0, 1, 0))
        w.u64(CELLS + 32, TREE + 48)
        w.u64(CELLS + 72 * 9 + 32, TREE + 96)
        w.write(INDICES, struct.pack("<8H", 1, 0, 2, 4, 2, 3, 5, 0))
        for i in range(3):
            start = 4 if i == 2 else 0
            w.write(TREE + i * 48, struct.pack("<6f4HQi", -10, -10, -10, 10, 10, 10, 2 if not i else 0,
                                               4, start, 4, INDICES + 2 * start, 48))
        for i, x in enumerate((1, -1, 0, -6, 8, float("nan") if nan else 5)):
            bounds = struct.pack("<6f", x, -1, -1, x + 1, 1, 1)
            w.write(SURFS + 96 * i + 0x3C, bounds)
            w.write(INST + 36 * i, bounds)
        w.write(d + 0x1000, b"\xCC" * 0x2000)
        w.u32(d + 0x100, initial)
        w.u32(d + 0x108, visited)
    return init


CASES = []
for kind in ("Surfaces", "StaticModels"):
    CASES += [
        {"name": "R_AABBTreeFrustum" + kind + "_r", "builds": list(DPVS), "ret": "void",
         "inputs": [{"builds": [b], "args": [TREE + offset, MINS, MAXS, CLIP, 6, 0, d + 0x1000, 1024, d + 0x100],
                     "setup": frustum_setup(b, extent, 0, clip, count, nan=nan)}
                    for b, d in DPVS.items() for offset in (0, 48, 96)
                    for extent, clip, count, nan in [(5, False, 0, False), (10, False, 0, False), (1, True, 0, False),
                                                      (5, False, 1023, False), (5, False, 1024, False),
                                                      (5, False, 0, True), (-20, False, 0, False)]]},
        {"name": "R_Frustum" + kind + "_r", "builds": list(DPVS), "ret": "void",
         "inputs": [{"builds": [b], "args": [NODES, MINS, MAXS, CLIP, 6, 0, d + 0x1000, 1024, d + 0x100, d + 0x108],
                     "setup": frustum_setup(b, 5, plane, visited=visited)}
                    for b, d in DPVS.items() for plane in (-10, -5, 0, 5, 10) for visited in (0, 1, 0x200, 0x201)]},
    ]


def light_setup(build, kind, spot, radius, clipped, full=False):
    def init(w):
        frustum_setup(build)(w)
        d = DPVS[build]
        backend = d + 0x8000 - 0x4C000
        w.u64(FRONT_END[build], backend)
        w.u32(backend + 0x4D5F10, 2)
        w.u32(backend + 0x4C0070 + 0x160 + 0x3C, spot)
        w.u64(backend + 0x4C0038, 65536 if full else 0)
        w.write(d + 0x8000, b"\xAA" * 256)
        w.u8(LIGHTS, kind)
        w.write(LIGHTS + 0x20, struct.pack("<4f", 0, 0, 0, radius))
        for i in range(6):
            w.write(SCENE[build] + 0x112C74 + 16 * i, struct.pack("<4f", 1, 0, 0, -12 if clipped else 3))
        for stage in (37, 40, 43, 46):
            w.u32(SCENE[build] + 0xDFDD8 + 4 * stage, 77)
            w.u64(SCENE[build] + 0xDFEA0 + 8 * stage, d + 0x6000)
        w.u64(WORLD_DATA + 0x4E8, MATERIALS)
        for i in range(6):
            w.u64(MATERIALS + 8 * i, 0x123450000000 + ((i // 3) << 34))
    return init


LIGHTS = OBJECTS + 0x6000
MATERIALS = OBJECTS + 0x7000
LIGHT_INPUTS = [{"builds": [b], "args": [LIGHTS], "setup": light_setup(b, *params)}
                for b in DPVS for params in [(1, 0, 1, False), (2, -1, 8, False), (2, 0, 8, True),
                                              (2, 0, 1, False), (2, 3, 10, False), (2, 1, 8, False, True)]]
CASES.append({"name": "R_GetBspLightSurfs", "builds": list(DPVS), "ret": "void", "inputs": LIGHT_INPUTS})

CORRECTED_LOD = {"t6mp_msstore": 0x1427F1950, "t6zm_msstore": 0x1427EF9D0, "t6sp_msstore": 0x1423C8350}
DRAW_INSTANCES = OBJECTS + 0x9000
MODEL = OBJECTS + 0xA000
MODEL_SURFS = OBJECTS + 0xB000
HANDLES = OBJECTS + 0xC000


def model_setup(build, view, spot, scale, bias, cull, full=False, kind=2):
    def init(w):
        light_setup(build, kind, spot, 12, False, full)(w)
        w.write(CORRECTED_LOD[build] + 0x70 * view, struct.pack("<5f", 0, 0, 0, scale, bias))
        w.u64(WORLD_DATA + 0x4E0, DRAW_INSTANCES)
        for stage in (38, 41, 44, 47):
            w.u32(SCENE[build] + 0xDFDD8 + 4 * stage, 77)
            w.u64(SCENE[build] + 0xDFEA0 + 8 * stage, DPVS[build] + 0x6000)
        for i in range(6):
            addr = DRAW_INSTANCES + i * 0xD0
            w.write(addr, struct.pack("<4f", cull, i, 3 - i, i + 1))
            w.write(addr + 0x34, struct.pack("<fQ", 1.5 if i > 2 else 0.75, MODEL))
        w.u8(MODEL + 10, 4)
        w.u64(MODEL + 0x40, MODEL_SURFS)
        w.u64(MODEL + 0x48, HANDLES)
        w.write(MODEL + 0xF4, struct.pack("<H", 2))
        w.write(MODEL + 0x50, struct.pack("<fHH", 3.5, 2, 0))
        w.write(MODEL + 0x6C, struct.pack("<fHH", 10, 2, 2))
        for i in range(4):
            material = HANDLES + (i + 1) * 256
            w.u64(HANDLES + i * 8, material)
            w.u32(material + 8, 0 if i == 1 else 0x40)
            w.u64(material + 16, 0x51FFF00000000000 + (i << 32))
            w.write(MODEL_SURFS + i * 0x70 + 2, struct.pack("<H", 0x80 if i == 2 else 0))
    return init


CASES.append({"name": "R_GetStaticModelLightSurfs", "builds": list(DPVS), "ret": "void",
              "inputs": [{"builds": [b], "args": [view, LIGHTS], "setup": model_setup(b, view, *params)}
                         for b in DPVS for view in (0, 3)
                         for params in [(0, 1, 0, 50), (2, 2, 1, 9), (1, 4, 0.1, 100), (0, 1, 0, 1),
                                        (3, 1, 0, 99, True), (-1, 1, 0, 10), (1, 1, 0, 10, False, 1)]]})

VIEW_ORG = {"t6mp_msstore": 0x1427E7514, "t6zm_msstore": 0x1427E5594, "t6sp_msstore": 0x1423BDF14}
SPOT_A = OBJECTS + 0xD000
SPOT_B = SPOT_A + 0x160
DIRECTIONS = [(0, 0, 1), (0, -1, 0), (1, 0, 0), (-0.6, 0.8, 0), (-0.45, -0.45, 0.77), (0, 0, 0),
              (0.85, 0.1, -0.51), (0.2, 0.45, -0.87)]


def spotlight_setup(build, direction, cosine=1, types=(2, 2), radius=12):
    def init(w):
        w.write(VIEW_ORG[build], struct.pack("<3f", 1.25, -3.5, 2))
        w.u8(SPOT_A, types[0])
        w.u8(SPOT_B, types[1])
        w.write(SPOT_A + 0x14, struct.pack("<8f", *direction, 3.25, 0.5, -1, radius, cosine))
        w.write(SPOT_B + 0x20, struct.pack("<4f", 5.25, 4.5, -4, 24))
        w.write(DPVS[build] + 0x1000, b"\xCD" * 96)
    return init


CASES += [
    {"name": "R_LightImportanceGreaterEqual", "builds": list(DPVS), "ret": "bool",
     "inputs": [{"builds": [b], "args": [SPOT_A, SPOT_B], "setup": spotlight_setup(b, DIRECTIONS[0], 1, types, radius)}
                for b in DPVS for types in [(2, 5), (5, 2), (5, 5), (2, 2), (3, 5)]
                for radius in (0, 11.99, 12, 12.01, float("nan"))]},
    {"name": "R_ComputeSpotLightCrossDirs", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [SPOT_A, d + 0x1000], "setup": spotlight_setup(b, direction)}
                for b, d in DPVS.items() for direction in DIRECTIONS]},
    {"name": "R_CalcSpotLightPlanes", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [SPOT_A, ("f", offset), d + 0x1000],
                 "setup": spotlight_setup(b, direction, cosine)}
                for b, d in DPVS.items() for direction in DIRECTIONS
                for cosine, offset in [(0, 0), (0.55, 0.2), (0.8, 3.4), (1, 0.1), (1.01, 1), (-0.2, -2)]]},
]

DLIGHT_LIMIT = {"t6mp_msstore": 0x1427E6C18, "t6zm_msstore": 0x1427E4C98, "t6sp_msstore": 0x142369898}
DLIGHT_DVAR = OBJECTS + 0xD500


def partition_setup(build, lights, limit, culled):
    def init(w):
        scene = SCENE[build]
        w.write(VIEW_ORG[build], struct.pack("<3f", 0, 0, 0))
        w.u64(DLIGHT_LIMIT[build], DLIGHT_DVAR if limit is not None else 0)
        w.u32(DLIGHT_DVAR + 0x18, 6)
        w.u32(DLIGHT_DVAR + 0x20, limit or 0)
        w.u32(scene + 0x110044, len(lights))
        for i, (kind, x, radius) in enumerate(lights):
            addr = scene + 0x110050 + i * 0x160
            w.u8(scene + 0x112C50 + i, (culled >> i) & 1)
            w.write(addr, bytes([i + 1]) * 0x160)
            w.u8(addr, kind)
            w.write(addr + 0x20, struct.pack("<4f", x, 1, 0, radius))
            w.write(addr + 0x58, struct.pack("<4f", i, i * 0.4, i * 0.6, 1))
        w.write(DPVS[build] + 0x1000, b"\xAA" * (0x160 * 4))
    return init


LIGHT_SETS = [
    [], [(5, 1, 10)], [(5, 0, 10), (2, 9, 19)], [(2, 9, 19), (5, 0, 10)],
    [(5, 0, 10), (5, 10, 10), (5, 0, 20)], [(5, 1, 10), (5, 2, 11), (5, 4, 8), (5, 3, 10)],
    [(2, 1, 0)] * 8, [(5, i * 11, 16) for i in range(12)], [(5, i * 11, 16) for i in reversed(range(12))],
    [(2 if i % 3 else 5, ((i * 7) % 32) * 12, 5 + (i % 7) * 3) for i in range(32)],
]
CASES.append({
    "name": "R_GetPointLightPartitions", "builds": list(DPVS), "ret": "int",
    "inputs": [{"builds": [b], "args": [d + 0x1000], "setup": partition_setup(b, lights, limit, culled)}
               for b, d in DPVS.items() for lights in LIGHT_SETS for limit in (None, 0, 1, 2, 4) for culled in (0, 0x5A)],
})
