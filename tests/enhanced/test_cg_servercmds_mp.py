"""P0087: CG_DeployServerCommand bounds the four indices a host sends (B0174-B0177).

The faithful dispatcher takes a dynent id and draw type ('7'), a client-system index ('0'), a weapon index ('\\') and
a team ('i') straight from the reliable server command and indexes arrays with them unchecked, because the Store
built the server's range asserts out. The override rejects each out-of-range value before the access:
- '7': a draw type outside {0,1} or an id at or past cm.dynEntCount[drawType] is dropped (no list indexed).
- '0': a client-system index whose +1000 config string is out of range is dropped.
- '\\': a weapon index whose variant def (or its weapDef) is null is dropped (no null dereference).
- 'i': a team outside [0, 10) is dropped (no out-of-bounds score write).
Every command the differential test sends (all in range) is handled exactly as the original handles it.
"""
import test_cg_servercmds_mp as T

PATCH = "P0087"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "CG_DeployServerCommand"


def call(ctx, va, args, cfg):
    return ctx.m.call(va, [cfg.get("lc", 0)], "void", T.setup_for(ctx.build, list(args), cfg),
                      ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))


def with_imports(ctx):
    ctx.imports({k: v for k, v in T.IMPORTS.items()})


def check_valid_commands_unchanged(ctx):
    with_imports(ctx)
    same = cut = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid command: writes differ"
        was, now = [c[1:] for c in want[3]], [c[1:] for c in got[3]]
        if was != now and any(b"<" + b"x" * 254 in c or "<" + "x" * 254 in c for c in now):
            cut += 1  # P0118: the overlong HUD message, cut to fit (test_hud_message.py)
            continue
        assert was == now, "valid command: calls differ"
        same += 1
    assert same >= 185 and cut <= 4, (same, cut)


def check_dynent_id_past_count_rejected(ctx):
    with_imports(ctx)
    # draw type 0, id 0x30: the faithful handler indexes the def, client and pose lists at 0x30 (past the 8 real
    # entries) and runs the destroy event there; the override rejects it because 0x30 >= dynEntCount[0], returning
    # before DynEntCl_EventNeedsProcessed and before any list is indexed.
    args = ["7", "48", "0", "1", "2", "3", "0", "0", "0"]
    cfg = dict(seed=700, dyn_count=8, needed=1)
    want = call(ctx, ctx.original(NAME), args, cfg)
    assert any(c[0] == ctx.original("DynEntCl_EventNeedsProcessed") for c in
               [(ctx.canon.code(x[0]), *x[1:]) for x in want[3]]), "the original no longer runs the destroy event?"
    got = call(ctx, ctx.enhanced(NAME), args, cfg)
    assert got[3] == [], "the override still ran the destroy event for an out-of-range id"


def check_dynent_draw_type_rejected(ctx):
    with_imports(ctx)
    # draw type 5 is outside {0,1}: the faithful handler reads cm.dynEntDefList[5] (past the two real lists) and
    # indexes it; the override rejects the draw type before any list is touched.
    args = ["7", "0", "5", "1", "2", "3", "0", "0", "0"]
    cfg = dict(seed=701, dyn_count=8, needed=1)
    got = call(ctx, ctx.enhanced(NAME), args, cfg)
    assert got[3] == [], "the override ran the destroy event for an out-of-range draw type"


def check_client_system_index_rejected(ctx):
    with_imports(ctx)
    # a client-system index whose +1000 config string is out of range (CL_GetConfigString is inlined without its
    # bound, B0187): the faithful handler reads cls.gameState.stringOffsets[index+1000]; the override drops it.
    for sysIndex in ("2000", "-1001"):
        args = ["0", sysIndex, "s\\x"]
        cfg = dict(seed=702, statechange=0x5C, time_array=1)
        got = call(ctx, ctx.enhanced(NAME), args, cfg)
        assert got[3] == [], f"the override ran the system state change for index {sysIndex}"
    # an in-range index still runs (config string 1003 present)
    args = ["0", "3", "s\\x", "n\\y"]
    cfg = dict(seed=703, statechange=0x5C, time_array=1, configs={1003: "n\\real"})
    got = call(ctx, ctx.enhanced(NAME), args, cfg)
    assert got[3], "the override dropped an in-range client system state change"


def check_unloaded_weapon_rejected(ctx):
    with_imports(ctx)
    # weapon index 7 has a null variant def in the test table (only 5 and 6 are loaded): the faithful handler reads
    # bg_weaponVariantDefs[7]->weapDef->offhandClass (a null dereference); the override drops it.
    args = ["\\", "7"]
    cfg = dict(seed=704)
    got = call(ctx, ctx.enhanced(NAME), args, cfg)
    assert not any(c[0] == ctx.original("CG_SetEquippedOffHand") for c in
                   [(ctx.canon.code(x[0]), *x[1:]) for x in got[3]]), "equipped an unloaded weapon"
    # a loaded offhand (index 5) still equips
    got = call(ctx, ctx.enhanced(NAME), ["\\", "5"], dict(seed=705))
    assert any(c[0] == ctx.original("CG_SetEquippedOffHand") for c in
               [(ctx.canon.code(x[0]), *x[1:]) for x in got[3]]), "the override dropped a loaded offhand"


def check_team_score_bounded(ctx):
    with_imports(ctx)
    # a team past [0,10): the faithful handler writes cgArray->teamScores[team] (0x6A53C) out of bounds; the
    # override drops it.
    for team in ("10", "100", "-1"):
        args = ["i", team, "75"]
        cfg = dict(seed=706)
        want = call(ctx, ctx.original(NAME), args, cfg)
        score_base = T.CG + 0x6A53C
        assert any(score_base <= va < score_base + 0x200 for va in want[2]) or team == "-1", \
            "the original no longer writes an out-of-range team score?"
        got = call(ctx, ctx.enhanced(NAME), args, cfg)
        assert not any(score_base - 0x100 <= va < score_base + 0x200 and not (score_base <= va < score_base + 40)
                       for va in got[2]), f"wrote a team score out of bounds for team {team}"
    # a valid team still writes
    got = call(ctx, ctx.enhanced(NAME), ["i", "3", "75"], dict(seed=707))
    at = T.CG + 0x6A53C + 3 * 4
    assert any(at <= va < at + 4 for va in got[2]), "the override dropped a valid team score"


CHECKS = [check_valid_commands_unchanged, check_dynent_id_past_count_rejected, check_dynent_draw_type_rejected,
          check_client_system_index_rejected, check_unloaded_weapon_rejected, check_team_score_bounded]
