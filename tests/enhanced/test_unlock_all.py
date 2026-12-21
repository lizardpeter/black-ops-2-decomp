"""P0089: the unlockall command raises the stats the game's own tables ask for, and only raises them.

The tables (ranks, items with their gun levels, challenges) are small ones written where the game keeps its own; the
DDL lookups are modelled by their path, each path a 32-bit field of its own, and the game's own DDL_SetInt and
DDL_Buffer_ReadBits then read and write the stats buffer.
"""
import struct

from unicorn import x86_const as x86

from harness import OBJECTS

PATCH = "P0089"
BUILDS = ["t6mp_msstore"]
ROOT_STATE, ROWS, ROW_COUNT = 0x1425A1DF8, 0x143C26390, 0x143C3D520
ITEMS, RANKS, RANK_LAST = 0x1443B2110, 0x143C470B0, 0x143C47CB0
COMMANDS = 0x143F00478  # cmd_functions
STATS, MEMBER, DDL, NAME, GUNS = (OBJECTS + 0x1000 * i for i in (0, 4, 5, 6, 7))
GLOBAL, WEAPON, GAMETYPE, GROUP, ATTACHMENT = range(5)
TOP_PRESTIGE = 11


def row(kind, target, group=0, excluded=()):
    mask = [0] * 8
    for e in excluded:
        mask[e >> 5] |= 1 << (e & 31)
    data = struct.pack("<QiIHHHBBBb6xQiIHbB8I", NAME, 0, target, 0, 0, 0, 0, 0, 0, kind, 0, 0, 0, 0, group, 0, *mask)
    return data.ljust(0x58, b"\0")


# challenge rows: two tiers of one global, weapons of group 1 but item 3, and one row of each other kind
CHALLENGES = [row(GLOBAL, 50), row(WEAPON, 100, group=1, excluded=[3]), row(GAMETYPE, 7), row(GROUP, 8),
              row(ATTACHMENT, 9, excluded=[0]), row(GLOBAL, 0)]


class Stats:
    """The stats as paths: each gets the next 32-bit field; before the command some hold a value."""

    def __init__(self, before=()):
        self.fields, self.before, self.saves = {}, dict(before), 0
        for path in self.before:
            self.offset(path)

    def offset(self, path):
        return self.fields.setdefault(path, 32 * len(self.fields))

    def answer(self, mu, state, path):
        mu.mem_write(state, struct.pack("<iiQQi4x", self.offset(path), -1, MEMBER, DDL, 0))
        return 1

    def move_to(self, mu):
        assert mu.reg_read(x86.UC_X86_REG_RCX) == ROOT_STATE, "a path not from the stats' root"
        depth, sp = mu.reg_read(x86.UC_X86_REG_R8D), mu.reg_read(x86.UC_X86_REG_RSP)
        names = [mu.reg_read(x86.UC_X86_REG_R9)]
        names += [struct.unpack("<Q", mu.mem_read(sp + 0x28 + 8 * i, 8))[0] for i in range(depth - 1)]
        text = [bytes(mu.mem_read(p, 64)).split(b"\0")[0].decode() for p in names]
        return self.answer(mu, mu.reg_read(x86.UC_X86_REG_RDX), "/".join(text).lower())

    def challenge(self, mu):
        index = (mu.reg_read(x86.UC_X86_REG_RDX) - ROWS) // 0x58
        which = struct.unpack("<i", struct.pack("<I", mu.reg_read(x86.UC_X86_REG_R8D)))[0]
        return self.answer(mu, mu.reg_read(x86.UC_X86_REG_RCX), f"challenge {index} of {which}")

    def save(self, mu):
        self.saves += 1


def item(group, flags=4, guns=0):
    return struct.pack("<hhhhbbbBbbBBh2xii4xQ", 0, 0, 0, 0, 0, 0, 0, flags, 0, 0, 0, 0, 0, 0, group, guns).ljust(0x98, b"\0")


def run(ctx, stats, loaded=True):
    """Registers the command as the game does at startup, then runs it: the stats after it, by path."""
    ret, _, writes, _ = ctx.m.call(ctx.enhanced("UnlockAll_Register"), [], "void")
    assert not isinstance(ret, str), ret
    q = lambda a: struct.unpack("<Q", bytes(writes[a + i][0] for i in range(8)))[0]
    function = q(q(COMMANDS) + 0x20)  # the list's new head, the command's record, and what it runs

    def setup(w):
        w.write(STATS, bytes(0x4000))
        w.write(MEMBER, struct.pack("<QiiiiIIIiii", NAME, 32, 0, 2, 0, 0xFFFFFFFF, 0, 0, 1, 0, 0))
        w.write(DDL, struct.pack("<ii", 244, 1 << 20))
        w.write(ROOT_STATE, struct.pack("<iiQQi4x", 0, -1, 0, DDL, 0))
        w.write(ROWS, b"".join(CHALLENGES))
        w.write(ROW_COUNT, struct.pack("<i", len(CHALLENGES)))
        # items 1 to 3 are guns of group 1 (2 with two levels), 4 a perk; 5 is a null item, the rest aren't valid
        items = {1: item(1), 2: item(1, guns=GUNS), 3: item(1), 4: item(6), 5: item(1, flags=5)}
        w.write(ITEMS, struct.pack("<ii", 255, 0) + b"".join(items.get(i, bytes(0x98)) for i in range(256)))
        w.write(GUNS, b"".join(struct.pack("<HHBBBx", xp, 0, 0, 0, i) for xp, i in ((500, 2), (900, 2), (5000, 3))))
        w.write(RANKS, struct.pack("<96i", 0, 800, 1900, *[0] * 93) + bytes(4 * 96) +
                struct.pack("<96i", 0, 1, 2, *[0] * 93))
        w.write(RANK_LAST, struct.pack("<i", 2))
        for path, value in stats.before.items():
            w.write(STATS + 48 + stats.offset(path) // 8, struct.pack("<I", value))

    fakes = ctx.hooks({
        "DDL_MoveTo": stats.move_to, "BG_UnlockablesGetStatPathForChallenge": stats.challenge,
        "CL_GetMaxPrestige": lambda mu: TOP_PRESTIGE, "LiveStorage_WriteStatsIfNeeded": stats.save,
        "LiveStats_CanPerformStatOperation": lambda mu: int(loaded),
        "LiveStorage_VerifyStatsPresent": lambda mu: 1, "Com_Printf": lambda mu: None,
        "LiveStorage_GetStatsBufferWithCaller":
            lambda mu: STATS if mu.reg_read(x86.UC_X86_REG_EDX) == 0 and mu.reg_read(x86.UC_X86_REG_R8B) == 1 else 0})
    ret, _, writes, _ = ctx.m.call(function, [], "void", setup, fakes)
    assert not isinstance(ret, str), ret
    after = {}
    for path, offset in stats.fields.items():
        at = STATS + 48 + offset // 8
        old = struct.pack("<I", stats.before.get(path, 0))
        after[path], = struct.unpack("<I", bytes(writes.get(at + i, old[i:i + 1])[0] for i in range(4)))
    return after


def check_raises_to_the_tables(ctx):
    stats = Stats()
    got = run(ctx, stats)
    top = {"plevel": TOP_PRESTIGE, "hasprestiged": 1, "rankxp": 1900, "rank": 2}
    want = {f"playerstatslist/{k}/statvalue": v for k, v in top.items()}
    want |= {f"itemstats/{i}/purchased": 1 for i in (1, 2, 3, 4)}
    want |= {"itemstats/2/xp": 900, "itemstats/2/plevel": 2}  # its own two levels, not the next gun's
    want |= {"challenge 0 of -1": 50, "challenge 1 of 1": 100, "challenge 1 of 2": 100}
    want |= {f"challenge 2 of {g}": 7 for g in range(24)} | {f"challenge 3 of {g}": 8 for g in range(20)}
    want |= {f"challenge 4 of {a}": 9 for a in range(1, 29)}
    for token in range(1, 6):
        want |= {f"prestigetokens/{token}/tokenspent": 1, f"prestigetokens/{token}/tokentype/prestige_extra_cac": 1}
    assert {k: v for k, v in got.items() if v} == want, {k: (got.get(k), want.get(k)) for k in set(got) | set(want)
                                                        if (got.get(k) or 0) != want.get(k, 0)}
    assert stats.saves == 1, "the profile wasn't saved once"


def check_never_lowers(ctx):
    before = {"playerstatslist/rankxp/statvalue": 5000, "challenge 0 of -1": 999, "itemstats/2/xp": 1000}
    got = run(ctx, Stats(before))
    assert {k: got[k] for k in before} == before, {k: got[k] for k in before}


def check_token_of_another_type_is_changed(ctx):
    # a token of two types counts for none (BG_UnlockablesGetCustomClassCount)
    got = run(ctx, Stats({"prestigetokens/2/tokenspent": 1, "prestigetokens/2/tokentype/prestige_respec": 1}))
    assert got["prestigetokens/2/tokentype/prestige_respec"] == 0
    assert got["prestigetokens/2/tokentype/prestige_extra_cac"] == 1


def check_nothing_before_the_stats_are_loaded(ctx):
    stats = Stats()
    assert run(ctx, stats, loaded=False) == {} and stats.saves == 0


CHECKS = [check_raises_to_the_tables, check_never_lowers, check_token_of_another_type_is_changed,
          check_nothing_before_the_stats_are_loaded]
