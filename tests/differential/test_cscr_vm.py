"""clientscript/cscr_vm.cpp, Store build: the functions script commands read arguments and return values through.

Each input is a small VM state per instance: the value stack with up to three arguments of every type, the counts,
an object pool and the error state. What they call is replaced (auto.py).
"""
import struct

from auto import POOL, auto
from store_globals import at
from unicorn import x86_const as X

VM, VARPUB, VARGLOB = at(0x142483EF0), at(0x142483E00), at(0x142483A00)
OBJECTS, CHILDREN, STACK = POOL + 0x10000, POOL + 0x14000, POOL + 0x8000


def vm(w, rnd):
    for inst in (0, 1):
        base, pub, glob = VM + 0x4440 * inst, VARPUB + 0x78 * inst, VARGLOB + 0x200 * inst
        stack = STACK + 0x100 * inst
        top = stack + 8 * rnd.randrange(3, 8)
        for i in range(12):
            kind = rnd.choice((1, 1, 2, 3, 4, 6, 7, 7, rnd.randrange(12)))
            value = rnd.randrange(0x40) if kind != 6 else struct.unpack("<I", struct.pack("<f", rnd.uniform(-9, 9)))[0]
            if kind == 7 and rnd.random() < 0.3:
                value = rnd.randrange(1 << 32)
            w.write(stack + 8 * i, struct.pack("<II", kind, value))
        w.u64(base + 8, top if rnd.random() < 0.15 else stack + 0x80)
        w.u64(base + 0x20, top)
        w.write(base + 0x28, bytes(rnd.randrange(2) for _ in range(4)))
        w.write(base + 0x2C, struct.pack("<II", rnd.randrange(4), rnd.randrange(4)))
        w.u64(pub + 0x10, 0 if rnd.random() < 0.6 else POOL + 0x100)
        w.write(pub + 0x18, struct.pack("<IIII", rnd.randrange(9), 5, rnd.randrange(3), 0))
        w.write(pub + 0x2C, struct.pack("<I", rnd.choice((0, 3))))
        w.write(pub + 0x38, struct.pack("<IB", rnd.choice((0, 4)), rnd.random() < 0.8))
        w.u64(glob, OBJECTS)
        w.u64(glob + 0x100, CHILDREN + 0x4000)
        w.u64(glob + 0x180, CHILDREN)
    w.u64(at(0x142275610), POOL + 0x1000)  # the string table


ALLOC = "?AllocVariable@@YAPEAUObjectVariableValue@@W4scriptInstance_t@@AEAI@Z"


def alloc_variable(mu):
    """Hands out object 5 of the pool, and its id through the reference."""
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<I", 5))
    return OBJECTS + 8 * 5


def case(name, args="ii", **more):
    return auto(name, args, ranges={0: (0, 1), 1: (0, 3)}, setup=vm, **more)


CASES = [
    case("Scr_Shutdown", "i"),
    case("Scr_ClearOutParams", "i"),
    # Scr_GetTeam: the string is one of the engine's own, or another
    auto("Scr_GetTeam", "ii", ranges={0: (0, 1), 1: (0, 3)}, seeds=160, area=0x40,
         setup=lambda w, rnd: [w.write(at(0x141EF6A00) + o, struct.pack("<H", i)) for i, o in enumerate(
             (0, 0x26, 0x12, 0x12E, 0x320, 0x322, 0x324, 0x326, 0x328, 0x31E, 0x33A, 0xAE, 0x68))]
         + [w.u64(at(0x142275610), POOL)], values=range(14)),
    case("Scr_IsSystemActive"),
    case("Scr_GetInt"),
    case("Scr_GetFloat"),
    case("Scr_GetConstString"),
    case("Scr_GetConstIString"),
    case("Scr_GetObject"),
    case("Scr_GetTypeName"),
    case("Scr_GetPointerType"),
    case("Scr_AddInt"),
    case("Scr_AddObject"),
    case("Scr_AddString", "is"),
    case("Scr_AddIString", "is"),
    case("Scr_AddConstString"),
    case("Scr_MakeArray", "i", fakes={ALLOC: alloc_variable},
         observe={ALLOC: "ix"}),
    case("Scr_AddArray", "i"),
    case("Scr_AddArrayStringIndexed"),
    case("Scr_SetErrorMessage", "is", seeds=96, strings=(None, "", "x", "a longer message", "y" * 1023, "z" * 1500)),
]
