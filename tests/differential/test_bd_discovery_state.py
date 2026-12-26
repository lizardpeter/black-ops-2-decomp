"""Address object lifetimes, retry configuration and client state queries."""
from harness import OBJECTS

SELF = OBJECTS + 0x78000
CASES = []


def state(status, timeout):
    def write(w):
        w.write(SELF, b"\xa5" * 0x200)
        w.u32(SELF, status)
        w.f32(SELF + 4, timeout)
        w.u32(SELF + 0x120, status)
        w.u32(SELF + 0x1a4, status)
    return write


def add(name, ret):
    hooks = {"BdPlatformLog": "issssit", "BdDestroyLobbyAddress": "q"}
    times = (0.0, 0.05, 0.5, 2.0, 2.01, float("nan")) if name.startswith("Check") else (1.0,)
    CASES.append({"name": "Bd" + name, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [SELF, s] if name == "ConstructNatRequest" else [SELF],
                              "setup": state(s, t)}
                             for s in (0, 1, 2, 3, 4, 5, 10, 11, 258) for t in times],
                  "fakes": {k: lambda _: 0 for k in hooks}, "observe": hooks})


for family in ("Nat", "Ip"):
    for part in ("Config", "Client", "Request", "Reply"):
        add("Construct" + family + part, "ptr")
    add("Check" + family + "Config", "void")
    add("Destroy" + family + "Client", "void")
    add(family + "ClientGetStatus", "uint")
add("DestroyNatReply", "void")
add("NatReplyGetAddress", "ptr")
add("NatClientGetType", "uint")
add("NatClientIsRunning", "bool")
add("NatClientQuit", "bool")
add("IpClientGetPublicAddress", "ptr")
