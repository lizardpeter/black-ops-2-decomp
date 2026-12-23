"""P0018, P0020 and P0169: dvar registration with the enhanced build's settings (Store builds).

Dvar_RegisterNew and Dvar_Reregister are run in the original and the enhanced build on the same dvar state; every byte
they write to the exe's globals, and every call they make, is compared. The enhanced run differs only where the
patches say: cg_fov and cg_fovScale (any letter case) lose DVAR_CHEAT (0x80) and gain DVAR_ARCHIVE (1) on every
registration, and so aren't put back to their default while cheats are off and are saved; r_vsync (bool) defaults to
false cg_fovScale (float) to 1.6 and cl_connectionAttempts (int) to 40, as the new dvar's current, latched and reset
values, or as the default Dvar_MakeExplicitType gets for a dvar a config file
made first. Other names, and the same names with another type, register exactly as in the original.
"""
import struct

from unicorn import x86_const as x86

PATCH = "P0018, P0020, P0169"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
DVAR_CHEAT, DVAR_ARCHIVE = 0x80, 0x1
STRING_IDS = 0x31000000  # the fake string table: id n is at mt_buffer + 4 + 24 n
F = lambda x: struct.pack("<f", x)
STATE = {}


def addresses(ctx):
    import symbols
    a = {n: symbols.resolve(ctx.build, n)[0] for n in (
        "g_dvarCount", "s_dvarPool", "s_dvarHashTable", "scrMemTreePub", "dvar_cheats", "SL_GetStringOfSize",
        "FreeString", "Dvar_ValueToString", "Dvar_AssignResetStringValue", "Dvar_MakeExplicitType",
        "Dvar_SetVariant", "Dvar_SetLatchedValue")}
    return a


def fakes(a):
    def record(kind, nargs):
        def fake(mu):
            regs = [mu.reg_read(r) for r in (x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8,
                                             x86.UC_X86_REG_R9)]
            sp = mu.reg_read(x86.UC_X86_REG_RSP)
            regs += list(struct.unpack("<2Q", bytes(mu.mem_read(sp + 0x28, 16))))
            args = regs[:nargs]
            if kind == "explicit":  # (dvar, -, type, flags, &reset, &domain): the name argument is unused
                args = [args[0], args[2] & 0xFFFFFFFF, args[3] & 0xFFFFFFFF, bytes(mu.mem_read(args[4], 16)),
                        bytes(mu.mem_read(args[5], 16))]
            elif kind in ("set", "latched"):  # (dvar, &value[, source])
                args = [args[0], bytes(mu.mem_read(args[1], 16))] + [x & 0xFFFFFFFF for x in args[2:]]
            elif kind == "sl":
                args = [bytes(mu.mem_read(args[0], 32)).split(b"\0")[0], args[1], args[2]]
            STATE["calls"].append((kind, *args))
            return {"sl": 7, "tostring": a["scrMemTreePub"] - 0x100}.get(kind, 0)
        return fake
    return {a["SL_GetStringOfSize"]: record("sl", 3), a["FreeString"]: record("free", 1),
            a["Dvar_ValueToString"]: record("tostring", 2), a["Dvar_AssignResetStringValue"]: record("assign", 3),
            a["Dvar_MakeExplicitType"]: record("explicit", 6), a["Dvar_SetVariant"]: record("set", 3),
            a["Dvar_SetLatchedValue"]: record("latched", 2)}


def tolower(m, mu):
    c = mu.reg_read(x86.UC_X86_REG_RCX) & 0xFFFFFFFF
    mu.reg_write(x86.UC_X86_REG_RAX, c + 32 if 65 <= c <= 90 else c)


def run(ctx, a, va, args, setup):
    STATE["calls"] = []
    ctx.imports({"api-ms-win-crt-string-l1-1-0.dll!tolower": (tolower, 0)})
    seen = fakes(a)
    seen[ctx.enhanced("Dvar_SetVariant")] = seen[a["Dvar_SetVariant"]]  # the DLL calls its own (P0132)
    got = ctx.m.call(va, args, "uint64", setup=setup, fakes=seen)
    assert not isinstance(got[0], str), got[0]
    return got[0], got[2], STATE["calls"]


def setup_new(a):
    def s(w):
        w.write(a["scrMemTreePub"], struct.pack("<Q", STRING_IDS))
    return s


def pool(a, field):
    return a["s_dvarPool"] + {"flags": 0x14, "current": 0x20, "latched": 0x30, "reset": 0x40}[field]


def register_new(ctx, a, which, name, type_, flags, value):
    va = (ctx.original if which == "orig" else ctx.enhanced)("Dvar_RegisterNew")
    return run(ctx, a, va, [name + b"\0", type_, flags, value.ljust(16, b"\x5a"), bytes(range(16)), b"desc\0"],
               setup_new(a))


def expect(writes, a, flags=None, value=None):
    """The original's writes with the patched flags and value bytes put in."""
    w = dict(writes)
    if flags is not None:
        for i, b in enumerate(struct.pack("<I", flags)):
            w[pool(a, "flags") + i] = bytes([b])
    if value is not None:
        for field in ("current", "latched", "reset"):
            for i, b in enumerate(value):
                w[pool(a, field) + i] = bytes([b])
    return w


NEW_CASES = [  # name, type, original value, enhanced value or None, unlocked
    (b"r_vsync", 1, b"\x01", b"\x00", False),
    (b"R_VSYNC", 1, b"\x01", b"\x00", False),
    (b"cg_fovScale", 2, F(1.0), F(1.6), True),
    (b"CG_FOVSCALE", 2, F(0.5), F(1.6), True),
    (b"cg_fov", 2, F(65.0), None, True),
    (b"Cg_Fov", 2, F(80.0), None, True),
    (b"r_vsync", 6, b"\x01\0\0\0", None, False),      # another type: untouched
    (b"cg_fovScaleX", 2, F(1.0), None, False),
    (b"cg_fo", 2, F(1.0), None, False),
    (b"r_vsync_", 1, b"\x01", None, False),
    (b"cl_connectionAttempts", 6, b"\x0a\0\0\0", b"\x28\0\0\0", False),
    (b"cl_connectionAttempts", 2, F(10.0), None, False),
    (b"com_maxfps", 6, b"\x55\0\0\0", None, False),
]


def check_new_dvars(ctx):
    a = addresses(ctx)
    for name, type_, value, new_value, unlocked in NEW_CASES:
        for flags in (0, 0x1, DVAR_CHEAT, 0x4080, 0x4001, 0xFFFFFFFF):
            want_r, want_w, want_c = register_new(ctx, a, "orig", name, type_, flags, value)
            got_r, got_w, got_c = register_new(ctx, a, "enh", name, type_, flags, value)
            assert got_r == want_r and got_c == want_c, (name, flags, got_c, want_c)
            w = expect(want_w, a, (flags & ~DVAR_CHEAT) | DVAR_ARCHIVE if unlocked else None, new_value)
            diff = sorted(k for k in set(w) | set(got_w) if w.get(k) != got_w.get(k))
            assert not diff, f"{name} type {type_} flags {flags:#x}: bytes differ at {[hex(d) for d in diff[:8]]}"


def setup_existing(a, flags, type_, value, cheats_enabled):
    """Dvar 0 of the pool already registered (or made by a config file, flags 1<<14), and dvar 1 as sv_cheats."""
    def s(w):
        w.write(a["scrMemTreePub"], struct.pack("<Q", STRING_IDS))
        d = a["s_dvarPool"]
        w.write(d + 0x14, struct.pack("<II", flags, type_))
        for field in ("current", "latched", "reset"):
            w.write(pool(a, field), value.ljust(16, b"\0"))
        cheats = d + 0x68
        w.write(cheats + 0x18, struct.pack("<I", 1))
        w.write(cheats + 0x20, bytes([cheats_enabled]))
        w.write(a["dvar_cheats"], struct.pack("<Q", cheats))
        w.write(a["g_dvarCount"], struct.pack("<i", 2))
    return s


def reregister(ctx, a, which, name, type_, flags, value, existing):
    va = (ctx.original if which == "orig" else ctx.enhanced)("Dvar_Reregister")
    return run(ctx, a, va, [a["s_dvarPool"], name + b"\0", type_, flags, value.ljust(16, b"\x5a"), bytes(range(16)),
                            b"desc\0"], setup_existing(a, *existing))


def check_reregistered_dvars(ctx):
    a = addresses(ctx)
    for name, type_, value, new_value, unlocked in NEW_CASES:
        for old_flags in (0, 0x1, DVAR_CHEAT, 0x4000, 0x4080):
            for flags in (0, DVAR_CHEAT, 0x81, 0x20):
                for cheats in (0, 1):
                    existing = (old_flags, 8 if old_flags & 0x4000 else type_, value, cheats)
                    want_r, want_w, want_c = reregister(ctx, a, "orig", name, type_, flags, value, existing)
                    got_r, got_w, got_c = reregister(ctx, a, "enh", name, type_, flags, value, existing)
                    tag = f"{name} type {type_} old {old_flags:#x} flags {flags:#x} cheats {cheats}"
                    # the expected run: the original given the patched flags and default
                    eflags = (flags & ~DVAR_CHEAT) | DVAR_ARCHIVE if unlocked else flags
                    evalue = new_value or value
                    exp_r, exp_w, exp_c = reregister(ctx, a, "orig", name, type_, eflags, evalue, existing)
                    # Dvar_Reregister returns nothing: RAX is whatever was left in it
                    assert got_c == exp_c, f"{tag}: {got_c} != {exp_c}"
                    assert got_w == exp_w, f"{tag}: writes differ"
                    if not unlocked and not new_value:
                        assert (got_w, got_c) == (want_w, want_c), f"{tag}: unchanged dvar changed"
                    if unlocked and not (old_flags & DVAR_CHEAT):
                        # the cheat reset is Dvar_SetVariant(reset) then Dvar_SetLatchedValue(reset)
                        assert not any(c[0] == "latched" for c in got_c), f"{tag}: reset by the cheat rule"


CHECKS = [check_new_dvars, check_reregistered_dvars]
