"""P0087: arguments narrower than 32 bits reach the exe's functions extended (Store MP and ZM).

The exe's functions may read such an argument as 32 bits (Scr_FreeThread: a script thread's number), where the x64
convention leaves the upper bits undefined. The enhanced DLL's jump into the exe extends them (tools/runtime_link.py).
"""
from test_mouse import _map

PATCH = "P0087"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]


def check_script_thread_number(ctx):
    name = "Scr_FreeThread"
    jump = next(a for n, a in _map(ctx).items() if n.startswith("?" + name + "@@"))
    for number in (0x0870, 0xF870):
        got = ctx.m.call(jump, [1, 0xFFFF0000 | number], "void", None, {ctx.original(name): lambda mu: None},
                         {ctx.original(name): "ii"})
        assert not isinstance(got[0], str), got[0]
        assert [c[1:] for c in got[3]] == [(1, number)], [[hex(x) for x in c[1:]] for c in got[3]]


CHECKS = [check_script_thread_number]
