"""P0131: awarding an achievement with no Xbox services context does nothing (B0179: the original faulted)."""
PATCH = "P0131"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "store_Live_GiveAchievement"


def check_no_xbox_context(ctx):
    ret, _, writes, _ = ctx.m.call(ctx.enhanced(NAME), [b"MP_MISC_1\0"], "void")
    assert not isinstance(ret, str) and not writes, (ret, writes)


CHECKS = [check_no_xbox_context]
