"""P0030: the machine's memory size without the 4 GB cap (Store build).

- sys_info.sysMB is the physical memory in MB, rounded up, kept within int: 8 GB reads 8192, 64 GB 65536.
- Everything else Sys_FindInfo does (the memory calls, the low-memory question, the video card, the CPU) is the
  original's: the same calls, and the same bytes written apart from sysMB.
"""
import struct

import test_win_main_store as wm

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0030"


def expected_mb(total):
    return min(-(-total // 0x100000), 0x7FFFFFFF)


def params(i, total, status_ex):
    """Sys_FindInfo's machine (tests/differential/test_win_main_store.py), with room to go on."""
    return {"kernel32": True, "status_ex": status_ex, "total": total, "avail": 0x7FFFFFFFFFFF, "answer": 6,
            "factory_hr": 0, "enum_hr": 0, "gpu": wm.GPUS[i % len(wm.GPUS)], "logical": 8, "tick": 1e-6 / 3.6,
            "physical": 4}


def check_memory_size_is_uncapped(ctx):
    ctx.imports(wm.IMPORTS)
    fakes, observe = ctx.hooks(wm.FAKES), ctx.hooks(wm.OBSERVE)
    sys_mb = wm.by_build[ctx.build]["sys_info"] + 0x18
    canon = lambda observed: [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in observed]
    others = lambda writes: {a: v for a, v in ctx.canon.writes(writes).items() if not sys_mb <= a < sys_mb + 4}
    totals = wm.TOTALS + [16 << 30, (32 << 30) + 5, 1 << 40, 0x7FFFFFFF << 20, (0x7FFFFFFF << 20) + 1]
    for i, total in enumerate(totals):
        for status_ex in (True, False):
            p = params(i, total, status_ex)
            want = ctx.m.call(ctx.original("Sys_FindInfo"), [], "void", wm.setup(ctx.build, p), fakes, observe)
            got = ctx.m.call(ctx.enhanced("Sys_FindInfo"), [], "void", wm.setup(ctx.build, p), fakes, observe)
            assert not isinstance(got[0], str), (p, got[0])
            assert canon(got[3]) == canon(want[3]), p
            assert others(got[2]) == others(want[2]), p
            mb = struct.unpack("<i", b"".join(got[2][sys_mb + k] for k in range(4)))[0]
            assert mb == expected_mb(total), (hex(total), mb)


CHECKS = [check_memory_size_is_uncapped]
