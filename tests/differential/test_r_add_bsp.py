"""Store primitive command buffer and BSP submission."""
import struct

from harness import OBJECTS, X
from test_r_portals import DPVS, WORLD
from test_r_dpvs_workers import WORLD_STATIC
from test_r_worker_batch import BATCH, EXTERNAL, FRONT_END, SCENE, result, scene_setup

KEY = 0x3512AD67B8520004
UNUSED = (1 << 64) - 1
INDICES = OBJECTS + 0x800
# New and continued spans, key changes, slot and list exhaustion.
ALLOCATIONS = [
    (UNUSED, 0, 0, 0, 2), (UNUSED, 0, 0, 65024, 2), (UNUSED, 0, 0, 65536, 2),
    (UNUSED, 0, 0, 128, 0), (UNUSED, 16, 128, 512, 0), (KEY, 12, 44, 512, 0),
    (KEY, 8, 5, 512, 2), (KEY, 8, 4, 512, 2), (KEY, 8, 1, 65536, 2),
    (KEY + 1, 32, 128, 512, 2), (KEY + 1, 32, 5, 512, 2), (KEY + 1, 32, 1, 512, 0),
]


def allocation_setup(build, key, pos, remaining, cursor, space):
    def init(w):
        # Keep both the writer and destination in image memory to compare
        # the header, packed indices, sentinel and updated cursors.
        d = DPVS[build]
        backend = d + 0x8000 - 0x4C000
        w.u64(FRONT_END[build], backend)
        w.u64(backend + 0x4C0038, cursor)
        for slot in (pos, cursor):
            w.write(backend + 0x4C000 + 8 * slot, b"\xAA" * 0x240)
        w.write(d, struct.pack("<QIIQQQ", pos, remaining, 0x55555555, key, d + 0x300, d + 0x300 + 8 * space))
        w.write(d + 0x300, b"\xCC" * 16)
        w.write(INDICES, struct.pack("<128H", *(i * 7 + 1 for i in range(128))))
    return init


CASES = [
    {"name": "R_AllocDrawSurf", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [d, KEY, d + 0x18, 4], "setup": allocation_setup(b, *params)}
                for b, d in DPVS.items() for params in ALLOCATIONS]},
    {"name": "R_AddBspDrawSurfs", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [KEY, INDICES, count, d, d + 0x18], "setup": allocation_setup(b, *params)}
                for b, d in DPVS.items() for params in ALLOCATIONS for count in (1, 4, 5, 128)]},
]

SORT = {"t6mp_msstore": 0x1427E6E88, "t6zm_msstore": 0x1427E4F08, "t6sp_msstore": 0x142369AC0}
LIGHTMAP = {"t6mp_msstore": 0x1427E6F50, "t6zm_msstore": 0x1427E4FD0, "t6sp_msstore": 0x142369B98}
STAGES = (0, 3, 7, 16, 19, 29, 33)
REGIONS = OBJECTS + 0x5000
DVAR = OBJECTS + 0x5800
WORK_WORLD = OBJECTS + 0x6000


def worker_setup(build, stage=0, size=0xD0, busy=False, sort=True, shadow=True):
    def init(w):
        scene_setup(build, size, busy, 2, shadow, False)(w)
        cmd = EXTERNAL if size > 0xD0 else BATCH + 0x40
        w.u32(cmd + 0x10, stage)
        w.u64(WORLD[build], WORK_WORLD)
        w.u64(WORLD_STATIC[build], WORK_WORLD + 0x458)
        w.write(WORK_WORLD + 0x460, struct.pack("<8I", 2, 3, 4, 6, 7, 10, 11, 15))
        w.u64(SORT[build], DVAR if sort is not None else 0)
        w.u64(LIGHTMAP[build], DVAR if sort is not None else 0)
        w.u32(DVAR + 0x18, 1)
        w.u8(DVAR + 0x20, bool(sort))
        d = DPVS[build]
        w.u64(FRONT_END[build], d + 0x8000 - 0x4C000)
        w.write(d + 0x8000, b"\xFF" * 0x200)
        w.write(REGIONS, struct.pack("<6I", 0, 3, 17, 1, 7, 129))
        w.write(d + 0x1000, b"\xAA" * 0x280)
        for i in STAGES:
            w.u32(SCENE[build] + 0xDFDD8 + i * 4, 10 + i)
            w.u64(SCENE[build] + 0xDFEA0 + i * 8, d + 0x2000 + 256 * i)
    return init


def sun_range(mu):
    data = mu.reg_read(X.UC_X86_REG_RCX)
    partition = mu.reg_read(X.UC_X86_REG_RDX) & 0xFFFFFFFF
    current, = struct.unpack("<Q", mu.mem_read(data + 24, 8))
    # Only one partition needs to terminate a pending span.
    if partition:
        mu.mem_write(data, struct.pack("<QIIQ", 13, 9, 0, KEY))
    mu.mem_write(data + 24, struct.pack("<Q", current + 8 * (partition + 1)))


CASES += [
    {"name": "R_InitBspDrawSurfRegions", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x1000, REGIONS, count], "setup": worker_setup(b)}
                for b, d in DPVS.items() for count in (-1, 0, 1, 2)]},
    {"name": "R_SortAllBspSurfacesCamera", "builds": list(DPVS), "ret": "void",
     "fakes": {"R_SortDrawSurfs": lambda mu: None}, "observe": {"R_SortDrawSurfs": "qi"},
     "inputs": [{"builds": [b], "args": [stage], "setup": worker_setup(b, sort=sort)}
                for b in DPVS for stage in (0, 1, 2, 3, -1) for sort in (None, False, True)]},
    {"name": "r_add_bspCallback", "builds": list(DPVS), "ret": "int",
     "fakes": {"jqPoll": result, "jqFreeBatchData": lambda mu: None, "R_SortDrawSurfs": lambda mu: None,
               "R_AddAllBspDrawSurfacesRangeCamera": lambda mu: None,
               "R_AddAllBspDrawSurfacesCameraNonlit": lambda mu: None},
     "observe": {"jqPoll": "q", "jqFreeBatchData": "q", "R_SortDrawSurfs": "qi",
                 "R_AddAllBspDrawSurfacesRangeCamera": "iixxqii", "R_AddAllBspDrawSurfacesCameraNonlit": "iiii"},
     "inputs": [{"builds": [b], "args": [BATCH], "setup": worker_setup(b, stage, size, busy, sort, shadow)}
                for b in DPVS for size in (0xD0, 0xD1) for stage in (0, 1, 2, 3)
                for busy, sort, shadow in [(True, None, False), (False, False, True), (False, True, True),
                                           (False, True, False)]]},
    {"name": "r_add_bsp_sunCallback", "builds": list(DPVS), "ret": "int",
     "fakes": {"jqPoll": result, "jqFreeBatchData": lambda mu: None, "R_SortDrawSurfs": lambda mu: None,
               "R_AddAllBspDrawSurfacesRangeSunShadow": sun_range},
     "observe": {"jqPoll": "q", "jqFreeBatchData": "q", "R_SortDrawSurfs": "qi",
                 "R_AddAllBspDrawSurfacesRangeSunShadow": "xiii"},
     "inputs": [{"builds": [b], "args": [BATCH], "setup": worker_setup(b, 0, size, busy, sort)}
                for b in DPVS for size in (0xD0, 0xD1) for busy, sort in [(True, None), (False, True), (False, False)]]},
]

FAST = {"t6mp_msstore": 0x1427E6F30, "t6zm_msstore": 0x1427E4FB0, "t6sp_msstore": 0x142369BB8}
MATERIALS = OBJECTS + 0x8000
VIS = OBJECTS + 0xA000
SURFACES = OBJECTS + 0x10000
LIGHTS = OBJECTS + 0x20000


def range_setup(build, count, fast=True, changed=False, full=False, clipped=False):
    def init(w):
        worker_setup(build, sort=fast)(w)
        d = DPVS[build]
        static = WORK_WORLD + 0x458
        backend = d + 0x8000 - 0x4C000
        w.u32(backend + 0x4C0030, changed)
        w.u64(backend + 0x4C0038, 65536 if full else 0)
        w.u64(FAST[build], DVAR)
        w.u64(static + 0x80, SURFACES)
        w.u64(static + 0x90, MATERIALS)
        w.u64(static + 0x98, VIS + 0x300)
        w.u64(static + 0xA0, VIS + 0x400)
        for i in range(3):
            w.u64(static + 0x48 + 8 * i, VIS + i * 256)
        # Paired indices keep all copied halfwords defined even in passes
        # whose triangle list lives on the stack (B1213).
        for i in range(count):
            pair = i // 2
            w.u8(VIS + i, count > 128 or pair != 2)
            w.u8(VIS + 0x100 + i, count > 128 or pair % 3 == 0)
            w.u8(VIS + 0x200 + i, count > 128 or pair % 3 == 1)
            w.u8(VIS + 0x300 + i, count > 128 or pair != 3)
            w.u8(VIS + 0x400 + i, 0)
            w.u8(SURFACES + 0x60 * i + 0x3B, 8 if count <= 128 and pair == 1 else 0)
            w.write(SURFACES + 0x60 * i + 0x3C, struct.pack("<6f", -1, -1, -1, 1, 1, 1))
            key = KEY if count > 128 else ((pair % 2) << 52) | ((1, 2, 3, 255)[pair % 4] << 44) | (3 << 30)
            w.u64(MATERIALS + 8 * i, key)
        for i in range(6):
            w.write(SCENE[build] + 0x112C74 + i * 16, struct.pack("<4f", 1, 0, 0, -3 if clipped else 4))
        for i, kind in enumerate((5, 2)):
            w.u8(LIGHTS + i * 0x160, kind)
            w.write(LIGHTS + i * 0x160 + 0x20, struct.pack("<4f", 1, 0, 1, 3))
        for i, stage in enumerate((0, 3)):
            region = d + 0x1000 + i * 0x140
            dest = d + 0x2000 + 256 * stage
            w.write(region + 0x100, struct.pack("<QIIQQQI4xQIB", UNUSED, 0, 0, UNUSED, dest, dest + 256,
                                                0, UNUSED, stage, 1))
    return init


CASES += [
    {"name": "R_AddAllBspDrawSurfacesRangeCamera", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [0, n, d + 0x1000, 0, LIGHTS, lights, shadow],
                 "setup": range_setup(b, n, clipped=clip)}
                for b, d in DPVS.items() for n in (0, 18, 130) for shadow in (0, 1)
                for lights, clip in ((0, False), (1, False), (2, False), (2, True))]},
    {"name": "R_AddAllBspDrawSurfacesCameraNonlit", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [0, n, 16, limit], "setup": range_setup(b, n, full=full)}
                for b in DPVS for n in (0, 18, 130) for limit, full in ((1, False), (16, False), (16, True))]},
    {"name": "R_AddAllBspDrawSurfacesRangeSunShadow", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x1100, partition, 0, n], "setup": range_setup(b, n, fast, changed)}
                for b, d in DPVS.items() for n in (0, 18, 130) for partition in (0, 1)
                for fast, changed in ((True, False), (False, False), (True, True))]},
]


def spot_setup(build, partition, count, existing, limit, sort):
    def init(w):
        range_setup(build, count, fast=sort)(w)
        d = DPVS[build]
        geom = OBJECTS + 0x22000
        stage = 37 + 3 * partition
        w.u64(WORK_WORLD + 0x448, geom)
        w.write(geom + 0x30, struct.pack("<HH4xQQ", count, 0, INDICES, 0))
        w.write(INDICES, struct.pack(f"<{count}H", *reversed(range(count))))
        w.u32(SCENE[build] + 0xDFD10 + stage * 4, limit)
        w.u32(SCENE[build] + 0xDFDD8 + stage * 4, existing)
        w.u64(SCENE[build] + 0xDFEA0 + stage * 8, d + 0x6000)
        w.write(d + 0x6000, b"\xAA" * 0x100)
    return init


def allow_setup(build):
    def init(w):
        w.u64(WORLD[build], WORK_WORLD)
        w.u64(WORK_WORLD + 0x4F8, VIS)
        w.u64(WORK_WORLD + 0x500, VIS + 16)
        w.write(VIS, bytes([0, 1, 128, 255]))
        w.write(VIS + 16, bytes([1, 255, 0, 128]))
    return init


CASES += [
    {"name": "R_AddAllBspDrawSurfacesSpotShadow", "builds": list(DPVS), "ret": "void",
     "fakes": {"R_SortDrawSurfs": lambda mu: None}, "observe": {"R_SortDrawSurfs": "qi"},
     "inputs": [{"builds": [b], "args": [partition, 2], "setup": spot_setup(b, partition, n, existing, limit, sort)}
                for b in DPVS for partition in (0, 3) for n in (0, 18, 130)
                for existing, limit, sort in ((0, 16, True), (2, 3, False), (4, 16, True))]},
    {"name": "R_SortBspLightSurfaces", "builds": list(DPVS), "ret": "bool",
     "inputs": [[SURFACES, SURFACES], [SURFACES, SURFACES + 96], [SURFACES + 192, SURFACES],
                [0x140000000, 0x230000000]]},
]
for predicate in ("R_AllowBspSpotLightShadows", "R_AllowStaticModelSpotLight"):
    CASES.append({"name": predicate, "builds": list(DPVS), "ret": "int",
                  "inputs": [{"builds": [b], "args": [i], "setup": allow_setup(b)}
                             for b in DPVS for i in range(4)]})
