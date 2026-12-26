"""Store renderer portal queue, clipping and hull point projection."""
import struct

from harness import OBJECTS, TLS_BLOCK, X

DPVS = {"t6mp_msstore": 0x14265FFC0, "t6zm_msstore": 0x14265E040, "t6sp_msstore": 0x142369E20}
VERTS = OBJECTS + 0x100
PLANES = OBJECTS + 0x1000
HULL = OBJECTS + 0x2000


def portal_setup(build, xs, distances=(), ancestor=False, facing=0, hull_count=None):
    def init(w):
        d = DPVS[build]
        # Use image storage to compare all heap copies, including padding,
        # the isQueued flags, both projected coordinates and the pool pointer.
        queue = d + 0x1000
        portal = d + 0x3000
        w.write(d, struct.pack("<4f", 1, 0, 0, 0.25))
        w.write(d + 0x48, struct.pack("<4f", 1, 0, 0, 1))
        w.u32(d + 0x7C, len(distances))
        w.u64(d + 0x80, queue)
        for i, distance in enumerate(distances):
            member = portal + 0x80 * (i + 1)
            w.u8(member, 1)
            w.write(queue + 0x10 * i, struct.pack("<QfI", member, distance, i + 23))
        w.u8(portal, 0)
        w.u8(portal + 1, ancestor)
        w.write(portal + 0x18, struct.pack("<4f", 0, 0, 0, facing))
        w.u64(portal + 0x38, VERTS)
        w.u8(portal + 0x40, len(xs))
        for i, x in enumerate(xs):
            w.write(VERTS + 12 * i, struct.pack("<3f", x, 2, -4))
        w.write(PLANES, struct.pack("<4fI4fI", 1, 0, 0, 0, 0, -1, 0, 0, 0, 0))
        if hull_count is not None:
            pool = d + 0x5000
            w.u64(d + 0x88, pool)
            w.u64(pool, pool + 0x200)
            w.u64(portal + 8, pool if hull_count >= 0 else 0)
            w.u8(portal + 3, hull_count)
            w.write(portal + 0x44, struct.pack("<6f", 3, -1, 4, -2, 0.5, 2))
    return init


def convex_hull(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<6f", 0, 1, 2, 3, 4, 5))
    return 3


CASES = [
    {"name": "R_EnqueuePortal", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x3000], "setup": portal_setup(b, xs, distances)}
                for b, d in DPVS.items() for distances in [(), (3,), (1, 4, 2, 6, 7, 9, 5)]
                for xs in [(2,), (3, 1), (1, 2, 5, 3), (2, 5, 8, 4, 1), (-5, -2, -3), (1, 9, 0, 1)]]},
    {"name": "R_NextQueuedPortal", "builds": list(DPVS), "ret": "uint64",
     "inputs": [{"builds": [b], "args": [], "setup": portal_setup(b, (), distances)}
                for b in DPVS for distances in [(1,), (2, 3), (1, 5, 4), (1, 3, 3, 7),
                                                (1, 3, 2, 6, 8, 5, 9), (1, 3, 2, 6, 8, 5, 4, 7)]]},
    {"name": "R_AddVertToPortalHullPoints", "builds": list(DPVS), "ret": "void",
     "fakes": {"Com_ConvexHull": convex_hull}, "observe": {"Com_ConvexHull": "qix"},
     "inputs": [{"builds": [b], "args": [d + 0x3000, VERTS], "setup": portal_setup(b, (1.5,), hull_count=n)}
                for b, d in DPVS.items() for n in (-1, 0, 3, 63, 64)]},
    {"name": "Store_ShouldSkipPortal", "builds": list(DPVS), "ret": "bool",
     "inputs": [{"builds": [b], "args": [d + 0x3000, PLANES, n],
                 "setup": portal_setup(b, xs, ancestor=ancestor, facing=facing)}
                for b, d in DPVS.items() for n in range(3) for ancestor, facing in [(0, 0.125), (0, 0.126), (1, 0)]
                for xs in [(), (-1, 1), (0,), (2, 3)]]},
]


def clip_setup(build, xs, plane):
    def init(w):
        w.u32(DPVS[build] + 0x3000, len(xs))
        w.write(PLANES, struct.pack("<4f", *plane))
        for i, x in enumerate(xs):
            w.write(VERTS + 12 * i, struct.pack("<3f", x, -i * 1.25, i + 0.5))
    return init


def graph_setup(build, far, ancestor, facing):
    def init(w):
        d = DPVS[build]
        w.u8(d + 0x28, far is not None)
        if far is not None:
            w.write(d + 0x14, struct.pack("<4f", -1, 0, 0, far))
        w.write(d + 0x48, struct.pack("<4f", 0, 0, 0, 1))
        w.write(PLANES, struct.pack("<4fI4fI4fI", 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, -1, 2, 0))
        w.write(VERTS, struct.pack("<12f", -2, -1, 0, 2, -1, 0, 2, 1, 0, -2, 1, 0))
        # 0 -> (1, 2, 3), 1 -> (2, 0), 2 -> 3. The cycle ends at the pre-seeded root.
        cells = d + 0x1000
        w.u64(d + 0x3000, cells)
        portal = d + 0x2000
        for i, links in enumerate([(1, 2, 3), (2, 0), (3,), ()]):
            cell = cells + 0x48 * i
            w.u32(cell + 0x28, len(links))
            w.u64(cell + 0x30, portal)
            for link in links:
                w.u8(portal + 1, link == ancestor)
                w.write(portal + 0x18, struct.pack("<4f", 0, 0, 1, int(link == facing)))
                w.u64(portal + 0x30, cells + 0x48 * link)
                w.u64(portal + 0x38, VERTS)
                w.u8(portal + 0x40, 4)
                portal += 0x78
    return init


def sphere_setup(w):
    w.write(VERTS, struct.pack("<3f", 1, 2, 3))
    w.write(PLANES, struct.pack("<4fI4fI4fI", 1, 0, 0, 0, 0, 0, -1, 0, 1, 0, 0, 0, -1, -1, 0))


CASES.extend([
    {"name": "R_ChopPortalWinding", "builds": list(DPVS), "ret": "uint64",
     "inputs": [{"builds": [b], "args": [VERTS, d + 0x3000, PLANES, d + 0x4000],
                 "setup": clip_setup(b, xs, p)}
                for b, d in DPVS.items() for p in [(1, 0, 0, 0), (1, 0.5, 0.25, -0.125)]
                for xs in [(), (-2,), (0, 0.001, 0.002), (1, 0, 3), (-1, 1, 0, -2), (1, -2, 3, -4),
                           (-0.001, 0, 0.001, 0.002, 0.003), (1,) * 126 + (-2, -1)]]},
    {"name": "R_GetFurtherCellList_r", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [d + 0x1000, PLANES, PLANES + 20, n, d + 0x4000, d + 0x3000, 1],
                 "setup": graph_setup(b, far, ancestor, facing)}
                for b, d in DPVS.items() for n in range(3) for far in [None, 1.5, -1]
                for ancestor, facing in [(-1, -1), (2, 1), (3, -1)]]},
    {"name": "Store_CullSphereDpvs", "builds": list(DPVS), "ret": "int",
     "inputs": [{"args": [VERTS, ("f", radius), PLANES, n], "setup": sphere_setup}
                for n in range(-1, 4) for radius in [0, 1, 1.001, 4, 4.125]]},
])


WORLD = {"t6mp_msstore": 0x1428383F8, "t6zm_msstore": 0x142836478, "t6sp_msstore": 0x1423811F8}


def cell_setup(build, cached_count, pending, visit=False):
    def init(w):
        d = DPVS[build]
        if visit:
            graph_setup(build, 1.75, -1, -1)(w)
            w.write(d + 0xAF48, bytes([0, 1, 0, 0]))
            w.write(d + 0xAE48, bytes(4))
        w.u64(WORLD[build], OBJECTS + 0x4000)
        w.u64(OBJECTS + 0x4218, d + 0x1000)
        w.u32(TLS_BLOCK + (0x70 if build == "t6sp_msstore" else 0x88), 0x123)
        w.u8(d + 0x29, cached_count >= 0)
        w.u32(d + 0xC4A4, max(0, cached_count))
        w.u32(d + 0xC4A8, 37)
        w.u32(d + 0x5000, pending)
    return init


CASES.extend([
    {"name": "R_AddCellSurfaces", "builds": list(DPVS), "ret": "void",
     "fakes": {"Store_UI_NotifyFlag": lambda mu: None}, "observe": {"Store_UI_NotifyFlag": "qx"},
     "inputs": [{"builds": [b], "args": [7, d + 0x94 + 20 * index, planes, frustum, d + 0x5000],
                 "setup": cell_setup(b, nc, pending)}
                for b, d in DPVS.items() for nc, pending in [(0, 0), (511, 0), (512, 0), (-1, 0), (-1, 5)]
                for index, planes, frustum in [(2, 3, 0), (41, 7, 0), (20, 8, 3)]]},
    {"name": "R_VisitAllFurtherCells", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x1000, PLANES, PLANES + 20, n, 1, d + 0x5000],
                 "setup": cell_setup(b, nc, 0, visit=True)}
                for b, d in DPVS.items() for n in (0, 2) for nc in [0, 511, 512]]},
])


KEEP_XYZ = {"t6mp_msstore": 0x143012E80, "t6zm_msstore": 0x143010F00, "t6sp_msstore": 0x1429C0DE0}


def occluder_setup(build, limits, axis):
    def init(w):
        d = DPVS[build]
        w.write(KEEP_XYZ[build], struct.pack("<4I", 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0))
        w.u32(d + 0xC4A0, len(limits))
        w.write(VERTS, struct.pack("<6f", -1, -2, -3, 1, 2, 3))
        for i, limit in enumerate(limits):
            # One separating plane, four permissive ones. The negative normal
            # and the mixed normal exercise different corners of the same box.
            planes = [(0, 0, 0, 10 + i)] * 5
            planes[i % 5] = (*axis, limit)
            for j, p in enumerate(planes):
                w.write(d + 0xB050 + 80 * i + 16 * j, struct.pack("<4f", *p))
    return init


for partial in (False, True):
    CASES.append({
        "name": "TestOccludersPartial" if partial else "TestOccluders", "builds": list(DPVS),
        "ret": "uint64" if partial else "bool",
        "inputs": [{"builds": [b], "args": [VERTS, d + 0xC4A0 if partial else len(limits), d + 0xB050],
                    "setup": occluder_setup(b, limits, axis)}
                   for b, d in DPVS.items() for axis in [(1, 0, 0), (0, -0.5, 0), (1, -2, 1)]
                   for limits in [(), (-12,), (-1,), (1,), (1.01,), (9,), (0, -12, 0, -13, 0), (-12, 9, -13)]],
    })


def walk_setup(build, dist, normal=3, queued=0, hidden=False, occluded=False):
    def init(w):
        cell_setup(build, 0, 0, visit=True)(w)
        d = DPVS[build]
        w.write(d, struct.pack("<4f", 1, 0, 0, 2))
        w.write(d + 0x94, struct.pack("<4fI", 0, 1, 0, 0.5, 1))
        w.u64(d + 0xAE40, d + 0x7200)
        w.u8(d + 0xAF48, hidden)
        w.u32(d + 0x7C, 0)
        w.u64(d + 0x80, d + 0x7000)
        w.u64(d + 0x88, d + 0x6000)
        w.u64(d + 0x6000, d + 0x6200)
        w.u64(d + 0x6200, 0)
        w.u32(d + 0xC4A0, int(occluded))
        if occluded:
            w.write(KEEP_XYZ[build], struct.pack("<4I", 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0))
            w.write(d + 0xB050, struct.pack("<4f", 0, 0, 1, 10) * 5)
        w.u32(d + 0x1028, 2)
        w.u32(d + 0x1070, 0)
        w.u32(d + 0x10B8, 0)
        w.u64(d + 0x2610, 0)
        axis = abs(normal) - 1
        vector = [0, 0, 0]
        vector[axis] = 1 if normal > 0 else -1
        for j, (x, y) in enumerate([(-2, -1), (-2, 1), (2, 1), (2, -1)]):
            point = [0, 0, 0]
            point[(axis + 1) % 3] = x
            point[(axis + 2) % 3] = y
            w.write(VERTS + j * 12, struct.pack("<3f", *point))
        for i in range(2):
            portal = d + 0x2000 + i * 0x78
            w.u8(portal, queued != 0)
            w.u8(portal + 2, 3 if i else 7)
            w.u64(portal + 0x10, d + 0x2600 if queued == 1 else 0)
            w.write(portal + 0x18, struct.pack("<4f", *vector, dist))
            w.write(portal + 0x44, struct.pack("<6f", 1, 2, 3, -4, 2, 0.5))
    return init


CASES.extend([
    {"name": "R_VisitPortalsForCellNoFrustum", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x1000, d + 0x2600, parent, d + 0x94, count, 4],
                 "setup": walk_setup(b, dist, queued=queued)}
                for b, d in DPVS.items() for parent in (0, PLANES) for count in (0, 1)
                for dist, queued in [(1, 0), (-1, 0), (-1, 1), (-1, 2)]]},
    {"name": "R_VisitPortalsForCell", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [d + 0x1000, d + 0x2600, PLANES, d + 0x94, limit, 1, 0, 4, clip, 0],
                 "setup": walk_setup(b, dist, axis, queued, hidden, occluded)}
                for b, d in DPVS.items() for clip, limit in [(0, 2), (1, 1), (1, 3)]
                for dist, axis, queued, hidden, occluded in
                [(0, axis, 0, False, False) for axis in (-3, -2, -1, 1, 2, 3)] +
                [(-0.125, 3, 0, False, False), (-2, 3, 1, True, False), (-2, 3, 2, False, True)]]},
])

VIEW_PROJ = OBJECTS + 0x12000
SIDE_PLANES = VIEW_PROJ + 0x100
PORTAL_VERTS = VIEW_PROJ + 0x200
IDENTITY = (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
PERSPECTIVE = (1, 0.2, 0, 0, -0.1, 0.5, 0, 0, 0, 0, 1, 1, 0.25, -0.5, 0, 0)


def projection_init(build, matrix, polygon=()):
    def init(w):
        d = DPVS[build]
        w.u64(d + 0x30, VIEW_PROJ)
        w.write(VIEW_PROJ, struct.pack("<16f", *matrix))
        w.write(d + 0x1000, b"\xAD" * 256)
        for i, p in enumerate([(1, 0, 0, 1), (-1, 0, 0, 1), (0.2, 0.3, -0.15, 1), (0, 0, 0, 0)]):
            w.write(SIDE_PLANES + i * 16, struct.pack("<4f", *p))
        for i, p in enumerate(polygon):
            w.write(PORTAL_VERTS + i * 12, struct.pack("<3f", *p))
    return init


SQUARE = [(-0.8, -0.8, 1), (0.8, -0.8, 1), (0.8, 0.8, 1), (-0.8, 0.8, 1)]
PROJECTION_CASES = [
    [], SQUARE, SQUARE[::-1], SQUARE[:3], SQUARE[:2], SQUARE * 32,
    [(0, 0, 1), (0.3, 0, 1), (0.3, 0.3, 1)], [(0, 0, 1), (0.2, 0, 1), (0, 0.2, 1)],
    [(0, 0, 1), (0.8, 0, 1), (0, 0.2, 1)],
    *[SQUARE[:3] + [(-0.8, 0.8, z)] for z in (0.124, 0.125, 0.126, -1, float("nan"))],
]
CASES += [
    {"name": "R_FrustumClipPlanes", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [VIEW_PROJ, SIDE_PLANES, n, d + 0x1000], "setup": projection_init(b, matrix)}
                for b, d in DPVS.items() for matrix in (IDENTITY, PERSPECTIVE) for n in (-1, 0, 1, 3, 4)]},
    {"name": "R_ProjectPortal", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [len(poly), PORTAL_VERTS, d + 0x1000, d + 0x1008, d + 0x1010],
                 "setup": projection_init(b, matrix, poly)}
                for b, d in DPVS.items() for matrix in (IDENTITY, PERSPECTIVE) for poly in PROJECTION_CASES]},
]

BEVEL_MINS = VIEW_PROJ + 0xA00
BEVEL_NORMALS = BEVEL_MINS + 0x40
SIDE_POLYS = [
    SQUARE, SQUARE[::-1], SQUARE[:3], SQUARE + SQUARE[:1],
    [(0, 1, 1), (2, -3, 3), (3, 1, 4), (2.25, 0.9, 2.5), (1, 0, 0.5)],
    [(-0.2, 0.4, -1), (0, 1, 0), (0.6, 1, 2), (0.75, 1, 3)],
    SQUARE * 2 + SQUARE[:2], SQUARE * 2 + SQUARE[:3], SQUARE * 32,
]


def side_setup(build, poly, directional, far=False):
    def init(w):
        d = DPVS[build]
        projection_init(build, PERSPECTIVE, poly)(w)
        w.u64(d + 0x38, VIEW_PROJ + 0x40)
        w.write(VIEW_PROJ + 0x40, struct.pack("<16f", *IDENTITY))
        w.write(d, struct.pack("<4f4B", 0.25, -0.4, 1, -0.3, 12, 4, 20, 19))
        w.write(d + 20, struct.pack("<4f4B", 0, 0, -1, 20, 0, 4, 8, 23))
        w.u8(d + 40, far)
        w.write(d + 0x48, struct.pack("<4fi", 0.3, -0.12, 0.6, 1, directional))
        w.write(BEVEL_MINS, struct.pack("<4f", -0.6, -0.8, 0.8, 0.9))
        w.write(BEVEL_NORMALS, struct.pack("<12f", 1, 0, 0, 0, 1, 0, 0, -1, 0, -1, 0, 0))
        w.write(d + 0x1000, b"\xCD" * 0x700)
    return init


CASES += [
    {"name": "R_GetSidePlaneNormals", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [PORTAL_VERTS, len(poly), d + 0x1000], "setup": side_setup(b, poly, direct)}
                for b, d in DPVS.items() for poly in [[], SQUARE[:1], *SIDE_POLYS] for direct in (0, 1)]},
    {"name": "R_AddBevelPlanes", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [d + 0x1000, count, BEVEL_NORMALS, BEVEL_MINS, BEVEL_MINS + 8, force],
                 "setup": side_setup(b, (), direct)}
                for b, d in DPVS.items() for count in range(5) for direct in (0, 1) for force in (0, 1)]},
    {"name": "R_PortalClipPlanes", "builds": list(DPVS), "ret": "int",
     "inputs": [{"builds": [b], "args": [d + 0x1000, len(poly), PORTAL_VERTS, d + 0x1400],
                 "setup": side_setup(b, poly, direct, far)}
                for b, d in DPVS.items() for poly in SIDE_POLYS for direct in (0, 1) for far in (False, True)]},
]
