"""gfx_d3d/r_rendercmds.cpp: R_UpdateFrontEndDvarOptions (Store MP 14071D4D0), and WebM/WebM_stream.cpp:
WebMRTEnc_DisableAsync (Store MP 14048FD20). ZM's are the same code (tools/match/twins.py).

The first acts on each renderer dvar that changed: every dvar here is set up modified or not, of each type it can
have, or missing; the calls it makes are observed, and the shadow maps' old views are com.py objects, so their releases
are compared. The second is asked with the encoder off, only enabled (it sets webm_encStreamEnabled), streaming and
stopped; Sleep stands for the capture thread, which clears its stop flag after a few of them.
"""
import struct

from com import ComModel
from harness import OBJECTS
from unicorn import x86_const as x86

from test_r_state import CRT_CONVERT_IMPORTS

BUILDS = ["t6mp_msstore"]
TARGETS = 0x142C3F790
WORLD, IMAGES = OBJECTS + 0x10000, OBJECTS + 0x11000
STRINGS = OBJECTS + 0xF000
BOOL, FLOAT, INT, STRING = 1, 2, 6, 8
LIGHT = [0x1427E7178, 0x1427E7028, 0x1427E7168, 0x1427E70A0, 0x1427E6F18, 0x1427E6CC8]
SUN_FROM_DVARS, FORCE_LOD, MISSING_GRID = 0x1427E70B8, 0x1427E7250, 0x1427E7148
LODS = [0x1427E7140, 0x1427E6F58, 0x1427E6FC8, 0x1427E6FD8]
DRAW_METHOD = [0x1427E70D0, 0x1427E6FC0, 0x1427E70F8]
SUN, SPOT, FEATHER = 0x1427E6C78, 0x1427E6F80, 0x1427E6E80
EVERY = LIGHT + [SUN_FROM_DVARS, FORCE_LOD, MISSING_GRID] + LODS + DRAW_METHOD + [SUN, SPOT, FEATHER]


def write_dvar(w, pointer, index, kind=INT, value=0, modified=False, reset=None, name=True):
    at = OBJECTS + 0x100 * (index + 1)
    text = STRINGS + 0x20 * index

    def packed(v):
        if kind == STRING:
            w.write(text, str(v).encode() + b"\0")
            return struct.pack("<Q", text)
        return struct.pack("<f4x" if kind == FLOAT else "<i4x", v)
    w.write(at, bytes(0x90))
    w.write(at, struct.pack("<Q", STRINGS + 0x800 if name else 0))
    w.write(STRINGS + 0x800, b"dvar\0")
    w.write(at + 0x18, struct.pack("<iB", kind, modified))
    w.write(at + 0x20, packed(value))
    w.write(at + 0x40, packed(value) if reset is None else struct.pack("<i4x", reset))
    w.write(pointer, struct.pack("<Q", at))


def dvars_setup(changed=(), world=True, values=None, kinds=None, missing=(), reset=None, targets=True):
    values, kinds = values or {}, kinds or {}

    def setup(w):
        model = ComModel({("ID3D11View", 2 * 8): ""})
        model.install(w.m)
        for i, pointer in enumerate(EVERY):
            if pointer in missing:
                w.write(pointer, bytes(8))
                continue
            kind = kinds.get(pointer, BOOL if pointer == SUN_FROM_DVARS else FLOAT if pointer in LODS + [FEATHER] else INT)
            write_dvar(w, pointer, i, kind, values.get(pointer, 0), pointer in changed,
                       reset if pointer == FORCE_LOD else None)
        w.write(0x1428383F8, struct.pack("<Q", WORLD if world else 0))
        for i in range(17):
            record = struct.pack("<QQQHHI", IMAGES + 0x80 * i, 0, 0, 7, 9, 0x5A5A5A5A)
            if i in (15, 16):
                record = (struct.pack("<QQQHHI", IMAGES + 0x80 * i, model.new("ID3D11View") if targets == "both" else 0,
                                      model.new("ID3D11View"), 7, 9, 0x5A5A5A5A) if targets else bytes(32))
            w.write(TARGETS + 32 * i, record)
        w.write(0x142C402F0, bytes([0xEE]) * 8)
        w.write(0x142C40890, bytes([0xEE]) * 16)
        w.write(0x14282E540, b"\x11\x22\x33\x44")
    return setup


def image_setup(mu):
    """Store_ImageSetupRenderTarget: the new image, which the memory tracking that follows is given"""
    target, = struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x30, 8)))
    mu.mem_write(target, struct.pack("<Q", IMAGES + 0x4000 + mu.reg_read(x86.UC_X86_REG_ECX) * 0x80))


CALLS = {"R_SyncRenderThread": "", "R_ResetModelLighting": "", "R_UpdateLightsFromDvars": "", "R_SetSunFromDvars": "q",
         "R_SetDefaultLitTechTypes": "", "Image_Release": "q", "Store_ImageSetupRenderTarget": "ihhiiq",
         "Store_ImageTrackMemory": "qiiiii"}
FAKES = dict({name: (lambda mu: None) for name in CALLS}, Store_ImageSetupRenderTarget=image_setup)
FEATHERS = ({"kinds": {FEATHER: FLOAT}, "values": {FEATHER: 1.5}}, {"kinds": {FEATHER: INT}, "values": {FEATHER: -3}},
            {"kinds": {FEATHER: STRING}, "values": {FEATHER: "2.25"}})
STATES = [{}, {"world": False, "changed": LIGHT}, {"changed": LIGHT}, *({"changed": [d]} for d in LIGHT),
          {"changed": EVERY}, {"changed": EVERY, "targets": "both"}, {"changed": EVERY, "targets": False},
          {"missing": LIGHT + LODS + [SUN_FROM_DVARS, FORCE_LOD, MISSING_GRID, SUN, SPOT, FEATHER]},
          {"values": {SUN_FROM_DVARS: 1}}, {"values": {SUN_FROM_DVARS: 1}, "world": False},
          {"values": {SUN_FROM_DVARS: "1"}, "kinds": {SUN_FROM_DVARS: STRING}},
          {"values": {FORCE_LOD: 2}, "reset": 4}, {"values": {FORCE_LOD: 4}, "reset": 4},
          {"kinds": {d: STRING for d in LODS}, "values": {d: "12.5" for d in LODS}},
          {"kinds": {d: INT for d in LODS}}, {"changed": [MISSING_GRID]}, *({"changed": [d]} for d in DRAW_METHOD),
          *({"changed": [d], "values": {d: v}} for d in (SUN, SPOT) for v in (0, 1, 2, 5, 6, 33)),
          *({"changed": [d], "values": {d: "1"}, "kinds": {d: STRING}} for d in (SUN, SPOT)),
          {"changed": [SUN], "values": {SUN: 1.0}, "kinds": {SUN: FLOAT}},
          *(dict(f, changed=[FEATHER]) for f in FEATHERS), FEATHERS[0]]

# WebMRTEnc_DisableAsync
ENABLED, STATE, REQUEST, STREAM_DVAR = 0x1441FC3CA, 0x1441FC948, 0x1441FC9D8, 0x1421E1D28
RUNNING, STOP, EVENT, PLANES = 0x1421E2467, 0x1421E45C4, 0x1421ED5E8, 0x1421ED5D0
OBJECTS_AT = [0x144261B38, 0x144261B40, 0x144261B48, 0x144261B50]
capture = {}


def sleep(m, mu):
    capture["sleeps"] -= 1
    if capture["sleeps"] <= 0:
        m.program_write(STOP, b"\0")


def set_variant(mu):
    """Dvar_SetVariant: the value is passed by address, so what is there is kept where it is compared"""
    value = bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RDX), 8))
    if capture["dvar"] == STRING:
        value = bytes(mu.mem_read(struct.unpack("<Q", value)[0], 2))
    capture["m"].program_write(OBJECTS + 0x40, value[:1] if capture["dvar"] == BOOL else value)


def webm_setup(enabled=1, state=0, running=1, sleeps=1, planes=1, objects=0b1111, dvar=BOOL, name=True):
    def setup(w):
        capture.update(sleeps=sleeps, dvar=dvar, m=w.m)
        model = ComModel({(kind, 2 * 8): "" for kind in ("ID3D11Resource", "ID3D11View")})
        model.install(w.m)
        w.u8(ENABLED, enabled)
        w.u32(STATE, state)
        w.u32(REQUEST, 2)
        w.u8(RUNNING, running)
        w.u8(STOP, 0)
        w.write(EVENT, struct.pack("<Q", 0xE7E7))
        w.write(PLANES, struct.pack("<QQQ", *((OBJECTS, OBJECTS + 8, OBJECTS + 16) if planes else (0, 5, 6))))
        for i, at in enumerate(OBJECTS_AT):
            kind = "ID3D11View" if i == 3 else "ID3D11Resource"
            w.write(at, struct.pack("<Q", model.new(kind) if objects >> i & 1 else 0))
        if dvar:
            write_dvar(w, STREAM_DVAR, 3, dvar, "0" if dvar == STRING else 0, name=name)
        else:
            w.write(STREAM_DVAR, bytes(8))
    return setup


WEBM = [{"enabled": 0}, {"state": 2}, {"state": 1}, {"state": 1, "dvar": 0}, {"state": 1, "name": False},
        {"state": 1, "dvar": STRING}, {}, {"sleeps": 4}, {"running": 0}, {"planes": 0}, {"running": 0, "planes": 0},
        *({"objects": bits} for bits in (0, 1, 2, 4, 8, 6, 9))]
CASES = [
    {"name": "R_UpdateFrontEndDvarOptions", "ret": "void", "builds": BUILDS, "observe": CALLS, "fakes": FAKES,
     "imports": CRT_CONVERT_IMPORTS,
     "inputs": [{"args": [], "setup": dvars_setup(**kw)} for kw in STATES]},
    {"name": "WebMRTEnc_DisableAsync", "ret": "bool", "builds": BUILDS,
     "observe": {"Dvar_SetVariant": "qxi", "PMem_Free": "s"},
     "fakes": {"Dvar_SetVariant": set_variant, "PMem_Free": lambda mu: None},
     "imports": {"kernel32.dll!SetEvent": (lambda m, mu: None, 1), "kernel32.dll!Sleep": (sleep, 1)},
     "inputs": [{"args": [], "setup": webm_setup(**kw)} for kw in WEBM]},
]
