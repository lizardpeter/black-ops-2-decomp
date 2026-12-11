"""universal/mem_userhunk.cpp: Hunk_UserDestroy (server 0078AC50; the Store inlines it).

The user's scheme picks g_HunkUserAllocationSchemeMap's Destroy: each scheme's entry is pointed at a faked function
(Cmd_FindCommand, an address the harness can fake by name) that observes the user it gets.
"""
import struct

from harness import OBJECTS

SERVER = ["CoDMPServer_PC"]
SCHEME_MAP = 0x00DB6290  # 5 schemes x 0x14
DESTROY_STAND_IN = 0x006B2990  # Cmd_FindCommand
USER = OBJECTS + 0x100


def setup(scheme):
    def run(w):
        w.write(USER, struct.pack("<I", scheme))
        for s in range(5):
            w.u32(SCHEME_MAP + 0x14 * s + 8, DESTROY_STAND_IN)
    return run


CASES = [{"name": "Hunk_UserDestroy", "ret": "void", "builds": SERVER,
          "fakes": {"Cmd_FindCommand": lambda mu: 0}, "observe": {"Cmd_FindCommand": "q"},
          "inputs": [{"args": [USER], "setup": setup(s)} for s in range(5)]}]
