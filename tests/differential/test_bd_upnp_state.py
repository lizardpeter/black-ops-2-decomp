"""UPnP state and address queries with the platform handle close intercepted."""
from harness import OBJECTS

SELF = OBJECTS + 0x75000
DEVICE = SELF + 0x4c8
ADDRESS = DEVICE + 0x1d0
OUT = SELF + 0x5000
CASES = []


def setup(status, ip):
    def write(w):
        w.write(SELF, bytes(range(256)) * 76)
        w.u32(SELF, status)
        w.u32(DEVICE, status)
        w.u32(ADDRESS, ip)
        w.write(OUT, b"\xa5" * 136)
    return write


def add(method, ret, start, output=False):
    CASES.append({"name": "Bd" + method, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [start, OUT] if output else [start], "setup": setup(s, ip)}
                             for s in (0, 1, 5, 6, 7, 8, 18) for ip in (0, 0xff00ff00, 0x0100007f)],
                  "fakes": {"BdPlatformCloseSocket": lambda _: 1, "BdDestroyLobbyAddress": lambda _: 0},
                  "observe": {"BdPlatformCloseSocket": "q", "BdDestroyLobbyAddress": "x" if output else "q"}})


for name, location in (("Upnp", SELF), ("UpnpDevice", DEVICE)):
    add("Construct" + name, "ptr", location)
    add("Destroy" + name, "void", location)
    add(name + "GetPortStatus", "uint", location)
add("UpnpGetExternalAddr", "bool", SELF, True)
add("UpnpDeviceGetExternalAddr", "ptr", DEVICE, True)
add("UpnpDeviceGetDeviceAddr", "ptr", DEVICE, True)
add("UpnpGetDeviceState", "uint", DEVICE)
add("UpnpIsRunning", "bool", SELF)
add("InetAddrIsValid", "bool", ADDRESS)
