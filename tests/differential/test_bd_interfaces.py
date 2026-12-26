"""Base-class dispatch tables, stop state and scalar deletion flags."""
from harness import OBJECTS

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
SELF = OBJECTS + 0x41000


def setup(w):
    w.write(SELF, b"\xa5" * 64)


CASES = []
for kind in ("TaskResult", "LobbyEventHandler", "PacketInterceptor", "LobbyConnectionListener", "Runnable"):
    CASES.append({"name": "BdDelete" + kind, "builds": STORES, "ret": "ptr",
                  "inputs": [{"args": [SELF, flags], "setup": setup} for flags in (*range(8), 0x101, 0xffffffff)],
                  "fakes": {"BdFree": lambda _: 0}, "observe": {"BdFree": "q"}})
    if kind != "TaskResult":
        for op, ret in (("Construct", "ptr"), ("Destroy", "void")):
            CASES.append({"name": "Bd" + op + kind, "builds": STORES, "ret": ret,
                          "inputs": [{"args": [SELF], "setup": setup}]})
for op in ("Start", "Stop"):
    CASES.append({"name": "BdRunnable" + op, "builds": STORES, "ret": "void",
                  "inputs": [{"args": [SELF], "setup": setup}]})
