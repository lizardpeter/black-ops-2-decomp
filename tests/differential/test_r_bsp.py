"""gfx_d3d/r_bsp.cpp: R_SetWorldPtr_FastFile (Store MP and ZM).

DB_FindXAssetHeader is faked: it returns a GfxWorld in scratch memory and is observed with its arguments. The inputs
cover no add-on (g_addonMapEnts null), an add-on without brush models, and add-ons with them for several model counts
of the world, none included. The world and the add-on's models are in the harness's OBJECTS, whose writes are compared like rgp's.
"""
import random
import struct

import symbols
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
WORLD = OBJECTS
ADDON = OBJECTS + 0x1000
WORLD_MODELS = OBJECTS + 0x2000
ADDON_MODELS = OBJECTS + 0x4000
NAME = OBJECTS + 0x1800
MODEL_COUNT, MODELS = 0x318, 0x320  # GfxWorld
MODEL_SIZE = 0x40                   # sizeof(GfxBrushModel)
MAX_MODELS = 40
STATE = {}


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def setup(build, addon, world_models, addon_models):
    def run(w):
        r = random.Random(world_models * 100 + addon_models)
        w.write(NAME, b"maps/mp/mp_test.d3dbsp\0")
        w.write(WORLD + MODEL_COUNT, struct.pack("<i", world_models))
        w.write(WORLD + MODELS, struct.pack("<Q", WORLD_MODELS))
        w.write(WORLD_MODELS, r.randbytes(MODEL_SIZE * MAX_MODELS))
        w.write(ADDON_MODELS, r.randbytes(MODEL_SIZE * MAX_MODELS))
        w.write(ADDON + 0x50, struct.pack("<I", addon_models))
        w.write(ADDON + 0x60, struct.pack("<Q", ADDON_MODELS))
        w.write(va(build, "?g_addonMapEnts@@3PEAUAddonMapEnts@@EA"), struct.pack("<Q", ADDON if addon else 0))
    return run


def params():
    out = [(False, 5, 9), (True, 5, 0), (True, 0, 3), (True, 1, 1), (True, 1, 2)]
    r = random.Random(276)
    for _ in range(30):
        n = r.randrange(0, MAX_MODELS)
        out.append((True, n, r.randrange(max(n, 1), MAX_MODELS + 1)))
    return out


def find_world(mu):
    return WORLD


def inputs(build):
    return [{"args": [NAME], "setup": setup(build, *p)} for p in params()]


CASES = [{"name": "R_SetWorldPtr_FastFile", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": {"DB_FindXAssetHeader": find_world}, "observe": {"DB_FindXAssetHeader": "isbi"},
                           "inputs": inputs(b)} for b in BUILDS}}]
