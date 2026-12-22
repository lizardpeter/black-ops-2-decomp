"""The asset release handlers that hold the renderer's objects (Store MP and ZM): XModelReleaseResources
(xanim/xmodel.cpp) releases each surface's vertex and index buffers, Material_ReleaseMaterialResources
(gfx_d3d/r_material.cpp) each state-bits entry's three state objects. DB_RemoveGfxWorld releases
nothing (B0186): it only refuses while a world is set and clears a byte of rgp. The objects are com.py's, so each release is
compared by object and order, and the cleared pointers by the writes.
"""
import random
import struct

import symbols
from com import ComModel
from harness import OBJECTS

STATE = {}
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
SIGS = {("IUnknown", 2 * 8): ""}
MODEL, SURFS = OBJECTS + 0x100, OBJECTS + 0x1000      # XModel; its surfaces (0x70 each)
MATERIAL, BITS = OBJECTS + 0x400, OBJECTS + 0x8000    # Material; its state bits (0x20 each)
DVAR, TEXT = OBJECTS + 0x600, OBJECTS + 0x700


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def model_setup(build, surfs):
    def run(w):
        model = ComModel(SIGS)
        model.install(w.m)
        w.write(MODEL, bytes(0x60))
        w.write(MODEL + 0xA, bytes([len(surfs)]))
        w.write(MODEL + 0x40, struct.pack("<Q", SURFS))
        for i, (vb, ib) in enumerate(surfs):
            surf = SURFS + 0x70 * i
            w.write(surf, bytes([0xA5]) * 0x70)
            w.write(surf + 0x38, struct.pack("<Q", model.new("IUnknown") if vb else 0))
            w.write(surf + 0x48, struct.pack("<Q", model.new("IUnknown") if ib else 0))
        w.write(va(build, "alwaysfails"), struct.pack("<i", 0))
    return run


def material_setup(build, count, dvar):
    def run(w):
        model = ComModel(SIGS)
        model.install(w.m)
        w.write(MATERIAL, bytes(0x80))
        w.write(MATERIAL + 0x56, bytes([count]))
        w.write(MATERIAL + 0x78, struct.pack("<Q", BITS))
        for i in range(count):
            w.write(BITS + 0x20 * i, struct.pack("<IIQQQ", i, ~i & 0xFFFFFFFF, model.new("IUnknown"),
                                                 model.new("IUnknown"), model.new("IUnknown")))
        dvar_va = va(build, "store_r_loadForRenderer")
        if dvar is None:
            w.u64(dvar_va, 0)
            return
        w.u64(dvar_va, DVAR)
        kind, value = dvar
        w.write(DVAR + 0x18, struct.pack("<i", kind))
        if kind == 1:
            w.write(DVAR + 0x20, bytes([value]) + bytes(7))
        else:
            w.write(TEXT, value.encode() + b"\0")
            w.u64(DVAR + 0x20, TEXT)
    return run


def model_inputs(build, seed=0x210F70):
    r = random.Random(seed)
    out = [{"args": [MODEL], "setup": model_setup(build, [])}]
    for _ in range(60):
        surfs = [(r.randrange(2), r.randrange(2)) for _ in range(r.choice([1, 2, 5, 16]))]
        out.append({"args": [MODEL], "setup": model_setup(build, surfs)})
    return out


def material_inputs(build, seed=0x211020):
    r = random.Random(seed)
    out = []
    for dvar in [None, (1, 1), (1, 0), (8, "1"), (8, "0"), (8, "")]:
        for count in [0, 1, 3, 9]:
            out.append({"args": [MATERIAL], "setup": material_setup(build, count, dvar)})
    for _ in range(20):
        out.append({"args": [MATERIAL], "setup": material_setup(build, r.randrange(1, 40), (1, 1))})
    return out


def world_setup(build, in_use):
    def run(w):
        STATE["m"] = w.m
        rgp = va(build, "rgp")
        w.write(rgp + 0x9C01, bytes([1]))
        w.u64(rgp + 0x9DF8, MODEL if in_use else 0)
    return run


def sys_error(mu):
    STATE["m"].end_call()  # it doesn't return
    return 0


CASES = [
    {"name": "DB_RemoveGfxWorld", "ret": "void", "builds": BUILDS, "fakes": {"Sys_Error": sys_error},
     "observe": {"Sys_Error": "s"},
     "by_build": {b: {"inputs": [{"args": [MODEL], "setup": world_setup(b, used)} for used in (False, True)]}
                  for b in BUILDS}},
    {"name": "XModelReleaseResources", "ret": "void", "builds": BUILDS,
     "by_build": {b: {"inputs": model_inputs(b)} for b in BUILDS}},
    {"name": "Material_ReleaseMaterialResources", "ret": "void", "builds": BUILDS,
     "by_build": {b: {"inputs": material_inputs(b)} for b in BUILDS}},
]
