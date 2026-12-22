"""P0118 (B0188): a HUD message too long for its 256 characters is cut to them, not replaced by what the stack held.

CG_DeployServerCommand's announcement, game message, bold game message and timeout texts, with the faithful test's
fakes: what is printed is the localized text's first 255 characters, or what comes before a [{ that wouldn't fit whole.
A message that fits is the original's (P0087's test runs every one of the faithful inputs).
"""
import test_cg_servercmds_mp as T

PATCH = "P0118"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "CG_DeployServerCommand"


def shown(ctx, fn, letter, text):
    fakes = dict(T.FAKES, ReplaceDirective=lambda mu: 0)
    got = ctx.m.call(fn, [0], "void", T.setup_for(ctx.build, [letter, text], dict(seed=188)), ctx.hooks(fakes),
                     ctx.hooks({"store_CL_ConsolePrint_AddLine": "iis"}))
    assert not isinstance(got[0], str), got[0]
    return [x for c in got[3] for x in c if isinstance(x, (bytes, str)) and x != "critsect"]


def check_long_messages(ctx):
    ctx.imports(dict(T.IMPORTS))
    plain = "x" * 300
    for letter in ";<":
        for text, want in ((plain, "<" + "x" * 254), ("y" * 254, "<" + "y" * 254), ("y" * 253, "<" + "y" * 253 + ">"),
                           ("a" * 245 + "[{+activate}] to open", "<" + "a" * 245),
                           ("a" * 200 + "[{+activate}]" + "b" * 90, "<" + "a" * 200 + "[{+activate}]" + "b" * 41)):
            got = shown(ctx, ctx.enhanced(NAME), letter, text)
            got = [g.decode("latin-1") if isinstance(g, bytes) else g for g in got]
            assert got == [want], (letter, text, got)
        was = shown(ctx, ctx.original(NAME), letter, plain)
        assert was != ["<" + "x" * 254], was


CHECKS = [check_long_messages]
