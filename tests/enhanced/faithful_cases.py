"""Runs the differential tests' inputs through the original and an enhanced override of the same function."""


def case(module, name):
    return next(c for c in module.CASES if c["name"] == name)


def run(ctx, fn, c, args, setup, **kw):
    ctx.m.reset_imports()
    ctx.imports(c.get("imports", {}))
    return ctx.m.call(fn, args, c["ret"], setup, ctx.hooks(c.get("fakes", {})), ctx.hooks(c.get("observe", {})), **kw)


def outcome(ctx, got):
    """Everything a run left, comparable between the two builds: result, buffers, memory, calls."""
    calls = [(ctx.canon.code(x[0]) if isinstance(x[0], int) else x[0],) + tuple(x[1:]) for x in got[3]]
    return got[0], got[1], ctx.canon.writes(got[2]), calls


def same(ctx, module, name, differs=lambda i, inp: False):
    """Every input of the faithful test gives the original's outcome, less those `differs` picks; returns how many."""
    c = case(module, name)
    original, enhanced = ctx.original(name), ctx.enhanced(name)
    n = 0
    for i, inp in enumerate(c["inputs"]):
        if differs(i, inp):
            continue
        want = outcome(ctx, run(ctx, original, c, inp["args"], inp["setup"]))
        got = outcome(ctx, run(ctx, enhanced, c, inp["args"], inp["setup"]))
        assert not isinstance(want[0], str), (name, i, want[0])
        assert got[0] == want[0], (name, i, got[0], want[0])
        diff = [hex(a) for a in sorted(set(got[2]) | set(want[2]), key=str) if got[2].get(a) != want[2].get(a)] \
            if got[2] != want[2] else []
        assert not diff, (name, i, diff[:8])
        assert got[3] == want[3], (name, i, got[3][:6], want[3][:6])
        n += 1
    return n
