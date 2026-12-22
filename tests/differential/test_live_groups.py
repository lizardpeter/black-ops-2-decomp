"""live/live_groups_dw.cpp LiveGroups_GetGroupCountsComplete (Store MP 140585250, ZM 140586720).

The player counts the online service answered with, put in the table by their group IDs. Only IDs in the table are used
here; what the original does with others is B0159 (tests/enhanced/test_reply_counts.py).
"""
import random
import struct

from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
RECORD, TASK = OBJECTS + 0x1000, OBJECTS + 0x1100
ADDR = {"t6mp_msstore": dict(results=0x143039D20, table=0x144270D90, fetched=0x144270D80),
        "t6zm_msstore": dict(results=0x143037DA0, table=0x14426EE10, fetched=0x14426EE00)}


def setup(build, answers, count=None):
    a = ADDR[build]

    def run(w):
        w.u64(RECORD + 0x38, TASK)
        w.u32(TASK + 0x38, len(answers) if count is None else count)
        w.u32(TASK + 0x3C, 1024)
        w.write(a["table"], b"\xCC" * 0x1000)
        w.write(a["fetched"], b"\0")
        w.write(a["results"], b"".join(struct.pack("<QII", 0x1111, i, n) for i, n in answers))
    return run


def inputs(build):
    r = random.Random(159)
    sets = [[], [(0, 5)], [(1023, 7)], [(3, 1), (3, 2)], [(i, i * 3) for i in range(1024)]]
    sets += [[(r.randrange(1024), r.getrandbits(32)) for _ in range(r.randint(1, 60))] for _ in range(10)]
    return [{"args": [RECORD], "setup": setup(build, s)} for s in sets]


CASES = [{"name": "LiveGroups_GetGroupCountsComplete", "ret": "bool", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"inputs": inputs(b)} for b in BUILDS}}]
