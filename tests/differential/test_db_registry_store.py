"""database/db_registry.cpp, Store: DB_UnbindRenderState (MP and ZM; the name is made up, records/names.tsv).

Its callees are faked and observed: R_SyncRenderThread, R_ClearAllStreamSources, and the remote screen update's two
halves (R_EndRemoteScreenUpdate counts r_glob.remoteScreenUpdateNesting down, as the real one does, so the pop loop
ends). The render thread's context is com.py's model, so the three unbinds are compared by slot and arguments.
Inputs: the calling thread (main or not, its id cached in TLS or not), the nesting, whether there is a device, and
each of the pixel shader, vertex shader and input layout bound or not.
"""
import random
import struct

from unicorn import x86_const as x86

import symbols
from com import ComModel
from harness import TLS_BLOCK

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
S = {}
SIGS = {("ID3D11DeviceContext", 9 * 8): "ppi", ("ID3D11DeviceContext", 11 * 8): "ppi",
        ("ID3D11DeviceContext", 17 * 8): "p"}
# GfxCmdBufState (include/gfx_d3d/r_state_store.h): prim.device +0xD0, prim.vertexDecl +0x120, pixelShader +0x53D0,
# vertexShader +0x53D8; GfxGlobals.remoteScreenUpdateNesting +0x10; dx.device +8
STATE_DEVICE, STATE_DECL, STATE_PS, STATE_VS = 0xD0, 0x120, 0x53D0, 0x53D8


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def thread_id(m, mu):
    S["m"].observed.append(("GetCurrentThreadId",))
    mu.reg_write(x86.UC_X86_REG_RAX, S["p"]["tid"])


IMPORTS = {"kernel32.dll!GetCurrentThreadId": (thread_id, 0)}


def end_update(mu):
    m = S["m"]
    nesting = struct.unpack("<i", bytes(mu.mem_read(S["nesting"], 4)))[0]
    m.program_write(S["nesting"], struct.pack("<i", nesting - 1))


FAKES = {"R_SyncRenderThread": lambda mu: None, "R_ClearAllStreamSources": lambda mu: None,
         "R_EndRemoteScreenUpdate": end_update, "R_BeginRemoteScreenUpdate": lambda mu: None}
OBSERVE = {"R_SyncRenderThread": "", "R_ClearAllStreamSources": "q", "R_EndRemoteScreenUpdate": "",
           "R_BeginRemoteScreenUpdate": ""}


def setup(build, p):
    def run(w):
        S.clear()
        S.update(m=w.m, p=p, nesting=va(build, "r_glob") + 0x10)
        model = ComModel(SIGS)
        model.install(w.m)
        state = va(build, "gfxCmdBufState")
        w.write(state + STATE_DEVICE, struct.pack("<Q", model.new("ID3D11DeviceContext")))
        w.write(state + STATE_DECL, struct.pack("<Q", 0xDEC1 if p["decl"] else 0))
        w.write(state + STATE_PS, struct.pack("<QQ", 0x9501 if p["ps"] else 0, 0x7501 if p["vs"] else 0))
        w.write(va(build, "dx") + 8, struct.pack("<Q", 0xDE71CE if p["device"] else 0))
        w.write(S["nesting"], struct.pack("<i", p["nesting"]))
        w.write(TLS_BLOCK + 0x3C, struct.pack("<I", p["cached"]))
        w.write(va(build, "t6s@qcommon/threads.cpp@@threadId"), struct.pack("<I", 0x1111))
    return run


def inputs(build, n=200, seed=0x216470):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        tid = r.choice([0x1111, 0x1111, 0x2222])
        p = {"tid": tid, "cached": r.choice([0, tid, tid]), "nesting": r.choice([0, 0, 1, 2, 5]),
             "device": r.randrange(2), "ps": r.randrange(2), "vs": r.randrange(2), "decl": r.randrange(2)}
        out.append({"args": [], "setup": setup(build, p)})
    return out


CASES = [
    {"name": "DB_UnbindRenderState", "ret": "void", "builds": BUILDS, "imports": IMPORTS, "fakes": FAKES,
     "observe": OBSERVE, "by_build": {b: {"inputs": inputs(b)} for b in BUILDS}},
]
