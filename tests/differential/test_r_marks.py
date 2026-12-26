"""Material filters and box queries used for world and static-model marks."""
import struct

from harness import OBJECTS, X
from test_r_light_frustum import MINS, MAXS, NODES, SURFS, TREE, frustum_setup
from test_r_portals import DPVS, KEEP_XYZ

ALLOW = {"t6mp_msstore": 0x140741630, "t6zm_msstore": 0x14073F170, "t6sp_msstore": 0x1405E6250}
MARK = OBJECTS + 0xB000
LISTS = OBJECTS + 0xB080


def mark_setup(build, required=3, limit=0, plane=0, visited=0, nan=False):
    def init(w):
        frustum_setup(build, extent=5, initial=limit, plane=plane, visited=visited, nan=nan)(w)
        w.u64(LISTS, DPVS[build] + 0x1000)
        w.u32(MARK + 0x18, required)
        w.u32(MARK + 0x1C, 0xAA)
        for i, (sort, flags, types) in enumerate(((24, 0, 7), (2, 4, 7), (2, 0, 1), (2, 0, 3), (3, 1, 3), (9, 0, 7))):
            material = MARK + 256 * (1 + i)
            w.u64(SURFS + i * 96 + 0x30, material)
            w.u8(material + 0xD, sort)
            w.u32(material + 8, flags)
            w.u32(material + 0x18, types)
            w.u32(material + 0x1C, 0xCC)
    return init


CASES = [
    {"name": "R_AllowMarks", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [i, MARK], "setup": mark_setup(b, mask)}
                for b in DPVS for i in range(6) for mask in (0, 1, 3, 7)]},
    {"name": "R_AllowSmodelMarks", "builds": list(DPVS), "ret": "int", "inputs": [[0], [13], [65535]]},
    {"name": "R_AABBTreeBoxSurfaces_r", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [TREE + offset, MINS, MAXS, ALLOW[b], MARK, d + 0x1000, 256, d + 0x100],
                 "setup": mark_setup(b, mask, count, nan=nan)}
                for b, d in DPVS.items() for offset in (0, 48, 96)
                for mask, count, nan in [(1, 0, False), (3, 0, False), (3, 0, True), (1, 255, False), (3, 256, False)]]},
    {"name": "R_AABBTreeBoxStaticModels_r", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [TREE + offset, MINS, MAXS, 0, d + 0x1000, 32, d + 0x100],
                 "setup": mark_setup(b, limit=count, nan=nan)}
                for b, d in DPVS.items() for offset in (0, 48, 96)
                for count, nan in [(0, False), (0, True), (31, False), (32, False)]]},
    {"name": "R_BoxSurfaces_r", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [NODES, MINS, MAXS, 0, MARK, LISTS, 256, d + 0x100, 1, d + 0x108],
                 "setup": mark_setup(b, 1, plane=plane, visited=visited)}
                for b, d in DPVS.items() for plane in (-9, 0, 9) for visited in (0, 1, 0x200, 0x201)]},
    {"name": "R_BoxStaticModels_r", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [NODES, MINS, MAXS, 0, d + 0x1000, 32, d + 0x100, d + 0x108],
                 "setup": mark_setup(b, plane=plane, visited=visited)}
                for b, d in DPVS.items() for plane in (-9, 0, 9) for visited in (0, 1, 0x200, 0x201)]},
]

POINTS = OBJECTS + 0xC000
PLANE = POINTS + 0x200
ORIGIN = POINTS + 0x240
AXIS = ORIGIN + 12
VIEW = AXIS + 36


def chop_setup(xs, slanted):
    def init(w):
        w.write(PLANE, struct.pack("<4f", *((0.75, -0.3, 0.2, 0.1) if slanted else (1, 0, 0, 0))))
        for i, x in enumerate(xs):
            w.write(POINTS + i * 24, struct.pack("<6f", x, i - 2, i * 0.3, i * 0.1, 0.25, 0.75 - i * 0.1))
    return init


def projection_setup(build, flags, rotated):
    def init(w):
        mark_setup(build)(w)
        w.u32(MARK + 8, flags)
        w.write(DPVS[build] + 0x3000, b"\xBD" * 0x7E8)
        w.write(ORIGIN, struct.pack("<3f", 0.121, -0.223, 1.2))
        axis = (0.8, -0.6, 0, 0.6, 0.8, 0, 0, 0, 1) if rotated else (1, 0, 0, 0, 1, 0, 0, 0, 1)
        w.write(AXIS, struct.pack("<9f", *axis))
        w.write(VIEW, struct.pack("<3f", 1.2, 3.4, 5.6))
    return init


CASES += [
    {"name": "R_ChopWorldPolyBehindPlane", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [len(xs), POINTS, d + 0x3000, PLANE], "setup": chop_setup(xs, slanted)}
                for b, d in DPVS.items() for slanted in (False, True)
                for xs in [(), (-1, -2, -3), (1, 2, 3), (-0.5, 0, 0.5), (-1, 2, 1), (1, 0, -1, -0.5),
                           (3, 1, -1, -2, 0.5), (0, 1, -2, -1, 1, 1, 2, 2, 3, 4, 5, 6, -2, 1)]]},
    {"name": "R_GetMarkFragmentClipPlanes", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [ORIGIN, AXIS, ("f", r), d + 0x3000],
                 "setup": projection_setup(b, 0, rotated)}
                for b, d in DPVS.items() for rotated in (False, True) for r in (0, 1.2, 5)]},
    {"name": "R_MarkFragments_Begin", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x3000, mode, ORIGIN, AXIS, ("f", r), VIEW, MARK],
                 "setup": projection_setup(b, flags, rotated)}
                for b, d in DPVS.items() for mode in (0, 1) for flags in (0, 2, 16, 0xFF)
                for rotated in (False, True) for r in (0, 1.2, 5)]},
]

def transform_setup(build, count, rotated):
    def init(w):
        projection_setup(build, 0, rotated)(w)
        for i in range(count):
            w.write(POINTS + 16 * i, struct.pack("<4f", 0.15 * i, i - 1, 2 - i, i + 0.4))
        w.u32(POINTS + 0xB0, count)
    return init


def winding_setup(z, p):
    def init(w):
        w.write(ORIGIN, struct.pack("<3f", 0, 0, z))
        w.write(POINTS, struct.pack("<9f", 1, 0, 0, 0, 0, 0, 0, p, 0))
    return init


CASES += [
    {"name": "R_ChopPolyBehindPlane", "builds": list(DPVS), "ret": "int",
     "inputs": next(case["inputs"] for case in CASES if case["name"] == "R_ChopWorldPolyBehindPlane")},
    {"name": "R_Mark_TransformClipPlanes", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [POINTS, AXIS, POINTS if inplace else d + 0x3000],
                 "setup": transform_setup(b, count, rotated)}
                for b, d in DPVS.items() for count in (0, 1, 6, 11)
                for rotated in (False, True) for inplace in (False, True)]},
    {"name": "R_MarkFragment_IsTriangleRejected", "builds": list(DPVS), "ret": "bool",
     "inputs": [{"args": [ORIGIN, POINTS, POINTS + 12, POINTS + 24], "setup": winding_setup(z, p)}
                for z in (-1, -0.5, 0, 0.49, 0.5, 1, float("nan")) for p in (-1, 0, 1)]},
]

CORE = OBJECTS + 0xD000
CONTEXT = CORE + 0x80
VERTS = CORE + 0x100
NORMALS = CORE + 0x120
CLIPPERS = CORE + 0x200
CLIPPED = CORE + 0x300


def fragment_setup(build, planes, tris, points, backwards=False):
    def init(w):
        projection_setup(build, 2, True)(w)
        d = DPVS[build]
        info = d + 0x3000
        w.u64(CORE, info)
        w.u64(CORE + 8, CONTEXT)
        w.write(CORE + 0x1C, struct.pack("<3f", 0, 0, -1 if backwards else 1))
        w.u64(CORE + 0x28, CLIPPERS)
        w.u64(CORE + 0x30, AXIS)
        w.u64(CORE + 0x38, AXIS)
        w.write(CONTEXT, bytes([1, 2, 3, 8, 5, 6]))
        w.u32(info + 0x58, tris + 2)
        w.u64(info + 0x60, d + 0x4000)
        w.u32(info + 0x68, points + 4)
        w.u64(info + 0x70, d + 0x4200)
        w.u32(info + 0x7CC, 2)
        w.u32(info + 0x7D0, 4)
        w.write(d + 0x4000, b"\xCD" * 0x400)
        for i, xyz in enumerate(((5, 1, 0.23), (-3, -1, 0.04), (2, 6, -0.45))):
            weights = [float(i == j) for j in range(3)]
            w.write(CLIPPED + 24 * i, struct.pack("<6f", *xyz, *weights))
            w.write(POINTS + 16 * i, struct.pack("<3fI", *xyz, (0x1FF802AA, 0xEBA02813, 0x10034AAA)[i]))
            w.u64(VERTS + i * 8, POINTS + 16 * i)
            w.u64(NORMALS + i * 8, POINTS + 16 * i + 12)
        w.write(CLIPPERS, struct.pack("<12f", 1, 0, 0, 0, 0, 1, 0, 2, 0, 0, -1, 8))
        w.u32(CLIPPERS + 0xB0, planes)
    return init


CAPACITIES = [(0, 2, 3), (0, 3, 3), (0, 3, 2), (1, 5, 8), (1, 6, 8), (2, 16, 8), (3, 16, 8)]
for transform in (0, 1):
    suffix = "$00" if transform else "$0A"  # symbols.scoped_name of the MSVC template instantiation
    CASES += [
        {"name": f"?$R_AddMarkFragment@{suffix}", "builds": list(DPVS), "ret": "int",
         "inputs": [{"builds": [b], "args": [CLIPPED, CLIPPERS, CONTEXT, base, tris, d + 0x4000, points,
                                             NORMALS, AXIS if transform else 0, d + 0x4200],
                     "setup": fragment_setup(b, planes, tris, points)}
                    for b, d in DPVS.items() for planes, tris, points in CAPACITIES for base in (0, 65534)]},
        {"name": f"?$R_MarkModelCoreCallback@{suffix}", "builds": list(DPVS), "ret": "bool",
         "inputs": [{"builds": [b], "args": [CORE, VERTS, NORMALS],
                     "setup": fragment_setup(b, planes, tris, points, backwards)}
                    for b in DPVS for planes, tris, points in CAPACITIES for backwards in (False, True)]},
    ]

WORLD_DRAW = {"t6mp_msstore": 0x1427E7328, "t6zm_msstore": 0x1427E53A8, "t6sp_msstore": 0x142377380}
WORLD_VERTS = {"t6mp_msstore": 0x142C3EA10, "t6zm_msstore": 0x142C3CA90, "t6sp_msstore": 0x1427CEC30}
DRAW = OBJECTS + 0xE000
WORLD_INDICES = DRAW + 0x100
STREAM = DRAW + 0x200


def brush_setup(build, planes, tris, points, count, flags, lmap, probe):
    def init(w):
        fragment_setup(build, planes, tris, points)(w)
        d = DPVS[build]
        w.u8(d + 0x3150, flags & 1)
        w.u8(d + 0x3151, (flags >> 1) & 1)
        w.u64(WORLD_DRAW[build], DRAW)
        w.u64(WORLD_VERTS[build], STREAM)
        w.u64(DRAW + 0x70, WORLD_INDICES)
        w.write(WORLD_INDICES + 6, struct.pack("<9H", 0, 1, 2, 2, 1, 0, 1, 2, 0))
        w.u32(SURFS + 12, 8)
        w.write(SURFS + 0x2A, struct.pack("<HI", count, 3))
        w.write(SURFS + 0x38, bytes([lmap, probe, 9]))
        for i, xyz in enumerate(((5, 1, 0.23), (-3, -1, 0.04), (2, 6, -0.45))):
            normal = (0x1FF802AA, 0xEBA02813, 0x10034AAA)[i]
            w.write(STREAM + 8 + 36 * i, struct.pack("<3f12xI4xHH", *xyz, normal, i * 2345, 65535 - 12345 * i))
        w.u8(d + 0x4600, 0)
        w.write(d + 0x4610, bytes([5, 6, 7, 8, 9, 10]))
    return init


CASES.append({
    "name": "R_MarkFragments_BrushSurface", "builds": list(DPVS), "ret": "bool",
    "inputs": [{"builds": [b], "args": [d + 0x3000, d + 0x4610, CLIPPERS, CORE + 0x1C, SURFS, d + 0x4600],
                "setup": brush_setup(b, planes, tris, points, count, flags, lmap, probe)}
               for b, d in DPVS.items() for planes, tris, points in CAPACITIES
               for count, flags, lmap, probe in [(0, 0, 31, 0), (1, 0, 31, 0), (1, 1, 31, 0), (1, 2, 31, 0),
                                                 (3, 3, 4, 1), (3, 2, 31, 2), (3, 1, 4, 0)]],
})

XSURF = OBJECTS + 0x10000
RIGID = XSURF + 0x2000
COLLISION = RIGID + 0x100
COLL_NODES = RIGID + 0x200
LEAVES = RIGID + 0x300
MODEL = RIGID + 0x400
PLACEMENT = RIGID + 0x600
HANDLES = RIGID + 0x800


def model_setup(build, lists, tris, surfaces=1, collision=0, backwards=False, scale=1):
    def init(w):
        fragment_setup(build, 0, tris, 20)(w)
        info = DPVS[build] + 0x3000
        w.write(KEEP_XYZ[build], struct.pack("<4I", 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0))
        w.write(info, struct.pack("<3f", 1, 1, 0))
        w.write(info + 0x24, struct.pack("<3f", 0, 0, -1 if backwards else 1))
        w.write(info + 0x48, struct.pack("<f", 5))
        w.u64(info + 0x50, MARK)
        w.u32(info + 0x140, 0)
        w.write(info + 0x158, struct.pack("<2H", 0, 1))
        w.u32(info + 0x198, 2)
        w.u64(info + 0x7D8, ALLOW[build])
        w.u64(info + 0x7E0, CONTEXT)
        w.u64(OBJECTS + 0x4E0, PLACEMENT)
        for i in range(2):
            addr = PLACEMENT + i * 0xD0
            w.write(addr + 4, struct.pack("<13f", i + 1, 2, 3, 0.8, -0.6, 0, 0.6, 0.8, 0, 0, 0, 1, scale))
            w.u64(addr + 0x38, MODEL)
            w.u8(addr + 0x64, 2)
            w.u8(addr + 0x66, 1)
        w.u8(MODEL + 10, surfaces)
        w.u64(MODEL + 0x40, XSURF)
        w.u64(MODEL + 0x48, HANDLES)
        w.write(MODEL + 0x54, struct.pack("<HH", surfaces, 1))
        for s in range(1 + surfaces):
            surf = XSURF + 0x70 * s
            w.u64(HANDLES + s * 8, MARK + (4 if s in (0, 1, 64, 65) else 1) * 256)
            w.u8(surf + 1, lists)
            w.u64(surf + 0x10, WORLD_INDICES)
            w.u64(surf + 0x30, STREAM)
            w.u64(surf + 0x40, RIGID)
        # One AABB node containing a single leaf, shared by the vertex lists.
        for i in range(lists):
            w.u64(RIGID + 16 * i + 8, COLLISION)
        w.write(COLLISION, struct.pack("<6fI4xQI4xQ", 10, 10, 10, 1, 1, 1, 1, COLL_NODES, 1, LEAVES))
        w.write(COLL_NODES, struct.pack("<8H", collision, collision, collision, 30, 30, 30, 0, 0x8001))
        w.write(LEAVES, bytes(2))
        w.write(WORLD_INDICES, struct.pack("<3H", 0, 1, 2))
        for i, xyz in enumerate(((5, 1, 0.23), (-3, -1, 0.04), (2, 6, -0.45))):
            normal = (0x1FF802AA, 0xEBA02813, 0x10034AAA)[i]
            w.write(STREAM + 32 * i, struct.pack("<3f12xI4x", *xyz, normal))
    return init


CASES += [
    {"name": "R_MarkFragments_XModelSurface_Basic", "builds": list(DPVS), "ret": "bool",
     "inputs": [{"builds": [b], "args": [d + 0x3000, XSURF, AXIS, VIEW, ("f", scale), CONTEXT],
                 "setup": model_setup(b, lists, tris, collision=node, backwards=back)}
                for b, d in DPVS.items() for lists, tris in [(0, 2), (1, 2), (1, 3), (2, 3), (2, 6)]
                for node, back, scale in [(0, False, 1.5), (0, False, 0.75), (0, True, 1.5), (24, False, 1.5)]]},
    {"name": "R_MarkFragments_StaticModels", "builds": list(DPVS), "ret": "bool",
     "fakes": {"R_AllowMarks": lambda mu: 0}, "observe": {"R_AllowMarks": "qiqiqqq"},
     "inputs": [{"builds": [b], "args": [d + 0x3000], "setup": model_setup(b, lists, tris, surfaces, node, back, 1.5)}
                for b, d in DPVS.items() for lists, tris in [(0, 2), (1, 2), (1, 3), (2, 8)]
                for surfaces, node, back in [(0, 0, False), (3, 0, False), (3, 0, True), (3, 24, False), (65, 0, False)]]},
]

CL_GLASSES = {"t6mp_msstore": 0x1425A31B0, "t6zm_msstore": 0x1425A1230, "t6sp_msstore": 0x1421EC940}
BRUSH = OBJECTS + 0x14000
POSE = BRUSH + 0x100
GLASSES = BRUSH + 0x200
PANES = BRUSH + 0x800


def mark_angles(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<9f", 0.8, -0.6, 0, 0.6, 0.8, 0, 0, 0, 1))


def moving_brush_setup(build, count, tris, planes, allowed):
    def init(w):
        brush_setup(build, 0, tris, 18, 1, 0, 31, 0)(w)
        info = DPVS[build] + 0x3000
        w.write(info, struct.pack("<3f", 1.5, 0.5, 2.0))
        w.write(info + 0x24, struct.pack("<6f", 0, 0, 1, 1, 0, 0))
        w.u64(info + 0x50, MARK)
        w.write(info + 0x78, struct.pack("<6f", -6, -6, -6, 6, 6, 6))
        w.write(info + 0x90, struct.pack("<8f", 1, 0, 0, 0, 0, 0, -1, 6))
        w.u32(info + 0x140, planes)
        w.u32(info + 0x7CC, 0)
        w.u32(info + 0x7D0, 0)
        w.u64(info + 0x7D8, ALLOW[build])
        w.u64(info + 0x7E0, CONTEXT)
        w.u64(OBJECTS + 0x320, BRUSH)
        w.write(BRUSH + 0x38, struct.pack("<II", 1, 0))
        w.u64(SURFS + 0x30, MARK + (4 if allowed else 1) * 256)
        w.u64(CL_GLASSES[build], GLASSES if count >= 0 else 0)
        w.u64(GLASSES, GLASSES + 32)
        w.u32(GLASSES + 8, max(count, 0))
        w.u32(info + 0x7A8, max(count, 0))
        for i in range(count):
            origin = (i * 0.1, 1.25, 2.5)
            w.write(info + 0x4A8 + 24 * i, struct.pack("<QQH", BRUSH, POSE, i + 5))
            w.write(POSE + 0x40, struct.pack("<3f", *origin))
            glass = PANES + i * 256
            w.u64(GLASSES + 32 + 40 * i, glass)
            w.u32(GLASSES + 40 + 40 * i, 2 if i == 1 else 0)
            w.write(glass + 0x18, struct.pack("<II3f", i + 7, 0, *origin))
            w.write(glass + 0x38, struct.pack("<6f", 7 if i == 2 else -2, -2, -2, 10, 2, 2))
    return init


for kind in ("EntBrushes", "Glass"):
    CASES.append({
        "name": "R_MarkFragments_" + kind, "builds": list(DPVS), "ret": "bool",
        "fakes": {"AnglesToAxis": mark_angles, "R_AllowMarks": lambda mu: 0},
        "observe": {"AnglesToAxis": "qx", "R_AllowMarks": "qiqiqxx" if kind == "EntBrushes" else "qiqiqqq"},
        "inputs": [{"builds": [b], "args": [d + 0x3000], "setup": moving_brush_setup(b, count, tris, planes, allowed)}
                   for b, d in DPVS.items() for count in (-1, 0, 1, 4, 11)
                   for tris, planes, allowed in [(2, 0, True), (8, 0, True), (8, 1, True), (8, 2, True), (8, 0, False)]],
    })

BONES = OBJECTS + 0x16000
BASE = BONES + 0x200
HIDE = BONES + 0x400


def animated_setup(build, angle, planes, tris, hidden=0, flagged=False):
    def init(w):
        model_setup(build, 2, tris)(w)
        info = DPVS[build] + 0x3000
        w.write(info + 0x30, struct.pack("<3f", 0.23, -0.45, 1.3))
        w.write(info + 0x90, struct.pack("<8f", 1, 0, 0, 0, 0, 1, 0, 1))
        w.u32(info + 0x140, planes)
        w.u32(info + 0x7CC, 0)
        w.u32(info + 0x7D0, 0)
        w.u64(MODEL + 0x38, BASE)
        w.u8(MODEL + 8, 2)
        w.u8(XSURF + 0x70 + 2, 0x80 if flagged else 0)
        w.u32(HIDE, 1 if hidden & 1 else 0)
        w.u32(HIDE + 4, 0x80000000 if hidden & 2 else 0)
        w.write(RIGID + 16, struct.pack("<H", 64))
        for i in range(2):
            w.write(BASE + 32 * i, struct.pack("<8f", 0, 0, 0, 1, 1.1 * i, 0.2, 0.1, 2))
            w.write(BONES + 32 * i, struct.pack("<8f", 0, 0, angle, 0.8 if angle else 1, 1, 1.2, i, 2))
    return init


CASES += [
    {"name": "R_MarkFragments_AnimatedXModel_VertList", "builds": list(DPVS), "ret": "bool",
     "inputs": [{"builds": [b], "args": [d + 0x3000, i, BONES + 32 * i, BASE + 32 * i, CONTEXT, XSURF],
                 "setup": animated_setup(b, angle, planes, tris)}
                for b, d in DPVS.items() for i in (0, 1) for angle in (0, 0.6, -0.6)
                for planes, tris in [(0, 0), (0, 10), (1, 10), (2, 10)]]},
    {"name": "R_MarkFragments_AnimatedXModel", "builds": list(DPVS), "ret": "bool",
     "fakes": {"R_AllowMarks": lambda mu: 0}, "observe": {"R_AllowMarks": "qiqiqqq"},
     "inputs": [{"builds": [b], "args": [d + 0x3000, MODEL, HIDE, 31, BONES, 2, CONTEXT],
                 "setup": animated_setup(b, angle, planes, tris, hidden, flagged)}
                for b, d in DPVS.items() for hidden in (0, 1, 2, 3) for flagged in (False, True)
                for angle, planes, tris in [(0, 0, 0), (0, 0, 10), (0.6, 1, 10), (-0.6, 2, 10)]]},
]
