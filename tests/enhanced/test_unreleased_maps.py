"""What the unreleased Zombies maps need of the engine: P0152 (their files count for more than patch_zm), P0153 (an
attachment whose other weapon is missing has none) and P0154 (1 GB for the maps' data).

P0152: DB_GetZonePriority against the original for every flag, with no zones, an official game's, and the pack loaded
earlier: the same. While the pack's zone is the last loaded its flag (0x80) ranks above patch_zm's, and while one of
the nine maps is loaded the maps' (0x8000) does.

P0153: BG_SetupWeaponAlts against the original on weapons of random attachments, with every other weapon there: the
same memory and calls. With some missing, where the original ends the game: the weapon as if those attachments had no
name for one. A variant's own missing alternate weapon ends the game in both.

P0154: PMem_Enlarge on the block as WinMain leaves it, on one already used, and with no memory to be had."""
import random
import struct

import symbols

from unicorn import x86_const as x86

BUILDS = ["t6zm_msstore"]
PATCH = "P0152"
FLAGS = [0, 3, 0x80000000] + [1 << i for i in range(31)]
PATCH_PRIORITY = 0x41
MAPS = ["zm_prototype", "zm_asylum", "zm_sumpf", "zm_factory", "zm_theater", "zm_pentagon", "zm_cosmodrome",
        "zm_temple", "zm_moon"]


def data(ctx, name):
    return symbols.resolve(ctx.build, name)[0]


def priorities(ctx, function, zones):
    def setup(w):
        for i, (name, flags) in enumerate(zones, 1):
            w.write(data(ctx, "g_zoneNames") + 0x4C * i, struct.pack("<64sIII", name.encode(), flags, 0, 3))
            w.write(data(ctx, "g_zones") + 0x88 * (i - 1), struct.pack("<HxxI", i, flags))
        w.u32(data(ctx, "g_zoneCount"), len(zones))
    out = {}
    for flag in FLAGS:
        got = ctx.m.call(function, [flag], "int", setup)
        assert not isinstance(got[0], str), got[0]
        out[flag] = got[0]
    return out


def check_zone_priorities(ctx):
    original, enhanced = ctx.original("DB_GetZonePriority"), ctx.enhanced("DB_GetZonePriority")
    game = [("code_post_gfx_zm", 1), ("patch_zm", 2), ("common_zm", 0x80)]
    pack = game + [("dlc5_load_zm", 0x80)]
    want = priorities(ctx, original, [])
    assert want[2] == PATCH_PRIORITY and want[0x80] < want[0x8000] < want[2], want
    for zones in ([], game, game + [("dlc4_load_zm", 0x80)], game + [("zm_transit", 0x8000)],
                  pack + [("zm_tomb", 0x8000)], pack + [("dlc4_load_zm", 0x80)]):
        assert priorities(ctx, original, zones) == want
        assert priorities(ctx, enhanced, zones) == want, zones
    got = priorities(ctx, enhanced, pack)
    assert got[0x80] > PATCH_PRIORITY and got == {**want, 0x80: got[0x80]}, got
    # Prefix collisions, short names, case changes and suffixed map variants must
    # not inherit the priority of the selected candidate.
    for name in ("", "z", "zm", "zm_", "zm_p", "zm_t", "zm_pr", "zm_th", "zm_Moon", "zm_moon_load",
                 "zm_pentagon2", "zm_theatre", "zm_temples", "mp_moon", "zm_prototyp"):
        assert priorities(ctx, enhanced, game + [(name, 0x8000)]) == want, name
    for name in MAPS:
        got = priorities(ctx, enhanced, pack + [(name, 0x8000)])
        assert got[0x8000] > PATCH_PRIORITY and got == {**want, 0x8000: got[0x8000]}, (name, got)
        assert priorities(ctx, enhanced, pack + [(name, 0xC0008000)]) == got, name


WEAPONS, UNIQUES = 8, 95
VARIANT, WEAPDEF, UNIQUE = 0x328, 0x60, 0x100
DUAL_OPTIC, ALT_MODE = 0xB, 3


def setup_alts(ctx, function, attachments, own="", mode=0, missing=()):
    """The weapons' memory after BG_SetupWeaponAlts for weapon 1, the calls it makes, and whether it ended the game.
    attachments: index -> (type, name of the other weapon, "" for none)."""
    names = {f"alt{i}": i for i in range(2, WEAPONS)}
    at, calls = {}, []

    def text(mu, register):
        return ctx.m.read_cstr(mu.reg_read(register)).decode()

    def for_name(mu):
        name = text(mu, x86.UC_X86_REG_RCX)
        calls.append(name)
        return 0 if name in missing else names[name]

    def error(mu):
        calls.append("error")
        ctx.m.end_call()

    def setup(w):
        empty = w.cstr("")
        at["variants"] = w.alloc(bytes(VARIANT * WEAPONS))
        at["defs"] = w.alloc(bytes(WEAPDEF * WEAPONS))
        at["uniques"] = w.alloc(bytes(UNIQUE * UNIQUES))
        at["table"] = w.alloc(bytes(8 * UNIQUES))
        for i in range(1, WEAPONS):
            variant, weapon = at["variants"] + VARIANT * i, at["defs"] + WEAPDEF * i
            w.ptr(data(ctx, "bg_weaponVariantDefs") + 8 * i, variant)
            for offset, value in ((0x10, weapon), (0x30, at["defs"]), (0x38, at["table"]), (0x20, empty)):
                w.m.mu.mem_write(variant + offset, struct.pack("<Q", value))
            w.m.mu.mem_write(variant + 0x208, b"\xCC\xCC\0\0")
            w.m.mu.mem_write(weapon + 0x58, struct.pack("<Q", w.cstr(f"parent{i}") if i % 2 else 0))
        w.m.mu.mem_write(at["defs"] + WEAPDEF + 0x44, struct.pack("<I", mode))
        w.m.mu.mem_write(at["variants"] + VARIANT + 0x20, struct.pack("<Q", w.cstr(own)))
        for i, (kind, name) in attachments.items():
            unique = at["uniques"] + UNIQUE * i
            w.m.mu.mem_write(unique, b"\xDD" * UNIQUE)
            w.m.mu.mem_write(unique + 8, struct.pack("<I", kind))
            w.m.mu.mem_write(unique + 0x18, struct.pack("<Q", w.cstr(name)))
            w.m.mu.mem_write(at["table"] + 8 * i, struct.pack("<Q", unique))
    got = ctx.m.call(function, [1, 0], "void", setup, ctx.hooks({
        "BG_GetWeaponForName": for_name, "BG_GetWeaponName": lambda mu: mu.reg_read(x86.UC_X86_REG_RDX),
        "BG_UnlockablesGetItemIndexFromName": lambda mu: calls.append(text(mu, x86.UC_X86_REG_RCX)) or 77,
        "Com_Error": error}))
    if calls[-1:] != ["error"]:
        assert not isinstance(got[0], str), got[0]
    memory = [bytes(ctx.m.mu.mem_read(at[k], n)) for k, n in
              (("variants", VARIANT * WEAPONS), ("defs", WEAPDEF * WEAPONS), ("uniques", UNIQUE * UNIQUES))]
    return memory, calls


def check_missing_alternate_weapons(ctx):
    original, enhanced = ctx.original("BG_SetupWeaponAlts"), ctx.enhanced("BG_SetupWeaponAlts")
    rnd = random.Random(153)
    ended = 0
    for n in range(40):
        attachments = {i: (rnd.choice((1, 5, DUAL_OPTIC)), rnd.choice(("", f"alt{rnd.randrange(2, WEAPONS)}")))
                       for i in rnd.sample(range(UNIQUES), rnd.randrange(0, 9))}
        own, mode = rnd.choice(("", "alt3")), rnd.choice((0, 0, ALT_MODE))
        want = setup_alts(ctx, original, attachments, own, mode)
        got = setup_alts(ctx, enhanced, attachments, own, mode)
        assert "error" not in want[1] and got == want, (n, want[1], got[1])

        missing = {f"alt{i}" for i in rnd.sample(range(4, WEAPONS), 2)}
        lacks = [i for i, (_, name) in attachments.items() if name in missing]
        if mode == ALT_MODE or not lacks:
            continue
        assert setup_alts(ctx, original, attachments, own, mode, missing)[1][-1] == "error"
        ended += 1
        got = setup_alts(ctx, enhanced, attachments, own, mode, missing)
        # as if they named none, apart from the names' own places
        without = {i: (kind, "" if i in lacks else name) for i, (kind, name) in attachments.items()}
        want = setup_alts(ctx, original, without, own, mode)
        assert [c for c in got[1] if c not in missing] == want[1], (n, got[1], want[1])

        def values(memory):
            uniques = [memory[2][UNIQUE * i + 0x20:UNIQUE * (i + 1)] for i in range(UNIQUES)]
            return [memory[0][VARIANT * i + 0x208:][:4] for i in range(WEAPONS)], \
                [memory[0][VARIANT * i:][:0xC] for i in range(WEAPONS)], [memory[1][WEAPDEF * i:][:0x58]
                                                                       for i in range(WEAPONS)], uniques
        assert values(got[0]) == values(want[0]), n
    assert ended > 5, ended
    for function in (original, enhanced):
        assert setup_alts(ctx, function, {}, "alt4", 0, {"alt4"})[1] == ["alt4", "error"]


OLD, NEW, HALF, FULL = 0x7000000000, 0x7100000000, 0x20000000, 0x40000000


def enlarge(ctx, buf=OLD, first=(0, 0), second=(0, HALF), size=HALF, memory=True):
    g_mem, calls = data(ctx, "g_mem"), []

    def pack(buf, first, second, size):
        prim = [struct.pack("<QII", 0, *p) + bytes(0x500) for p in (first, second)]
        return struct.pack("<QQ", 0x1234, buf) + prim[0] + prim[1] + struct.pack("<Q", size)

    def alloc(_, mu):
        calls.append(("alloc", mu.reg_read(x86.UC_X86_REG_RCX), mu.reg_read(x86.UC_X86_REG_RDX)))
        mu.reg_write(x86.UC_X86_REG_RAX, NEW if memory else 0)

    def free(_, mu):
        calls.append(("free", mu.reg_read(x86.UC_X86_REG_RCX), mu.reg_read(x86.UC_X86_REG_RDX)))
        mu.reg_write(x86.UC_X86_REG_RAX, 1)
    ctx.imports({"kernel32.dll!VirtualAlloc": (alloc, 4), "kernel32.dll!VirtualFree": (free, 3)})
    before = pack(buf, first, second, size)
    got = ctx.m.call(ctx.enhanced("PMem_Enlarge"), [], "void", lambda w: w.write(g_mem, before))
    assert not isinstance(got[0], str), got[0]
    after = bytearray(before)
    for address, value in got[2].items():
        after[address - g_mem:address - g_mem + len(value)] = value
    return calls, bytes(after), before, pack(NEW, (0, 0), (0, FULL), FULL)


def check_memory_for_the_maps(ctx):
    calls, after, _, want = enlarge(ctx)
    assert calls == [("alloc", 0, FULL), ("free", OLD, 0)] and after == want
    calls, after, before, _ = enlarge(ctx, memory=False)
    assert calls == [("alloc", 0, FULL)] and after == before
    for used in ({"buf": 0}, {"first": (1, 0)}, {"first": (0, 16)}, {"second": (1, HALF)}, {"second": (0, HALF - 16)},
                 {"size": FULL}):
        calls, after, before, _ = enlarge(ctx, **used)
        assert not calls and after == before, used


CHECKS = [check_zone_priorities, check_missing_alternate_weapons, check_memory_for_the_maps]
