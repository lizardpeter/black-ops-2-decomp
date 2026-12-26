"""Scene effect overrides and sky shader constants in the Store renderer."""
import struct

from harness import OBJECTS
from test_r_portals import DPVS, WORLD
from test_r_state import _sinf_imp

VIEW = OBJECTS
PARMS = VIEW + 0x2000
DVARS = VIEW + 0x4000
# A, B, C, transition, revive debug and seven overrides, poison debug,
# pulse, minimum and maximum blur.
POINTERS = {
    "t6mp_msstore": (0x1427E6D60, 0x1427E6D50, 0x1427E6DF0, 0x1427E6C58,
                     0x1427E6E10, 0x1427E6C70, 0x1427E6C00, 0x1427E6DC8, 0x1427E6DD0, 0x1427E6BF8, 0x1427E6DB8, 0x1427E6CF0,
                     0x1427E7240, 0x1427E6D20, 0x1427E6C50, 0x1427E6DE8),
    "t6zm_msstore": (0x1427E4DE0, 0x1427E4DD0, 0x1427E4E70, 0x1427E4CD8,
                     0x1427E4E90, 0x1427E4CF0, 0x1427E4C80, 0x1427E4E48, 0x1427E4E50, 0x1427E4C78, 0x1427E4E38, 0x1427E4D70,
                     0x1427E52C0, 0x1427E4DA0, 0x1427E4CD0, 0x1427E4E68),
    "t6sp_msstore": (0x1423699E0, 0x142369998, 0x142369A38, 0x142369908,
                     0x142369A50, 0x142369918, 0x142369880, 0x142369A20, 0x142369A28, 0x142369888, 0x142369A08, 0x142369930,
                     0x1423698E0, 0x1423699A8, 0x142369900, 0x142369A30),
}


def effect_init(build, debug, missing=False, pulse=1.2, amount=0.5, time=2.3, integer=False):
    def init(w):
        post = DPVS[build] + 0x3000
        w.write(post, b"\xBD" * 0xF30)
        w.u64(VIEW + 0x780, post)
        w.write(VIEW + 0x184, struct.pack("<f", time))
        w.write(PARMS + 0x25C, bytes(range(56)))
        w.write(PARMS + 0xE20, struct.pack("<2f", 0.75, amount))
        for i, ptr in enumerate(POINTERS[build]):
            addr = DVARS + i * 0x100
            if debug is None or (missing and i not in (4, 12)):
                w.u64(ptr, 0)
                continue
            w.u64(ptr, addr)
            if i in (4, 12):
                w.u32(addr + 0x18, 1)
                w.u8(addr + 0x20, debug)
            elif i in (7, 8, 9):
                w.u32(addr + 0x18, 4)
                w.write(addr + 0x20, struct.pack("<3f", i, 0.25 * i, -i))
            elif i < 2 or integer:
                w.u32(addr + 0x18, 6)
                w.u32(addr + 0x20, i + 1)
            else:
                w.u32(addr + 0x18, 2)
                w.write(addr + 0x20, struct.pack("<f", pulse if i == 13 else i * 0.15))
    return init


CASES = [
    {"name": "R_SetSkyConstants", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x3000], "setup": effect_init(b, debug, integer=integer)}
                for b, d in DPVS.items() for debug in (None, False) for integer in (False, True)]},
    {"name": "R_SetReviveFx", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [VIEW, PARMS], "setup": effect_init(b, debug, missing, integer=integer)}
                for b in DPVS for debug in (None, False, True) for missing in (False, True) for integer in (False, True)]},
    {"name": "R_SetPoisonFx", "builds": list(DPVS), "ret": "void",
     "imports": {"api-ms-win-crt-math-l1-1-0.dll!sinf": (_sinf_imp, 0)},
     "inputs": [{"builds": [b], "args": [VIEW, PARMS],
                 "setup": effect_init(b, debug, pulse=pulse, amount=amount, time=time)}
                for b in DPVS for debug in (None, False, True) for pulse in (0.9, 1, 1.25, 2, 3)
                for amount, time in [(0, 0), (-0.2, 0.5), (0.35, 1.1), (0.8, 2.5)]]},
]


def exposure_setup(build, x, count, feather):
    def init(w):
        world = OBJECTS
        volumes = OBJECTS + 0x2000
        planes = OBJECTS + 0x3000
        state = DPVS[build] + 0x3000
        refdef = state - 0x16E18
        w.write(state, b"\xBE" * 0x180)
        w.write(refdef + 0x34, struct.pack("<3f", x, 0.25, -0.125))
        w.write(state + 0x200, struct.pack("<f", feather))
        w.u64(WORLD[build], world)
        w.write(world + 0xD8, struct.pack("<f", -1.75))
        w.u32(world + 0x160, count)
        w.u64(world + 0x168, volumes)
        w.u64(world + 0x178, planes)
        # First volume -5 <= x <= 0, second x <= 2, third x >= 4.
        for i, control in enumerate((0x101A2, 0x30005, 0x400B4)):
            w.write(volumes + 24 * i, struct.pack("<If", control, i + 0.25))
        for i, p in enumerate([(-1, 0, 0, -5), (1, 0.5, 1, 0), (1, 0, 0, -2), (-1, 0, 0, 4)]):
            w.write(planes + (i + 1) * 16, struct.pack("<4f", *p))
    return init


for name in ("R_CheckExposureVolumes", "R_InitModifierVolumes"):
    check = name == "R_CheckExposureVolumes"
    CASES.append({
        "name": name, "builds": list(DPVS), "ret": "int" if check else "void",
        "inputs": [{"builds": [b], "args": [refdef + 0x34, d + 0x3200] if check else [refdef],
                    "setup": exposure_setup(b, x, count, feather)}
                   for b, d in DPVS.items() for refdef in [d + 0x3000 - 0x16E18]
                   for count in (0, 1, 3) for x in (-6, -5, -0.2, 0, 0.1, 2, 3, 4, 10)
                   for feather in ((-8, 0) if check else (0,))],
    })


# Bloom toggle and nine vectors, film toggles and fourteen color vectors.
COLOR_DVARS = {
    "t6mp_msstore": (
        0x1427E7238, 0x1427E6B00, 0x1427E6BA8, 0x1427E6B28, 0x1427E6BB8,
        0x1427E6B78, 0x1427E6B38, 0x1427E6B50, 0x14266D4E8, 0x1427E6BA0,
        0x1427E6C80, 0x1427E6B48, 0x1427E6B40, 0x1427E6B90, 0x1427E6B10, 0x1427E6BC0,
        0x1427E6B30, 0x1427E6B20, 0x1427E6BE0, 0x1427E6B70, 0x14266D4F8,
        0x14266D4E0, 0x1427E6B68, 0x1427E6B18, 0x14266D4F0, 0x1427E6B60,
    ),
    "t6zm_msstore": (
        0x1427E52B8, 0x1427E4B80, 0x1427E4C28, 0x1427E4BA8, 0x1427E4C38,
        0x1427E4BF8, 0x1427E4BB8, 0x1427E4BD0, 0x14266B568, 0x1427E4C20,
        0x1427E4D00, 0x1427E4BC8, 0x1427E4BC0, 0x1427E4C10, 0x1427E4B90, 0x1427E4C40,
        0x1427E4BB0, 0x1427E4BA0, 0x1427E4C60, 0x1427E4BF0, 0x14266B578,
        0x14266B560, 0x1427E4BE8, 0x1427E4B98, 0x14266B570, 0x1427E4BE0,
    ),
    "t6sp_msstore": (
        0x1423698C0, 0x142369720, 0x1423697B8, 0x142369748, 0x1423697C0,
        0x142369790, 0x142369758, 0x142369770, 0x142369708, 0x1423697A8,
        0x1423698D8, 0x142369768, 0x142369760, 0x1423697A0, 0x142369730, 0x1423697C8,
        0x142369750, 0x142369740, 0x1423697D0, 0x142369788, 0x142369710,
        0x142369700, 0x142369780, 0x142369738, 0x142369718, 0x142369778,
    ),
}


def color_setup(build, tweak, x=0.25, mask=3, teleport=False, current=-1, frame=16, empty=False):
    def init(w):
        post = DPVS[build] + 0x3000
        view = post + 0x3000
        refdef = post + 0x2000 - 0x16E18
        world = OBJECTS
        volumes = OBJECTS + 0x1000
        planes = volumes + 0x100
        w.write(post, b"\xAD" * 0xE98)
        w.u64(view + 0x780, post)
        w.write(view + 0x100, struct.pack("<3f", x, 0.25, -0.125))
        w.write(PARMS + 0x90, bytes(range(208)) * 2)
        for i, ptr in enumerate(COLOR_DVARS[build]):
            dvar = DVARS + i * 0x100
            if tweak is None or (tweak == 2 and i not in (0, 10)):
                w.u64(ptr, 0)
                continue
            w.u64(ptr, dvar)
            if i in (0, 10, 11):
                w.u32(dvar + 0x18, 1)
                w.u8(dvar + 0x20, int(bool(tweak)))
            else:
                w.u32(dvar + 0x18, 5)
                w.write(dvar + 0x20, struct.pack("<4f", i, -i, i * 0.125, i * 0.33))
        w.u64(WORLD[build], world)
        w.u32(world + 0x1C0, 0 if mask is None else 2)
        w.u64(world + 0x1C8, volumes)
        w.u64(world + 0x1D8, planes)
        for i, control in enumerate((0x10101, 0x30002)):
            w.u32(volumes + 36 * i + 12, control)
            w.write(volumes + 36 * i + 28, struct.pack("<fI", 0.012 if i == 0 else 0, 0x3F - i))
        for i, p in enumerate([(-1, 0, 0, -5), (1, 0.5, 1, 0), (1, 0, 0, -2)]):
            w.write(planes + (i + 1) * 16, struct.pack("<4f", *p))
        w.u32(refdef + 0x68, frame)
        w.u32(refdef + 0x16E04, int(teleport))
        w.write(refdef + 0x16F08, struct.pack("<H3h", mask or 0, -4, current, 0))
        weights = [0.0] * 32 if empty else [0.5] + [0.01] * 29 + [0.1, 0.11]
        w.write(refdef + 0x16F14, struct.pack("<32f", *weights))
    return init


CASES.extend([
    {"name": "R_SetBloomInfo", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x6000, PARMS], "setup": color_setup(b, tweak)}
                for b, d in DPVS.items() for tweak in (None, 0, 1, 2)]},
    {"name": "R_SetFilmInfo", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [d + 0x6000, PARMS, d + 0x5000 - 0x16E18],
                 "setup": color_setup(b, tweak, x, mask, teleport, current, frame, empty)}
                for b, d in DPVS.items() for tweak in (None, 0, 1, 2)
                for x, mask, current in [(1, None, -1), (-2, 0, 0), (-2, 3, 1), (-2, 2, 0), (0, 1, 0),
                                         (1, 3, -1), (2, 3, 1), (3, 3, 0), (8, 1, 1)]
                for teleport, frame, empty in [(True, 1, False), (False, 0, True), (False, 16, False)]]},
])


# sm_sunShadowScale and the unscaled shadow map dimension.
SHADOW = {
    "t6mp_msstore": (0x1427E6D90, 0x14282E540),
    "t6zm_msstore": (0x1427E4E10, 0x14282C5C0),
    "t6sp_msstore": (0x1423699F0, 0x1423BDCC0),
}


def shadow_setup(build, requested, resolution):
    def init(w):
        scale, size = SHADOW[build]
        w.write(size, struct.pack("<H", resolution))
        w.u64(scale, 0 if requested is None else DVARS)
        if requested is not None:
            w.u32(DVARS + 0x18, 2)
            w.write(DVARS + 0x20, struct.pack("<f", requested))
    return init


CASES.append({
    "name": "R_SetupSunShadowGlobals", "builds": list(SHADOW), "ret": "void",
    "inputs": [{"builds": [b], "args": [], "setup": shadow_setup(b, scale, size)}
               for b in SHADOW for size in (0, 1024, 2048, 4096, 65535)
               for scale in (None, 0.25, 0.333, 0.5, 0.51, 0.58, 0.6667, 0.73, 0.8, 0.95, 1.0)],
})


DRAW_METHOD = {"t6mp_msstore": 0x142C402F0, "t6zm_msstore": 0x142C3E370, "t6sp_msstore": 0x1427D0360}
BACKEND = 0x141000000


def draw_setup(build, base, emissive, extra):
    def init(w):
        lists = DPVS[build] + 0x3000
        w.write(lists, b"\xAB" * (23 * 56))
        w.u64(VIEW + 0x7A0, lists)
        w.u8(VIEW + 0x980, extra)
        w.write(PARMS + 0x100, struct.pack("<4f", 0.25, -5, 18, 1))
        w.write(DVARS, struct.pack("<23i", *range(23)))
        w.write(DRAW_METHOD[build] + 4, bytes([base, emissive]))
    return init


def merge_setup(build, source, dest, used):
    def init(w):
        lists = DPVS[build] + 0x3000
        w.u64(VIEW + 0x7A0, lists)
        w.u32(BACKEND + 0x4A6D9C, used)
        for index, keys, addr in ((2, source, PARMS), (5, dest, DVARS)):
            w.u64(lists + 56 * index, addr)
            w.u32(lists + 56 * index + 8, len(keys))
            for i, key in enumerate(keys):
                w.u64(addr + i * 8, (key << 58) | (i * 3 + index))
    return init


CASES.extend([
    {"name": "R_SetupDrawSurfListInfos", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [DVARS, count, VIEW, PARMS],
                 "setup": draw_setup(b, base, emissive, extra)}
                for b in DPVS for count in (-1, 0, 4, 23)
                for base, emissive in [(4, 3), (8, 2), (255, 0)] for extra in (0, 1)]},
    {"name": "R_SplitAndMergeDrawLists", "builds": list(DPVS), "ret": "void",
     "inputs": [{"builds": [b], "args": [VIEW, 2, 56, 5, BACKEND],
                 "setup": merge_setup(b, src, dst, used)}
                for b in DPVS for src in [(), (0, 55), (56,), (0, 55, 56, 57, 63), (58, 59, 60, 62, 63)]
                for dst in [(), (5,), (56, 59, 63)] for used in (0, 32763, 32766, 32768)]},
])


LIGHT_CACHE = {
    "t6mp_msstore": (0x14266D500, 0x1427E7320),
    "t6zm_msstore": (0x14266B580, 0x1427E53A0),
    "t6sp_msstore": (0x1421F0000, 0x1423772F8),
}


def light_cache_setup(build, index, invalid):
    def init(w):
        scene, front_end = LIGHT_CACHE[build]
        w.u64(front_end, BACKEND)
        w.u32(BACKEND + 0x4BEA50, index)
        w.write(scene + 0xDE200, bytes((i * 17 + index) % 256 for i in range(255)))
        w.write(scene + 0xDE300, b"\xAB" * (4 * 255))
        w.u8(scene + 0xDE6FC, invalid)
    return init


CASES.append({
    "name": "R_UpdateCachedLightUsage", "builds": list(LIGHT_CACHE), "ret": "void",
    "inputs": [{"builds": [b], "args": [], "setup": light_cache_setup(b, index, invalid)}
               for b in LIGHT_CACHE for index in range(4) for invalid in (0, 1)],
})
