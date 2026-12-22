"""P0089: G_Spawn lists the live entities before "no free entities" (B0139).

At ENTITYNUM_WORLD (1022) entities with nothing reusable, G_Spawn ends the level with ERR_DROP. The Store builds
print nothing first; the enhanced G_Spawn prints a per-entityState-type tally of the live entities (s.eType) so the
leak can be found. The entity cap itself is unchanged (B0139 explains why it can't move here).

The overflow check seeds the 1022 live entities with a known spread of s.eType values and confirms the enhanced
G_Spawn makes one header print plus one per distinct type, all before Com_Error, where the original prints nothing.
The non-overflow check confirms every other path (reuse and table growth) is byte-for-byte the original.
"""
import struct

import test_g_utils_mp as G

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0089"
NAME = "G_Spawn"
ENTITYNUM_WORLD = 0x3FE
ETYPE = 0xD8  # entityState_s.eType, at the start of gentity_t


def eq(ctx, p):
    """enhanced vs original G_Spawn on one input: return, journalled writes and the faked-call sequence."""
    fakes = {"G_InitGentity": G.init_gentity, "Com_Error": lambda mu: 0, "Com_Printf": lambda mu: 0}
    observe = {"G_InitGentity": "q", "Com_Error": "is", "Com_Printf": "i"}
    want = ctx.m.call(ctx.original(NAME), [], "uint64", G.setup(ctx.build, p), ctx.hooks(fakes), ctx.hooks(observe))
    got = ctx.m.call(ctx.enhanced(NAME), [], "uint64", G.setup(ctx.build, p), ctx.hooks(fakes), ctx.hooks(observe))
    return want, got


def check_non_overflow_paths_unchanged(ctx):
    # every param except the full-table-with-nothing-reusable overflow: enhanced must equal the original exactly
    tested = 0
    for p in G.params():
        reusable = bool(p["free"])
        if p["num"] == ENTITYNUM_WORLD and not reusable:
            continue  # the overflow path, checked below
        want, got = eq(ctx, p)
        assert got[0] == want[0], f"num={p['num']} free={p['free']}: return {got[0]:#x} vs {want[0]:#x}"
        assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), f"num={p['num']}: writes differ"
        assert [c[1:] for c in got[3]] == [c[1:] for c in want[3]], f"num={p['num']}: calls differ"
        tested += 1
    assert tested > 200, f"only {tested} non-overflow inputs"


def check_overflow_lists_entity_types(ctx):
    size = G.LAYOUT[ctx.build][0]
    spread = 5  # s.eType = i % 5 over the 1022 entities -> types 0..4 all present
    p = dict(num=ENTITYNUM_WORLD, time=50000, free=[], last=0)

    def setup(w):
        G.setup(ctx.build, p)(w)
        for i in range(ENTITYNUM_WORLD):
            w.write(G.ENTS + size * i + ETYPE, struct.pack("<h", i % spread))

    prints, events = [], []

    def on_error(mu):
        events.append("error")
        return 0

    def on_printf(mu):
        prints.append(ctx.m._arg(mu, 0, "i"))
        events.append("print")
        return 0

    fakes = {"G_InitGentity": G.init_gentity, "Com_Error": on_error, "Com_Printf": on_printf}
    observe = {"G_InitGentity": "q", "Com_Error": "is", "Com_Printf": "i"}

    # the original prints nothing, just errors
    ow = ctx.m.call(ctx.original(NAME), [], "uint64", setup, ctx.hooks(fakes), ctx.hooks(observe))
    assert events == ["error"], f"the original should only Com_Error on overflow, saw {events}"

    prints.clear(); events.clear()
    ctx.m.call(ctx.enhanced(NAME), [], "uint64", setup, ctx.hooks(fakes), ctx.hooks(observe))
    assert events[-1] == "error", "the enhanced build must still end with Com_Error"
    assert all(e == "print" for e in events[:-1]), f"all prints must precede the error, saw {events}"
    assert len(prints) == 1 + spread, f"expected 1 header + {spread} type lines, saw {len(prints)}"
    assert all(ch == 26 for ch in prints), f"the tally should print on channel 26, saw {prints}"
    _ = ow


CHECKS = [check_non_overflow_paths_unchanged, check_overflow_lists_entity_types]
