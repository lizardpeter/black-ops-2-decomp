"""Small shared functions, Store builds: com_math.cpp's angles and vectors, the friction of a surface type, an address as
text, the session modes' reset, cmdlist.

The floats are angles of a few turns, their edges (0, 180, 360, a hair to either side), and now and then a number no int
holds; an address has any type, a command list up to five names.
"""
import functools
import math
import random
import struct

import symbols
from auto import POOL, auto
from test_actor_commands import atan2f
from unicorn import x86_const as X

BUILD = "t6mp_msstore"
auto = functools.partial(auto, builds=[BUILD])
EDGES = (0.0, -0.0, 1.0, 90.0, -90.0, 179.99998, 180.0, 180.00002, -180.0, -180.00002, 270.0, 359.99997, 360.0, -360.0, 540.0,
         720.0, 1e-7, -1e-7, 0.0005, 0.001, 0.0011)
ATAN = {"api-ms-win-crt-math-l1-1-0.dll!atan2f": (atan2f, 2)}
A, B, OUT = POOL + 0x2000, POOL + 0x2010, POOL + 0x2020
S = {}


def floorf(m, mu):
    """The recon calls floorf; the Store inlines it. As the C runtime's, it keeps -0.0 (test_cl_input's model doesn't)."""
    x = struct.unpack("<f", struct.pack("<I", mu.reg_read(X.UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", math.copysign(math.floor(x), x)))[0])


FLOOR = {"api-ms-win-crt-math-l1-1-0.dll!floorf": (floorf, 0)}


def number(rnd, most=1500.0):
    k = rnd.random()
    return rnd.choice(EDGES) if k < 0.3 else rnd.uniform(-most, most) if k < 0.9 else rnd.uniform(-2, 2)


def single(v):
    return ("f", struct.unpack("<f", struct.pack("<f", v))[0])


def floats(*values):
    return struct.pack(f"<{len(values)}f", *values)


def function(name, ret, args, make, seeds=400, **more):
    """args(rnd) gives the arguments, make(w, rnd) fills the vectors they point to."""
    return {"name": name, "ret": ret, "builds": [BUILD], "inputs": [
        {"args": args(random.Random(f"{name} {s}")), "setup": lambda w, s=s: make(w, random.Random(f"{name} {s} memory"))}
        for s in range(seeds)], **more}


def vectors(w, rnd):
    def one():
        kind = rnd.random()
        if kind < 0.1:
            return (rnd.choice((0.0, -0.0)), rnd.choice((0.0, -0.0)), rnd.choice((0.0, -0.0, 1.0, -1.0, 40.0, -2.5)))
        if kind < 0.2:
            return tuple(rnd.choice((0.0, 0.0, 1.0, -1.0)) for _ in range(3))
        return tuple(number(rnd) for _ in range(3))
    w.write(A, floats(*one(), 7.0) + floats(*one(), 7.0) + floats(9.0, 9.0, 9.0, 9.0))


def nothing(w, rnd):
    pass


def track(rnd):
    tgt, cur = number(rnd), number(rnd)
    if rnd.random() < 0.3:
        tgt = cur + rnd.choice((0.0, 0.0005, -0.0005, 0.002, -0.002, 180.0, -180.0, 5.0))
    return [single(tgt), single(cur), single(rnd.choice((0.0, 1.0, 5.0, -1.0, 20.0, rnd.uniform(-9, 9)))),
            single(rnd.choice((0.05, 0.05, 1.0, 0.0, rnd.uniform(0, 1))))]


def any_angle(rnd):
    return [single(rnd.choice((3e9, -3e9, 1e12, -1e20)) if rnd.random() < 0.05 else number(rnd))]


def address(w, rnd):
    S["m"] = w.m
    w.write(A, struct.pack("<4sHxxIIHxx", rnd.randbytes(4), rnd.randrange(0x10000), rnd.choice((0, 1, 2, 2, 3, 4, 4, 4, 5)),
                           rnd.randrange(5), rnd.randrange(0x10000)))
    w.u64(symbols.resolve(BUILD, "t6s@universal/q_shared.cpp@@_BigShort")[0],
          symbols.resolve(BUILD, "ShortSwap" if rnd.random() < 0.5 and symbols.resolve(BUILD, "ShortSwap") else "ShortNoSwap")[0])


def reg(mu, r):
    return mu.reg_read(getattr(X, "UC_X86_REG_" + r))


def text(mu, at):
    return bytes(mu.mem_read(at, 128)).split(b"\0")[0].decode("latin-1")


def sprintf(mu):
    """Com_sprintf as the call has it: the format's integers come from the registers, then the stack."""
    values = [reg(mu, "R9")] + [struct.unpack("<Q", mu.mem_read(reg(mu, "RSP") + 0x28 + 8 * i, 8))[0] for i in range(8)]
    form = text(mu, reg(mu, "R8"))
    out = form % tuple(struct.unpack("<i", struct.pack("<I", v & 0xFFFFFFFF))[0] for v in values[:form.count("%")])
    S["m"].program_write(reg(mu, "RCX"), out.encode()[:(reg(mu, "RDX") & 0xFFFFFFFF) - 1] + b"\0")
    return len(out)


def modes(w, rnd):
    S.update(m=w.m, rnd=random.Random(rnd.random()))
    w.u32(symbols.resolve(BUILD, "s_liveStatsSessionFlags")[0], rnd.choice((0, 0xFFFFFFFF, rnd.getrandbits(32), 0x1F)))
    w.write(symbols.resolve(BUILD, "store_141EF8675")[0], bytes((rnd.random() < 0.4,)))


def error(mu):
    """Com_Error, returning, with the backup block over or not: the original looks at the flag again after each."""
    S["m"].program_write(symbols.resolve(BUILD, "store_141EF8675")[0], bytes((S["rnd"].random() < 0.6,)))


def commands(w, rnd):
    from test_dvar_store import ARGS, BASE, TLS_BLOCK
    argc, nesting = rnd.randrange(4), rnd.randrange(8)
    w.u64(TLS_BLOCK + 0xB0, BASE)
    w.u64(BASE + 0x20, ARGS)
    w.u32(ARGS, nesting)
    w.write(ARGS + 0xA8, struct.pack("<8i", *(argc if i == nesting else 7 for i in range(8))))
    w.write(ARGS + 0xC8, struct.pack("<8Q", *(ARGS + 0x200 if i == nesting else 0 for i in range(8))))
    w.write(POOL + 0x3000, b"god\0say*\0")
    w.write(ARGS + 0x200, struct.pack("<3Q", POOL + 0x3000, POOL + 0x3004 if rnd.random() < 0.9 else 0, POOL + 0x3000))
    count = rnd.randrange(6)
    for i in range(count):
        w.write(POOL + 0x3100 + 0x20 * i, f"cmd{rnd.randrange(9)}".encode() + b"\0")
        w.write(POOL + 0x3200 + 0x40 * i, struct.pack("<QQ", POOL + 0x3240 + 0x40 * i if i < count - 1 else 0,
                                                       POOL + 0x3100 + 0x20 * i))
    w.u64(symbols.resolve(BUILD, "t6s@qcommon/cmd.cpp@@cmd_functions")[0], POOL + 0x3200 if count else 0)


def script(w, rnd):
    S.update(values=[v for _, v in track(rnd)])
    pub = symbols.resolve(BUILD, "gScrVmPub")[0]
    top = POOL + 0x3000
    w.u64(pub + 0x20, top)
    w.u64(pub + 8, top if rnd.random() < 0.1 else top + 0x100)
    w.u32(pub + 0x2C, 0)


def script_float(mu):
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", floats(S["values"][reg(mu, "RDX") & 3]))[0])
    return 0


CASES = [
    function("Vec3Normalize", "float", lambda rnd: [("q", A)], vectors),
    function("AnglesSubtract", "void", lambda rnd: [("q", A), ("q", B), ("q", rnd.choice((OUT, OUT, A, B)))], vectors,
             imports=FLOOR),
    function("vectoangles", "void", lambda rnd: [("q", A), ("q", rnd.choice((OUT, A)))], vectors, imports=ATAN),
    function("AngleNormalize360", "float", any_angle, nothing, imports=FLOOR),
    function("DiffTrackAngle", "float", track, nothing, imports=FLOOR),
    function("Com_SurfaceFrictionScale", "float", lambda rnd: [rnd.choice((rnd.randrange(32), rnd.randrange(32), -1, 1 << 30))],
             nothing, seeds=200),
    auto("NET_AdrToString", "q", setup=address, seeds=200, fakes={"Com_sprintf": sprintf}, observe={"Com_sprintf": "qis"}),
    auto("Com_SessionMode_ResetModes", "", setup=modes, seeds=100, fakes={"Com_Error": error}, observe={"Com_Error": "is"}),
    auto("Cmd_List_f", "", setup=commands, seeds=200, calls={"Com_Filter": "b:ss"}),
    auto("GScr_DiffTrackAngle", "", setup=script, seeds=300, fakes={"Scr_GetFloat": script_float}, keep=("DiffTrackAngle",),
         observe={"Scr_GetFloat": "ii"}, imports=FLOOR),
]
CASES[6]["inputs"] = [dict(i, args=[("q", A)]) for i in CASES[6]["inputs"]]
