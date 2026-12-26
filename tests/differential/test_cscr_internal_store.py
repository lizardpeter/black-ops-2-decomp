"""clientscript/cscr_variable.cpp and cscr_vm.cpp, Store build: the script variables' pools, references and lists, and
the VM's threads, notifies, errors, arguments and returned values.

Each instance (server 0, client 1) gets small pools: objects (count 0, next 2, type and data 4), their children lists,
child variables of 0x1C bytes (value 0, next 4, chain 8, type C, name D, match 10, siblings 14 and 18) and the 0x20000
buckets; strings are 24-byte entries of the memory tree, vectors 24-byte nodes reached through the table of pointers.
Everything the functions call is replaced and recorded, so each is tested alone. An error usually ends the script
(longjmp), but it returns while a value is evaluated or a script compiled: both happen here."""
import random
import struct

import test_dvar_store as dvars
from harness import OBJECTS
from store_globals import at
from test_dvar_store import argument, called, one, record, some, state, text, tolower, va
from unicorn import x86_const as X

BUCKETS, WORLD = OBJECTS + 0x10000, OBJECTS + 0x120000
OBJECTPOOL, CHILDREN, CHILDPOOL, NODES, POINTERS, STACK, MEMTREE, CLASSES, ANIMS, MISC = (WORLD + 0x1000 * i for i in range(10))
SPARE = MISC + 0x800
GLOB, VARPUB, VMPUB = at(0x142483A00), at(0x142483E00), at(0x142483EF0)
OBJECT_TYPES = (0x14, 0x14, 0x94, 0x15, 0x95, 0x12, 0x92, 0xE, 0x13, 0x17)
VALUES = (0, 1, 1, 2, 2, 3, 4, 4, 5, 6, 7, 7, 8, 9, 0xA, 0xC)
FLOATS = (0.0, 1.0, -2.5, 0.1, 1e9, float("inf"), float("nan"), -0.0)


def payload(rnd, kind):
    if kind == 1:
        return rnd.randrange(1, 40)
    if kind in (2, 3):
        return rnd.choice((rnd.randrange(1, 12), 11, 11 if rnd.random() < 0.9 else 0))
    if kind in (4, 0xA):
        return rnd.randrange(24)
    if kind == 6:
        return struct.unpack("<I", struct.pack("<f", rnd.choice(FLOATS)))[0]
    if kind == 7:
        return rnd.choice((0, 1, 2, 5, 0xFFFFFFFF, 1000))
    if kind == 0xC:
        return rnd.randrange(4) << 16 | rnd.randrange(9)
    return rnd.getrandbits(32)


def world(w, rnd, kinds=VALUES, free=False):
    dvars.begin(w, rnd)
    state["finish"] = True
    entries = b"".join(struct.pack("<HHI", rnd.choice((0, 0, 1, 1, 2, 9)), rnd.choice((1, 5, 30, 0x4001, 0x8007, 0xC01F)),
                                   rnd.randrange(6) << 8 | rnd.choice(OBJECT_TYPES)) for _ in range(0x60))
    children = b"".join(struct.pack("<II", rnd.choice((0, i, i + 1)), rnd.randrange(60)) for i in range(0x60))
    variables = b""
    for i in range(0x60):
        kind = rnd.choice(kinds)
        variables += struct.pack("<IIIBBHIII", payload(rnd, kind), rnd.randrange(1, 60), 0, kind, rnd.getrandbits(8), 0,
                                 rnd.getrandbits(32), i + rnd.choice((1, 2, 7)) if i < 24 and rnd.random() < 0.7 else 0, rnd.randrange(60))
    w.write(OBJECTPOOL, entries)
    w.write(CHILDREN, children)
    w.write(CHILDPOOL, variables)
    w.write(MEMTREE, bytes(0x1000))
    for i in range(1, 12):
        length = rnd.choice((0, 1, 7, 18)) if i < 11 else rnd.choice((255, 256, 300, 600))
        w.write(MEMTREE + 24 * i, struct.pack("<HBB", rnd.choice((1, 1, 2, 5)), rnd.getrandbits(8), length + 1 & 0xFF) +
                bytes(rnd.choice(b"abcXYZ09_") for _ in range(length)) + b"\0")
    w.write(NODES, b"".join(struct.pack("<HBB3f8x", rnd.choice((0, 0, 1, 3)), rnd.getrandbits(8), rnd.choice((0, 0, 1)),
                                        *(rnd.choice(FLOATS) for _ in "xyz")) for _ in range(48)))
    w.write(POINTERS, b"".join(struct.pack("<Q", NODES + 24 * rnd.randrange(48) + 4) for _ in range(24)))
    w.write(CLASSES, b"".join(struct.pack("<II16x", 50 + i, 70 + i) for i in range(8)))
    w.write(ANIMS, bytes(0x100))
    w.u64(at(0x142275610), MEMTREE)
    w.u64(at(0x142275680), NODES)
    w.u64(at(0x142EFEE08), POINTERS)
    # an object to spare, with what the last one left in it
    w.write(SPARE, b"\x77" * 0x40)
    for inst in (0, 1):
        w.u64(GLOB + 0x200 * inst, OBJECTPOOL)
        w.u64(GLOB + 0x200 * inst + 0x80, CHILDREN)
        w.u64(GLOB + 0x200 * inst + 0x100, BUCKETS)
        w.u64(GLOB + 0x200 * inst + 0x180, CHILDPOOL)
        w.write(VARPUB + 0x78 * inst, struct.pack("<Q4BiQiIIIII", 0, *(rnd.choice((0, 0, 0, 1)) for _ in range(3)), 0, 0,
                                                  MISC if rnd.random() < 0.3 else 0, 0, rnd.randrange(1 << 24), rnd.choice((0, 9, 9, 9)),
                                                  8, 7, 6) + struct.pack("<IIIB", 0, 0, rnd.randrange(1, 50), 1))
        w.u64(at(0x14090C9B0) + 8 * inst, CLASSES + 0x60 * inst)
        top = STACK + 0x800 * inst + 8 * rnd.choice((20, 20, 21, 30))
        w.write(STACK + 0x800 * inst, b"".join(struct.pack("<iI", k, payload(rnd, k)) for k in rnd.choices(kinds, k=0x40)))
        w.write(VMPUB + 0x4440 * inst, struct.pack("<QQiiQQ4BII", 0, STACK + 0x800 * inst + 8 * 30, rnd.choice((0, 0, 1, 3)), 0, 0, top,
                                                   *(rnd.choice((0, 0, 0, 1)) for _ in range(4)), rnd.choice((4, 5, 9)), rnd.randrange(5)))
        anims = at(0x14226A540) + 0x820 * inst
        for user in (0, 1):
            w.write(anims + 0x10 + 0x400 * user, struct.pack("<4Q", 0x111 + user, rnd.choice((0, 0x222)), 0x333, 0x444))
        w.write(anims + 0x810, struct.pack("<II", rnd.randrange(4), rnd.randrange(4)))
    if free:
        # which entries are free, around the last one given out
        last = [rnd.choice((0, 3, 8, 13, 40, 47)) for _ in range(2)]
        w.write(at(0x14449E9B8), struct.pack("<2I", *last))
        w.write(at(0x14449E9C0), struct.pack("<2H", *last))
        chance = rnd.choice((0.0, 0.0, 0.1, 0.5))
        for i in range(0x60):
            unused = rnd.random() < chance
            w.write(CHILDPOOL + 0x1C * i + 0xC, bytes([0x17 if unused else rnd.randrange(8)]))
            w.write(OBJECTPOOL + 8 * i + 4, struct.pack("<I", (0x17 if unused else 0x12) | rnd.choice((0, 0x80, 0x100))))
        head = rnd.choice((0, 5, 33))
        w.write(CHILDPOOL, struct.pack("<II", 44, head))
        w.write(OBJECTPOOL, struct.pack("<HH", 44, head))


def alloc_variable(mu):
    """Hands out an object of its own; its number goes through the second argument, which is on the caller's stack."""
    record(b"object", argument(mu, 0) & 0xFFFFFFFF)
    n = state.setdefault("objects", 0)
    state["objects"] += 1
    state["m"].program_write(argument(mu, 1), struct.pack("<I", 0x50 + n))
    return SPARE + 8 * n


def alloc_child(mu):
    record(b"child", argument(mu, 0) & 0xFFFFFFFF)
    state["m"].program_write(argument(mu, 1), struct.pack("<I", 0x40))
    return CHILDPOOL + 0x1C * 0x40


def error(mu):
    record(b"error", argument(mu, 0) & 0xFFFFFFFF)
    if state["finish"] or state["rnd"].random() < 0.5:
        mu.reg_write(X.UC_X86_REG_RAX, 0)  # the run ends here: no result
        mu.reg_write(X.UC_X86_REG_XMM0, 0)
        state["m"].end_call()


def fatal(name):
    def run(mu):
        record(name, dvars.formatted(mu, 0 if name == b"Sys_Error" else 1))
        mu.reg_write(X.UC_X86_REG_RAX, 0)
        state["m"].end_call()
    return run


def cast(mu):
    """Scr_CastString: the value becomes a string, or nothing."""
    value = argument(mu, 1)
    good = state["rnd"].random() < 0.8
    record(b"cast", argument(mu, 0) & 0xFFFFFFFF, value)
    state["m"].program_write(value, struct.pack("<iI", 2, state["rnd"].randrange(1, 12)) if good else bytes(4))
    return good


def cast_long(mu):
    """Scr_CastString, more often to the longest string."""
    good = cast(mu)
    if good and state["rnd"].random() < 0.5:
        state["m"].program_write(argument(mu, 1), struct.pack("<iI", 2, state["rnd"].choice((11, 11, 0))))
    return good


def sprintf(mu):
    got = dvars.formatted(mu, 1)
    record(b"sprintf", got)
    state["m"].program_write(argument(mu, 0), b"1.25\0")
    return 4


# the two that drop a value's reference, told apart by what they take
DROP = "?RemoveRefToValue@@YAXW4scriptInstance_t@@HI@Z"
DROP_POINTED = "?RemoveRefToValue@@YAXW4scriptInstance_t@@PEAUVariableValue@@@Z"


def dropped(mu):
    """The value is on the caller's stack."""
    record(b"drop pointed", argument(mu, 0) & 0xFFFFFFFF, bytes(mu.mem_read(argument(mu, 1), 8)))


# Seven of the lowest bits: the values a script's type can have
NEW = some(0x41, 0x42, 0x43)
FAKES = {
    "va": va, "sprintf": sprintf, "Scr_ErrorInternal": error, "Sys_Error": fatal(b"Sys_Error"), "Com_Error": fatal(b"Com_Error"),
    "Scr_SetErrorMessage": lambda mu: record(b"message", argument(mu, 0) & 0xFFFFFFFF, text(mu, argument(mu, 1))),
    DROP: called(b"drop", *"iii"), DROP_POINTED: dropped, "AddRefToValue": called(b"add", *"iii"),
    "AllocVariable": alloc_variable, "AllocChildVariable": alloc_child,
    "GetNewVariableIndexInternal3": called(b"new3", *"iiiqi", result=NEW), "GetNewVariableIndexInternal2": called(b"new2", *"iiiqi", result=NEW),
    "GetNewVariableIndexReverseInternal": called(b"newlast", *"iii", result=NEW),
    "FindVariable": called(b"find", *"iii", result=some(0, 5, 9, 33)), "GetVariable": called(b"get", *"iii", result=some(5, 9, 33)),
    "RemoveVariableValue": called(b"remove", *"iii"), "ClearObject": called(b"clear", *"ii"),
    "ClearObjectInternal": called(b"clear inside", *"ii"), "FreeChildValuePart1": called(b"free part 1", *"iqiq"),
    "FreeChildValue": called(b"free child", *"iqi"), "RemoveRefToObject": called(b"drop object", *"ii"),
    "SL_ShutdownSystem": called(b"shutdown", "i"), "SL_GetLowercaseStringOfSize": called(b"lowercase", *"sii", result=some(1, 5, 11)),
    "Scr_LoadAnimTreeAtIndex": called(b"load tree", *"iiqib"[:4]),
    "Scr_UsingTreeInternal": lambda mu: (record(b"using", argument(mu, 0) & 0xFFFFFFFF, text(mu, argument(mu, 1)), argument(mu, 3) & 0xFFFFFFFF),
                                         state["rnd"].choice((3, 77)))[1],
    "Scr_EmitAnimationInternal": called(b"emit", *"iqii"),
    "SL_GetStringOfSize": called(b"string", *"sii", result=some(1, 5, 11)), "SL_FreeString": called(b"free string", *"iqi"),
    "SL_GetStringForInt": called(b"int string", "i", result=some(1, 5)), "SL_GetStringForVector": called(b"vector string", "q", result=some(1, 5)),
    "MT_AllocIndex": called(b"node", "i", result=some(50, 51, 0x10034)), "MT_FreeIndex": called(b"free node", *"ii"),
    "Store_ScriptPointerIndex": called(b"index", "q", result=some(1, 77)),
    "Scr_CastString": cast, "Scr_CastDebugString": cast, "Scr_FreeThread": lambda mu: record(b"thread", argument(mu, 0) & 0xFFFFFFFF, argument(mu, 1) & 0xFFFF),
    "Scr_DumpScriptVariables": called(b"dump", "i"), "Scr_ClearOutParams": called(b"clear out", "i"),
    "Scr_AddConstString": called(b"const", *"ii"), "Scr_AddVectorValue": lambda mu: record(b"vector", argument(mu, 0) & 0xFFFFFFFF, bytes(mu.mem_read(argument(mu, 1), 12))),
    "SetEntityFieldValue": called(b"field", *"iiiiiq", result=some(0, 1)), "SetVariableEntityFieldValue": called(b"entity field", *"iiiq"),
    "Scr_GetVariableFieldIndex": called(b"field index", *"iii", result=some(0, 5, 9)), "XAnimGetAnimDebugName": called(b"anim", *"qi", result=lambda mu: MISC + 0x40),
    "VM_Execute": called(b"execute", *"iiqi", result=some(1, 0x12345)), "VM_Resume": called(b"resume", *"ii"), "VM_Notify": called(b"notify", *"iiiq"),
    dvars.FIND_HASH: called(b"dvar", "i", result=some(MISC + 0x100, MISC + 0x100, 0)),
    dvars.FIND_NAME: called(b"dvar name", "s", result=some(MISC + 0x100, MISC + 0x100, 0)),
    "DB_FindXAssetHeader": called(b"asset", *"isbi", result=some(0, MISC + 0x200, MISC + 0x200)),
}


def runtime_error(mu):
    # the third argument, the original leaves as it was: an index RuntimeError has no use for
    record(b"runtime", argument(mu, 0) & 0xFFFFFFFF, argument(mu, 1), text(mu, argument(mu, 3)), text(mu, argument(mu, 4)))


def lock(m, mu):
    record(b"lock", argument(mu, 0))
    mu.reg_write(X.UC_X86_REG_RAX, 0 if state["rnd"].random() < 0.88 else 3)


def unlock(m, mu):
    record(b"unlock", argument(mu, 0))
    mu.reg_write(X.UC_X86_REG_RAX, 0)


def ends(name):
    def run(m, mu):
        record(name, argument(mu, 0), argument(mu, 1) & 0xFFFFFFFF if name == b"longjmp" else 0)
        mu.reg_write(X.UC_X86_REG_RAX, 0)
        m.end_call()
    return run


def clock(m, mu):
    record(b"time")
    mu.reg_write(X.UC_X86_REG_RAX, 9000 + 7 * state["n"])


IMPORTS = {"msvcp140.dll!_Mtx_lock": (lock, 1), "msvcp140.dll!_Mtx_unlock": (unlock, 1),
           "msvcp140.dll!?_Throw_C_error@std@@YAXH@Z": (ends(b"throw"), 1), "vcruntime140.dll!longjmp": (ends(b"longjmp"), 2),
           "winmm.dll!timeGetTime": (clock, 0), "api-ms-win-crt-string-l1-1-0.dll!tolower": (tolower, 1)}
VALUE = STACK + 0x900 + 8 * 4


def script(name, args, ret="void", seeds=300, kinds=VALUES, more=None, returns=False, free=False, keep=(), fakes=None):
    """returns: an error may come back to the function."""
    def setup(w, rnd):
        world(w, rnd, kinds, free)
        state["finish"] = not returns
        w.write(MISC, b"an earlier error\0")
        w.write(MISC + 0x40, b"an animation\0")
        w.write(MISC + 0x100, struct.pack("<QQIII4x3f", 0, 0, 0, 0, rnd.choice((4, 4, 4, 2)), 1.5, -2.0, 7.25))
        w.write(MISC + 0x200, struct.pack("<QQQ", 0, 5, MISC))
        w.u32(at(0x14449E974), rnd.randrange(2))
        w.u32(at(0x1421E448C), 7777)
        if more:
            more(w, rnd)
    scoped = name.split("@@")[0].strip("?")
    used = {k: f for k, f in FAKES.items() if k != name and k not in keep and k != scoped}
    return one(name, seeds, setup, lambda rnd: [rnd.randrange(2), *(a(rnd) for a in args)], ret, dict(used, **(fakes or {})), imports=IMPORTS)


small = lambda rnd: rnd.randrange(1, 40)
name = lambda rnd: rnd.choice((0, 5, 0xFFFF, 0x10000, 0x10007, 0x17FFF, 0x18000, 0x800000, 0x7FFFFF, 0x800009, 0x123456))
value = lambda rnd: ("q", VALUE)
index = lambda rnd: rnd.randrange(6)
constant = lambda x: lambda rnd: x


def errors(w, rnd):
    for inst in (0, 1):
        w.write(at(0x14226B580) + 0x30 + 0x48 * inst, bytes([rnd.choice((0, 0, 0, 1))]))
        w.write(at(0x14248C770) + 0x2020 * inst + 0x18, struct.pack("<i", rnd.randrange(2)))
        w.u32(at(0x1424239E0) + 4 * inst, rnd.randrange(33))
        w.u64(at(0x1424239A0) + 0x20 * inst, 0x1234 + inst)


def vector(w, rnd):
    w.write(MISC + 0x300, struct.pack("<3f", *(rnd.choice(FLOATS + (2.0, 3.0, 4.0, 5.0)) for _ in "xyz")))


# ---- objects with children that share buckets
NAMES = (5, 0x10007, 0x800009, 0x17FFF, 0x18000, 0x123456)


def make_family(rnd):
    """Objects 1 to 6, some arrays, with up to four children each. An object's names are the next one's and 101, so that
    their children are in the same buckets. What to write, and (object, child, name) of each child."""
    index, chains, writes, family = 1, {}, [], []
    for parent in range(1, 9):
        count = rnd.randrange(5) if parent < 7 else 0
        children = list(range(index, index + count))
        names = rnd.sample(NAMES, count)
        kind = rnd.choice((0x14, 0x15))
        writes.append((OBJECTPOOL + 8 * parent, struct.pack("<HHI", rnd.randrange(3), rnd.randrange(1, 9),
                                                            rnd.randrange(6) << 8 | kind | (0x80 if count else 0))))
        writes.append((CHILDREN + 8 * parent, struct.pack("<II", children[0] if count else 0, children[-1] if count else 0)))
        for i, child in enumerate(children):
            full = names[i] + 101 * (6 - parent)
            chains.setdefault(parent * 101 + full & 0x1FFFF, []).append(child)
            kind = rnd.choice((1, 2, 4, 6, 7))
            writes.append((CHILDPOOL + 0x1C * child, struct.pack(
                "<IIIBBHIII", payload(rnd, kind), 0, 0, kind, full & 0xFF, 0, parent << 16 | full >> 8,
                children[i + 1] if i + 1 < count else 0, children[i - 1] if i else 0)))
            family.append((parent, child, full))
        index += count
    for bucket, chain in chains.items():
        rnd.shuffle(chain)
        writes.append((BUCKETS + 4 * bucket, struct.pack("<I", chain[0])))
        for one_child, following in zip(chain, chain[1:] + [0]):
            writes.append((CHILDPOOL + 0x1C * one_child + 8, struct.pack("<I", following)))
    writes.append((CHILDPOOL, struct.pack("<II", 44, 40)))
    return writes, family


def canonical(w, rnd):
    names = rnd.choice(((), (b"axis",), (b"allies", b"axis", b"none"), (b"none", b"allies", b"axis")))
    w.write(at(0x142269D0C), struct.pack("<I", rnd.choice((len(names) + 1,) * 5 + (0, 13500)) if names else 1))
    w.write(at(0x142409300), struct.pack("<Q", MISC) * 8)
    for i, one_name in enumerate(names):
        w.u64(at(0x142409300) + 8 * (i + 1), w.cstr(one_name.decode()))
    if struct.unpack("<I", w.m.mu.mem_read(at(0x142269D0C), 4))[0] == 13500:  # full of one other name
        w.write(at(0x142409300), struct.pack("<Q", MISC) * 13500)


def compiled(w, rnd):
    for inst in (0, 1):
        w.write(at(0x14226B580) + 0x48 * inst, struct.pack("<7I", *(rnd.randrange(1, 40) for _ in range(7))) + bytes(20) + b"\1\1")


def trees(w, rnd):
    for inst in (0, 1):
        w.write(at(0x14226A540) + 0x820 * inst + 0x810, struct.pack("<II", rnd.randrange(4), rnd.randrange(4)))


CASES = [
    # the variables
    script("AllocChildVariable", [lambda rnd: ("q", MISC + 0x400)], "uint64", free=True, returns=True),
    script("AllocVariable", [lambda rnd: ("q", MISC + 0x400)], "uint64", free=True, returns=True),
    script("GetNewVariableIndexInternal3", [small, name, lambda rnd: ("q", BUCKETS + 0x40), lambda rnd: rnd.getrandbits(32)], "uint"),
    script("GetNewVariableIndexInternal2", [small, name, lambda rnd: ("q", BUCKETS + 0x40), lambda rnd: rnd.getrandbits(32)], "uint"),
    script("FreeChildValue", [lambda rnd: ("q", CHILDPOOL + 0x1C * 45), constant(45)]),
    script("Scr_NewTempObject", [], "uint", fakes={DROP: lambda mu: (FAKES[DROP](mu), again())[0]}),
    script("Scr_SetClassMap", [lambda rnd: rnd.randrange(4)]),
    script("Scr_GetEntityId", [lambda rnd: rnd.randrange(0x400), lambda rnd: rnd.randrange(4), lambda rnd: rnd.randrange(4)], "uint"),
    script("Scr_GetVariableFieldIndex", [small, name], "uint", returns=True),
    script("SetVariableEntityFieldValue", [small, name, value]),
    script("CopyArray", [small, small]),
    script(DROP, [lambda rnd: 0, lambda rnd: 0]),
    script("Scr_EvalSizeValue", [value], returns=True, kinds=VALUES + (2,) * 12),
    script("Scr_CastString", [value], "bool"),
    script("Scr_CastDebugString", [value]),
    script("Scr_UnmatchingTypesError", [value, lambda rnd: ("q", VALUE + 8)], returns=True),
    # the machine
    script("Scr_ErrorInternal", [], more=errors, seeds=500, fakes={"RuntimeError": runtime_error}),
    script("Scr_AddTeam", [lambda rnd: rnd.randrange(-1, 12)], returns=True),
    script("Scr_GetDvarVector", [value]),
    script("Scr_NotifyId", [lambda rnd: 0, lambda rnd: rnd.randrange(3), small, lambda rnd: rnd.randrange(5)]),
    script("Scr_ExecThread", [lambda rnd: ("q", MISC + 0x500), lambda rnd: rnd.randrange(5)], "ushort"),
    script("Scr_FreeThread", [small], seeds=600, keep=("RemoveRefToObject",)),
    script("VM_SetTime", []),
    script("Scr_GetAnim", [index, lambda rnd: 0], "uint64"),
    script("Scr_GetAnimTree", [index, lambda rnd: rnd.randrange(2)], "uint64", returns=True, kinds=(7, 7, 7, 7, 1, 2, 4)),
    script("Scr_GetConstLowercaseString", [index], "uint", returns=True, fakes={"Scr_CastString": cast_long}),
    script("Scr_GetVector", [index, lambda rnd: ("q", MISC + 0x600)], returns=True, kinds=VALUES + (4,) * 12),
    script("Scr_GetFunc", [index], "uint64", returns=True, kinds=VALUES + (0xA,) * 12),
    script("Scr_GetEntityRef", [index], "uint64", kinds=VALUES + (1,) * 12),
    script("Scr_AddVectorValue", [lambda rnd: ("q", MISC + 0x300)], more=vector),
    script("Scr_AddVector", [lambda rnd: ("q", MISC + 0x300)], more=vector),
    script("Scr_SetStructField", [small, name]),
    # one by one, in buckets that hold several objects' children
    script("FindVariable", [lambda rnd: rnd.randrange(1, 7), lambda rnd: 0], "uint", seeds=400),
    script("GetVariable", [lambda rnd: rnd.randrange(1, 7), lambda rnd: 0], "uint", seeds=400),
    script("GetNewVariableIndexReverseInternal", [lambda rnd: rnd.randrange(1, 7), name], "uint",
           fakes={"GetNewVariableIndexInternal3": called(b"new3", *"iiiqi", result=some(50, 51))}),
    script("FreeChildValuePart1", [lambda rnd: 0, lambda rnd: 0, lambda rnd: 0], seeds=400),
    script("RemoveVariableValue", [lambda rnd: 0, lambda rnd: 0], seeds=400),
    script("ClearObjectInternal", [lambda rnd: rnd.randrange(1, 9)], keep=("FreeChildValue",)),
    script("ClearObject", [small], fakes={"ClearObjectInternal": lambda mu: cleared(mu)}),
    script("AddRefToValue", [lambda rnd: 0, lambda rnd: 0]),
    script(DROP_POINTED, [value], keep=(DROP,)),
    script("FindEntityId", [lambda rnd: rnd.randrange(0x400), lambda rnd: rnd.randrange(4), lambda rnd: rnd.randrange(4)], "uint"),
    script("Scr_GetOffset", [lambda rnd: rnd.randrange(4), lambda rnd: rnd.choice((b"axis\0", b"axi\0", b"allies\0", b"\0", b"none\0", b"new\0"))],
           more=canonical, ret="int"),
    script("Scr_EndLoadScripts", [], more=compiled),
    script("Scr_PrecacheAnimTrees", [lambda rnd: ("q", 0x1234), lambda rnd: rnd.randrange(2), lambda rnd: rnd.randrange(2)], more=trees),
    script("Scr_FindAnim", [lambda rnd: b"tree\0", lambda rnd: rnd.choice((b"Anim\0", b"\0", b"a_longer_name\0")), lambda rnd: ("q", MISC + 0x600),
                            lambda rnd: rnd.randrange(2)]),
    dvars.one("Scr_GetSourceFile_FastFile", 40, lambda w, rnd: (world(w, rnd), w.write(MISC + 0x200, struct.pack("<QQQ", 0, 5, MISC))),
              lambda rnd: [("q", dvars.NAMES + 0x100 * rnd.randrange(8))], "uint64", {k: FAKES[k] for k in ("DB_FindXAssetHeader", "Com_Error")}),
]


def cleared(mu):
    """ClearObjectInternal, which may drop a reference the object had to itself."""
    record(b"clear inside", argument(mu, 0) & 0xFFFFFFFF, argument(mu, 1) & 0xFFFFFFFF)
    if state["rnd"].random() < 0.5:
        at_ = OBJECTPOOL + 8 * (argument(mu, 1) & 0xFFFFFFFF)
        count = struct.unpack("<H", bytes(mu.mem_read(at_, 2)))[0]
        if count:
            state["m"].program_write(at_, struct.pack("<H", 0))


def again():
    """Dropping a value may run into the same variable: its type is read again after it."""
    if state["rnd"].random() < 0.3:
        temp = struct.unpack("<I", state["m"].mu.mem_read(VARPUB + 0x38, 4))[0]
        state["m"].program_write(VARPUB + 0x38, struct.pack("<I", temp ^ 1))


# every kind of value, by its own number
for case_ in CASES:
    if case_["name"] in (DROP, "AddRefToValue"):
        for i, inp in enumerate(case_["inputs"]):
            rnd = random.Random(i)
            kind = VALUES[i % len(VALUES)]
            inp["args"][1:] = [kind, payload(rnd, kind)]

def missing_name(rnd):
    return rnd.randrange(1, 7), 50, NAMES[rnd.randrange(6)] + 101 * rnd.randrange(6)


FAMILY = {"FindVariable": lambda child, inst: [child[0], child[2]], "GetVariable": lambda child, inst: [child[0], child[2]],
          "FreeChildValuePart1": lambda child, inst: [("q", CHILDPOOL + 0x1C * child[1]), child[1], ("q", OBJECTPOOL + 8 * child[0])],
          "RemoveVariableValue": lambda child, inst: [child[0], child[1]], "ClearObjectInternal": None,
          "GetNewVariableIndexReverseInternal": None}
for case_ in CASES:
    if case_["name"] not in FAMILY:
        continue
    for i, inp in enumerate(case_["inputs"]):
        rnd = random.Random(f"family {i}")
        writes, family = make_family(rnd)
        while not family:
            writes, family = make_family(rnd)
        pick = FAMILY[case_["name"]]
        if pick:
            searches = case_["name"] in ("FindVariable", "GetVariable")
            inp["args"][1:] = pick(missing_name(rnd) if searches and rnd.random() < 0.3 else rnd.choice(family), 0)

        def run(w, setup=inp["setup"], writes=writes):
            setup(w)
            for address, data in writes:
                w.write(address, data)
        inp["setup"] = run


for _case in CASES:  # some of the globals above are only identified in Store MP
    _case["builds"] = ["t6mp_msstore"]
