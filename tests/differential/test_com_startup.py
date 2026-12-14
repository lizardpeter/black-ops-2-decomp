"""qcommon/common.cpp: Com_ExecStartupConfigs on the Store build (1403A0290).

Every callee is faked and observed: the command buffer (Cbuf_AddText's text, Cbuf_Execute's controller), the raw file
lookup for the language's controls config (found or not), the dedicated test, and va and Com_sprintf, which format
into scratch memory as the originals would. Inputs vary the dedicated test, the lookup's result, the language text,
the client's controller mapping and the optional config file.
"""
from store_globals import at, store_build  # Store MP globals at the build under test
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS

STORE = store_build()  # the Store build under test (store_globals)
CLIENT_GAME_STATES, CONTROLS_LANGUAGE = at(0x141EF91E0), at(0x14420E670)
STRINGS = OBJECTS + 0x1A0000  # the inputs' strings
VA = OBJECTS + 0x1B0000       # what the va fake hands out (four 1 KB buffers, as the original's)
F = {}


def arg(mu, i):
    if i < 4:
        return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])
    return struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


def cstr(mu, va):
    out = bytearray()
    while len(out) < 1024:
        b = mu.mem_read(va + len(out), 1)[0]
        if not b:
            break
        out.append(b)
    return out.decode("latin-1")


def fmt(mu, f, i):
    """f with its %s filled from argument i (every format here takes at most one string)."""
    return f.replace("%s", cstr(mu, arg(mu, i)), 1) if "%s" in f else f


def va(mu):
    text = fmt(mu, cstr(mu, arg(mu, 0)), 1).encode("latin-1")[:1023] + b"\0"
    out = VA + 0x400 * (F["va"] & 3)
    F["va"] += 1
    mu.mem_write(out, text)
    return out


def com_sprintf(mu):
    dest, size = arg(mu, 0), arg(mu, 1) & 0xFFFFFFFF
    text = fmt(mu, cstr(mu, arg(mu, 2)), 3).encode("latin-1")
    mu.mem_write(dest, text[:size - 1] + b"\0")
    return len(text)


FAKES = {"Cbuf_AddText": lambda mu: None, "Cbuf_Execute": lambda mu: None,
         "DB_FindXAssetHeader": lambda mu: 0x7700 if F["p"]["found"] else 0,
         "Com_IsDedicatedServer": lambda mu: F["p"]["ded"], "va": va, "Com_sprintf": com_sprintf}
SEEN = {"Cbuf_AddText": "is", "Cbuf_Execute": "ii", "DB_FindXAssetHeader": "isbi", "Com_IsDedicatedServer": "",
        "va": "s", "Com_sprintf": "xis"}


def setup(p):
    def run(w):
        F.clear()
        F.update(p=p, va=0)
        w.write(STRINGS, p["language"].encode() + b"\0")
        w.write(STRINGS + 0x100, (p["config"] or "").encode() + b"\0")
        w.u64(CONTROLS_LANGUAGE, STRINGS)
        w.write(CLIENT_GAME_STATES, struct.pack("<iii", 0, p["mapped"], p["controller"]))
    return run


def inputs(n=300, seed=0x3A0290):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        p = {"ded": r.choice([0, 0, 1]), "found": r.randrange(2),
             "language": r.choice(["english", "french", "german", "", "japanese", "x" * 60]),
             "config": r.choice([None, None, "mp/ffotd_settings.cfg", "", "a b.cfg"]),
             "mapped": r.choice([0, 0, 0, 1, -1]), "controller": r.choice([0, 1, 3, -1])}
        out.append({"args": [0, STRINGS + 0x100 if p["config"] is not None else 0], "setup": setup(p), "params": p})
    return out


CASES = [
    {"name": "Com_ExecStartupConfigs", "ret": "void", "builds": [STORE], "fakes": FAKES, "observe": SEEN,
     "inputs": inputs()},
]
