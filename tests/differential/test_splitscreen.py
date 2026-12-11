"""client/splitscreen.cpp (server; the Store build inlines these, covered by CL_Input's Store test)."""
import struct

SERVER = ["CoDMPServer_PC"]
CLIENT_UI = 0x01237050  # clientUIActives[]: flags at +0, 0x458 apart


def flags(*values):
    def run(w):
        for i, v in enumerate(values):
            w.write(CLIENT_UI + 0x458 * i, struct.pack("<i", v))
    return run


FAKES = {"Assert_MyHandler": lambda mu: 1}
SEEN = {"Assert_MyHandler": "siiss"}
# past the one local client the asserts fire and the reads go on into the next clientUIActive_t's bytes
FLAGS = ((0, 0, 0), (1, 0, 0), (0, 1, 0), (3, 1, 1), (2, 2, 1), (0, 0, 1))

CASES = [
    {"name": "CL_LocalClient_IsActive", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": [{"args": [lc], "setup": flags(*f)} for lc in (0, 1, 2) for f in FLAGS]},
    {"name": "CL_IsFirstActiveLocalClient", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": [{"args": [lc], "setup": flags(*f)} for lc in (0, 1, 2, -1) for f in FLAGS]},
    {"name": "CL_SplitscreenEnabled", "ret": "bool", "builds": SERVER, "inputs": [[]]},
]


# --- CL_AllLocalClientsDisconnected (server 00982FA0): the primary client and whether a full-screen menu is up are
# faked; the local client's active flag and connection state are set.
ACTIVE_FLAGS = 0x01237050   # clientUIActives[0].flags
CONNECTION_STATE = 0x01237058
S = {}


def setup(full, active, state):
    def run(w):
        S["full"] = full
        w.u32(ACTIVE_FLAGS, active)
        w.u32(CONNECTION_STATE, state)
    return run


CASES.append({"name": "CL_AllLocalClientsDisconnected", "ret": "bool", "builds": SERVER,
          "fakes": {"Com_LocalClients_GetPrimaryDefault": lambda mu: 0, "UI_IsFullscreen": lambda mu: S["full"]},
          "observe": {"UI_IsFullscreen": "i"},
          "inputs": [{"args": [], "setup": setup(full, active, state)}
                     for full in (0, 1) for active in (0, 1, 3, 2) for state in (0, 3, 4, 9, 10)]})
