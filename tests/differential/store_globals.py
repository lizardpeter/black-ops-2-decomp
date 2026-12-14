"""Store globals at the build under test.

Test modules write a global by its Store MP address (the build they were written against, where the address can be
checked in analysis/t6mp_msstore/) and get it through at(): in t6mp_msstore that is the address itself; in another
Store build it is the address records/names.tsv gives the same symbol there (the MP row at that address, then the
build's row of the same name). A field of a global is at(the global) + its offset. An address with no MP row, or
whose symbol the build doesn't identify yet, stops the run with a message naming it: a test never runs on a
guessed address.

The runners (tests/differential/run.py, tests/enhanced/run.py) set BUILD before they load the test modules; a
module computes its constants when it is loaded, so one process tests one build.
"""
import csv
from functools import lru_cache
from pathlib import Path

REFERENCE = "t6mp_msstore"
BUILD = REFERENCE
ROOT = Path(__file__).resolve().parents[2]


@lru_cache(maxsize=None)
def _rows():
    import sys
    sys.path.insert(0, str(ROOT / "tools"))
    import symbols
    by_va, by_name = {}, {}
    with open(ROOT / "records" / "names.tsv", newline="") as f:
        for r in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
            name = symbols.scoped_name(r["symbol"] or r["name"])
            if r["build"] == REFERENCE:
                by_va.setdefault(int(r["va"], 16), []).append(name)
            by_name.setdefault((r["build"], name), int(r["va"], 16))
    return by_va, by_name


def at(mp_va, build=None):
    """The Store MP global at mp_va, in `build` (default: the Store build under test, store_build())."""
    build = build or store_build()
    if build == REFERENCE:
        return mp_va
    by_va, by_name = _rows()
    names = by_va.get(mp_va)
    if not names:
        raise SystemExit(f"store_globals: Store MP {mp_va:08X} has no records/names.tsv row (write its global + offset)")
    for n in names:
        if (build, n) in by_name:
            return by_name[(build, n)]
    raise SystemExit(f"store_globals: {', '.join(names)} (Store MP {mp_va:08X}) is not identified in {build} yet")


STORE_BUILDS = ("t6mp_msstore", "t6zm_msstore")


def store_build():
    """The Store build the Store cases run on: the build under test when it is one, else Store MP (a run of the
    server build still loads the Store cases, and lists them against Store MP)."""
    return BUILD if BUILD in STORE_BUILDS else REFERENCE


# The enhanced build's own files in each Store build (enhanced/include/enhanced/enhanced_files.h), and the names the
# originals use that differ between the two
STORE_FILES = {
    "t6mp_msstore": {"dll": "t6_enhanced.dll", "cfg": "t6_enhanced.cfg", "timing_log": "t6_frame_timing.log",
                     "hardware_profile": "hardware_mp", "ffotd": "ui_mp/t6/ffotdmp.lua",
                     "ffotd_original": "ui_mp/t6/ffotdmp_original.lua", "ffotd_original_module": "T6.ffotdmp_original"},
    "t6zm_msstore": {"dll": "t6_enhanced_zm.dll", "cfg": "t6_enhanced_zm.cfg", "timing_log": "t6_frame_timing_zm.log",
                     "hardware_profile": "hardware_zm", "ffotd": "ui_mp/t6/zombie/ffotdzm.lua",
                     "ffotd_original": "ui_mp/t6/zombie/ffotdzm_original.lua",
                     "ffotd_original_module": "T6.Zombie.ffotdzm_original"},
}


def store_file(kind):
    """The Store build under test's name for one of STORE_FILES' kinds."""
    return STORE_FILES[store_build()][kind]
