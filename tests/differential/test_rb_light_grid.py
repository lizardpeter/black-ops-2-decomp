"""Store lighting patches, light-grid fallback and corner accumulation."""
import struct

from harness import OBJECTS, X
from test_r_portals import DPVS, KEEP_XYZ, WORLD
from test_r_worker_batch import FRONT_END

SHOW = {"t6mp_msstore": 0x1427E7148, "t6zm_msstore": 0x1427E51C8, "t6sp_msstore": 0x142369D48}
GRID = OBJECTS
POS = OBJECTS + 0x100
DVAR = OBJECTS + 0x200
VOLUMES = OBJECTS + 0x300
ENTRIES = OBJECTS + 0x400
CORNERS = OBJECTS + 0x500


def patch_setup(build, count):
    def init(w):
        # Put the patch and counter in image-backed storage so their writes
        # are compared even when the caller discards the returned pointer.
        d = DPVS[build]
        patch = d + 0x2000
        data = patch - 0x384 * count - 0x122C90
        w.u64(FRONT_END[build], data)
        w.u32(data + 0x4A6C90, count)
        w.write(patch, b"\xA5" * 0x384)
        w.write(d + 0x1000, b"\xCC" * 0x40)
    return init


def lookup(mu):
    default, = struct.unpack("<Q", mu.mem_read(mu.reg_read(X.UC_X86_REG_RSP) + 40, 8))
    mu.mem_write(default, bytes(mu.mem_read(CORNERS, 4)))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), bytes(mu.mem_read(CORNERS + 8, 32)))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R9), bytes(mu.mem_read(CORNERS + 40, 64)))
    return mu.mem_read(CORNERS + 4, 1)[0]


def sample_setup(build, default, primary, entries, sky, debug):
    def init(w):
        patch_setup(build, 2)(w)
        w.u32(GRID, 3)
        w.u32(GRID + 0x48, 10)
        w.u32(GRID + 0x68, 1)
        w.u64(GRID + 0x70, VOLUMES)
        w.write(VOLUMES, struct.pack("<9fHBB", -1, -2, -3, 1, 2, 3, 4, 5, 6, 7, 9, 132))
        w.write(POS, struct.pack("<3f", 1 if sky else 2, 0, 0))
        w.u64(SHOW[build], DVAR)
        w.u32(DVAR + 0x18, 1)
        w.u8(DVAR + 0x20, debug)
        w.u32(CORNERS, default)
        w.u8(CORNERS + 4, primary)
        for i, (color, light, visibility) in enumerate(entries):
            entry = ENTRIES + i * 4
            w.write(entry, struct.pack("<HBB", color, light, visibility))
            w.write(CORNERS + 8 + 4 * i, struct.pack("<f", 0.11 + 0.1 * i))
            w.u64(CORNERS + 40 + 8 * i, entry)
    return init


CASES = [
    {"name": "Store_AllocModelLightingPatch", "builds": list(DPVS), "ret": "uint64",
     "inputs": [{"builds": [b], "args": [], "setup": patch_setup(b, count)}
                for b in DPVS for count in (0, 1, 4095)]},
    {"name": "R_GetLightingAtPoint", "builds": list(DPVS), "ret": "uint",
     "fakes": {"R_LightGridLookup": lookup, "R_SetLightGridColorsFromIndex": lambda mu: None,
               "R_BlendAndSetLightGridColors": lambda mu: None},
     "observe": {"R_LightGridLookup": "qqxxx", "R_SetLightGridColorsFromIndex": "qiqhq",
                 "R_BlendAndSetLightGridColors": "qxxiqfhq"},
     "inputs": [{"builds": [b], "args": [GRID, POS, 37, d + 0x1000, d + 0x1010, 1, hero],
                 "setup": sample_setup(b, default, primary, entries, sky, debug)}
                for b, d in DPVS.items() for hero in (0, 1) for sky in (0, 1) for debug in (0, 1)
                for default, primary, entries in [(0, 0, []), (2, 0, []), (10, 255, []),
                                                  (0, 4, [(9, 4, 127)]),
                                                  (0, 255, [(7, 3, 9), (7, 255, 255)]),
                                                  (0, 4, [(1, 4, 121), (2, 8, 8), (1, 4, 11)])]]},
]

for kind in ("Black", "Debug"):
    CASES.append({
        "name": "R_Set" + kind + "LightGridColors", "builds": list(DPVS), "ret": "void",
        "inputs": [{"builds": [b], "args": [0x42, d + 0x1000 if vis else 0, d + 0x1010 if sh else 0],
                    "setup": patch_setup(b, count)}
                   for b, d in DPVS.items() for count in (0, 4095) for vis in (0, 1) for sh in (0, 1)],
    })


BASIS = {"t6mp_msstore": 0x142C641A0, "t6zm_msstore": 0x142C62220, "t6sp_msstore": 0x1427F4220}
PACKED = OBJECTS + 0x1000
INDICES = OBJECTS + 0x2000
WEIGHTS = INDICES + 0x100


def colors_setup(build, coefficients=True):
    def init(w):
        patch_setup(build, 2)(w)
        w.write(KEEP_XYZ[build], struct.pack("<4I", 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0))
        w.write(INDICES, struct.pack("<4H", 2, 0, 3, 1))
        w.write(WEIGHTS, struct.pack("<4f", 0.1, 0.125, 0.25, 0.525))
        w.u32(GRID + 0x48, 4)
        w.u64(GRID + 0x50, PACKED)
        w.u32(GRID + 0x58, 4 if coefficients else 0)
        w.u64(GRID + 0x60, PACKED)
        w.write(PACKED, bytes((i * 107 + i // 7) & 255 for i in range(0xA8 * 4)))
        w.write(DPVS[build] + 0x3000, b"\xA5" * 0x380)
        for i in range(56):
            w.write(BASIS[build] + 12 * i, struct.pack("<3f", (i - 28) / 29, (i % 5 - 2) / 3, (i % 9 - 4) / 6))
    return init


def sh_setup(scale):
    def init(w):
        w.write(PACKED, struct.pack("<27f", *(scale * (i - 7) for i in range(27))))
    return init


CASES.extend([
    {"name": "Store_PackLightGridSH", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [PACKED, d + 0x1000], "setup": sh_setup(scale)}
                for b, d in DPVS.items() for scale in [0, 1, 0.35, -0.05]]},
    {"name": "R_DecodeLightGridColorsWeighted", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [PACKED, d + 0x3000, ("f", weight)], "setup": colors_setup(b)}
                for b, d in DPVS.items() for weight in [0, 0.125, 0.27, 1, -1.5]]},
    {"name": "R_DecodeLightGridCoeffsWeighted", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [PACKED, d + 0x4000, d + 0x3000, ("f", weight)], "setup": colors_setup(b)}
                for b, d in DPVS.items() for weight in [0, 0.125, 0.27, 1, -1.5]]},
    {"name": "R_SetLightGridColorsFromIndex", "builds": list(DPVS), "ret": "void",
     "fakes": {"R_AddHeroOnlyLightsToGridColors": lambda mu: None},
     "observe": {"R_AddHeroOnlyLightsToGridColors": "xq"},
     "inputs": [{"builds": [b], "args": [GRID, index, pos, 13, d + 0x1000], "setup": colors_setup(b, coefficients)}
                for b, d in DPVS.items() for index, pos in [(0, 0), (2, POS)] for coefficients in (True, False)]},
    {"name": "R_BlendAndSetLightGridColors", "builds": list(DPVS), "ret": "void",
     "fakes": {"R_AddHeroOnlyLightsToGridColors": lambda mu: None},
     "observe": {"R_AddHeroOnlyLightsToGridColors": "xq"},
     "inputs": [{"builds": [b], "args": [GRID, INDICES, WEIGHTS, n, POS, ("f", scale), 15, d + 0x1000],
                 "setup": colors_setup(b, coefficients)}
                for b, d in DPVS.items() for n, scale in [(2, 4.5), (3, 2), (4, 1)] for coefficients in (True, False)]},
])


def row_setup(build, axis, tall, pos, world=False, grid=GRID):
    def init(w):
        starts = OBJECTS + 0x700
        raw = OBJECTS + 0x800
        w.write(grid + 4, struct.pack("<6H", 4095, 4095, 0, 4097, 4097, 4095))
        w.u32(grid + 0x14, axis)
        w.u32(grid + 0x18, 1 - axis)
        w.u64(grid + 0x20, starts)
        w.u64(grid + 0x30, raw)
        w.u64(grid + 0x40, ENTRIES)
        w.write(starts, struct.pack("<3H", 1, 9, 0xFFFF))
        for i in range(2):
            row = struct.pack("<4HI", 4095, 6, 1789 if tall else 2047, 300 if tall else 8, 16 * i)
            for cols, height, z in ((2, 3, 0), (2, 0, 0), (1, 2, 2), (1, 3, 1)):
                row += bytes([cols, height])
                if height:
                    row += struct.pack("<H" if tall else "<B", z + (258 if tall else 0))
            w.write(raw + 4 + i * 32, row)
        for i, light in enumerate((0, 255, 9, 8, 0, 10, 255, 6, 7, 8, 2, 0, 0, 0, 0, 0) * 2):
            w.write(ENTRIES + i * 4, struct.pack("<HBB", i, light, 255))
        row, col, z = pos
        if not world:
            row, col, z = row + 4095, col + 4095, z + 2047
        x, y = (col, row) if axis else (row, col)
        w.write(POS, struct.pack("<3f" if world else "<3I", x, y, z))
        w.write(DPVS[build] + 0x3000, b"\xCD" * 104)
    return init


CASES += [
    {"name": "R_GetLightGridSampleEntryQuad", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [GRID, POS, d + 0x3020, d + 0x3060],
                 "setup": row_setup(b, 0, tall, p)}
                for b, d in DPVS.items() for tall in (False, True)
                for p in [(-1, 0, 0), (2, 0, 0), (0, -2, 0), (0, -1, 0), (0, 0, -2), (0, 0, -1),
                          (0, 0, 0), (0, 1, 1), (0, 2, 2), (0, 3, 1), (0, 3, 5), (0, 4, 0), (0, 4, 2),
                          (1, 5, 3), (1, 6, 3), (1, 0, 8), (1, 0, -300)]]},
    {"name": "R_LightGridLookup", "builds": list(DPVS), "ret": "uchar",
     "inputs": [{"builds": [b], "args": [GRID, POS, d + 0x3000, d + 0x3020, d + 0x3060],
                 "setup": row_setup(b, axis, axis, p, True)}
                for b, d in DPVS.items() for axis in (0, 1)
                for p in [(0, 0, 0), (-32, -32, -64), (-31.99, -30.125, 0), (-16, -16, -32),
                          (-1.75, -3, 7), (-35, -25, -12.125), (-96, 0, 0), (-24, 81, 63),
                          (-1, 97.5, 81), (12, -32.5, 63), (-17, 9, -15), (-4, 10.5, 31.5)]]},
]


# Dvars in order of use by the hero lights and the optional color adjustment.
HERO = {
    "t6mp_msstore": (0x1427E6CB0, 0x1427E6F38, 0x1427E6F48, 0x1427E70F0),
    "t6zm_msstore": (0x1427E4D30, 0x1427E4FB8, 0x1427E4FC8, 0x1427E5170),
    "t6sp_msstore": (0x142369948, 0x142369BE0, 0x142369BD0, 0x142369D08),
}


def grid_powf(machine, mu):
    def operand(reg):
        return struct.unpack("<f", struct.pack("<I", mu.reg_read(reg) & 0xFFFFFFFF))[0]
    result = operand(X.UC_X86_REG_XMM0) ** operand(X.UC_X86_REG_XMM1)
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", result))[0])


GRID_MATH = {"api-ms-win-crt-math-l1-1-0.dll!powf": (grid_powf, 0)}


def hero_setup(build, enabled=True, tweaks=False, lights=3, pos=(0, 0, 0), numeric=2):
    def init(w):
        colors_setup(build)(w)
        for i, (slot, value) in enumerate(zip(HERO[build], (enabled, tweaks, 1.25, 0.75))):
            dvar = DVAR + i * 0x80
            kind = 1 if i < 2 else numeric
            w.u64(slot, dvar if kind else 0)
            w.u32(dvar + 0x18, kind)
            if kind == 2:
                w.write(dvar + 0x20, struct.pack("<f", value))
            else:
                w.u32(dvar + 0x20, int(value))
        dest = DPVS[build] + 0x3000
        w.write(dest, struct.pack("<224f", *[(i % 17) / 16 for i in range(224)]))
        w.write(dest + 0x400, struct.pack("<168f", *[(i % 5 - 2) / 7 for i in range(168)]))
        w.write(POS, struct.pack("<3f", *pos))
        w.write(PACKED, struct.pack("<3f", 2, 3.5, 1))
        world = OBJECTS + 0x4000
        tree = world + 0x1000
        data = tree + 0x100
        w.u64(WORLD[build], world)
        w.write(world + 0x5D0, struct.pack("<IIQQ", lights, max(lights - 1, 0), data, tree))
        w.write(tree, struct.pack("<6fii", -9, -9, -9, 9, 9, 9, -1, 1 if lights == 3 else -2))
        w.write(tree + 32, struct.pack("<6fii", -5, -5, -5, 5, 5, 5, -2, -3))
        for i, (kind, origin, radius, outer) in enumerate(((5, (3, 4, 1), 9, 1), (3, (3, 4, 0), 6, 0.5),
                                                          (2, (0, 3, 0), 12, 0))):
            w.write(data + i * 56, struct.pack("<B3x12fi", kind, 0.7, i + 1, 0.125, 0, 1, 0, *origin,
                                               radius, outer, 0.95, 1))
    return init


CASES += [
    {"name": "GatherIncidentEnergyInSpaceForLightFromDir", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [PACKED, POS, d + 0x3400], "setup": hero_setup(b, pos=p)}
                for b, d in DPVS.items() for p in [(0, 0, 0), (-0.5, 0.1, 0.85), (1, 0, 0)]]},
    {"name": "AddLightGridLightingForDir", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x3400, d + 0x3000], "setup": hero_setup(b)}
                for b, d in DPVS.items()]},
    {"name": "R_AdjustLightColorSamples", "imports": GRID_MATH, "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x3000], "setup": hero_setup(b, numeric=kind)}
                for b, d in DPVS.items() for kind in (0, 2, 6)]},
    {"name": "R_AddHeroOnlyLightsToGridColors", "imports": GRID_MATH, "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x3000, POS if p else 0],
                 "setup": hero_setup(b, enabled, tweaks, lights, p or (0, 0, 0))}
                for b, d in DPVS.items() for enabled, tweaks, lights, p in [
                    (False, False, 3, (0, 0, 0)), (True, True, 0, None), (True, False, 0, (0, 0, 0)),
                    (True, True, 0, (0, 0, 0)), (True, False, 1, (0, 0, 0)), (True, False, 1, (3, 4, 1)),
                    (True, False, 1, (90, 0, 0)), (True, False, 2, (3, 2, 0)), (True, False, 3, (0, 0, 0)),
                    (True, False, 3, (2, 4, 1)), (True, False, 3, (-5, -5, -5)), (True, True, 3, (1, 2, 3)),
                    (True, False, 3, (9, 4, 1)), (True, False, 3, (9.125, 4, 1))]]},
]


PRIMARY = {"t6mp_msstore": 0x141EF88D8, "t6zm_msstore": 0x141EF6958, "t6sp_msstore": 0x141C14EE0}


def average_setup(build, coeffs, light, position, debug=False, sky=False):
    def init(w):
        colors_setup(build, coeffs)(w)
        world = OBJECTS + 0x8000
        row_setup(build, 0, False, position, True, world + 0x2A0)(w)
        # The grid is embedded in the world. The direct lookup and extrapolation
        # tests also use GRID, so point the world fields at the same sample data.
        w.u64(WORLD[build], world)
        w.write(world + 0xA8, struct.pack("<4f", 0.5, 0.25, 0.75, 3))
        w.u32(GRID, 1)
        w.u32(GRID + 0x68, int(sky))
        w.u64(GRID + 0x70, VOLUMES)
        w.write(VOLUMES, struct.pack("<9fHBB", -200, -200, -200, 200, 200, 200, 0, 0, 0, 3, 2, 132))
        w.u64(SHOW[build], DVAR)
        w.u32(DVAR + 0x18, 1)
        w.u8(DVAR + 0x20, debug)
        for i in range(32):
            index = light if light is not None else (0, 1, 2, 3, 255)[i % 5]
            w.write(ENTRIES + i * 4, struct.pack("<HBB", i % 3, index, 3 + 7 * i))
        w.u32(world + 0x2A0, 1)
        w.u32(world + 0x2E8, 4)
        w.u64(world + 0x2F0, PACKED)
        w.u32(world + 0x2F8, 4 if coeffs else 0)
        w.u64(world + 0x300, PACKED)
        w.u32(world + 0x308, int(sky))
        w.u64(world + 0x310, VOLUMES)
        lights = OBJECTS + 0x9000
        w.u64(PRIMARY[build], lights)
        for i in (2, 3):
            addr = lights + 0xC8 * i
            w.u8(addr, 2 if i == 2 else 5)
            w.write(addr + 0x14, struct.pack("<9f", 0, 1, 0, -16, -8, 0, 128, 0.4, 0.9))
            w.write(addr + 0x50, struct.pack("<4f", 0.8, 0.1, 0.2, 13))
    return init


CASES += [
    {"name": "R_ExtrapolateAverageLightingAtPoint", "builds": list(DPVS), "ret": "uchar",
     "inputs": [{"builds": [b], "args": [GRID, POS, default, d + 0x4000],
                 "setup": average_setup(b, coeffs, 0, (0, 0, 0), debug, sky)}
                for b, d in DPVS.items() for coeffs in (False, True) for default, debug, sky in [
                    (0, True, True), (0, True, False), (0, False, False), (1, True, False), (4, False, False)]]},
    {"name": "R_GetAverageLightingAtPoint", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [POS, ("f", 0.7), d + 0x4000],
                 "setup": average_setup(b, coeffs, light, pos, False, sky)}
                for b, d in DPVS.items() for coeffs in (False, True) for light, pos, sky in [
                    (0, (0, 0, 0), False), (1, (-3, -4, 7), False), (255, (-16, -16, -32), False),
                    (None, (-19, -7, -18.25), False), (None, (-35, -37, 13.5), False),
                    (2, (-16, -16, 0), False), (2, (-24, -16, 0), False), (2, (-12, -1, 9), False),
                    (2, (-16, -8, 0), False), (3, (-16, -8, -60), False), (3, (96, 9, 0), False),
                    (3, (-100, -120, 0), True)]]},
]
