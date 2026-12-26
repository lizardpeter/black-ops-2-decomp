"""Address copies and comparison, four-byte address and six-byte endpoint cursors."""
from harness import OBJECTS

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
LEFT = OBJECTS + 0x78000
RIGHT = LEFT + 0x100
DATA = RIGHT + 0x100
NEXT = DATA + 0x400
CASES = []


def setup(word=0x10203040, port=0x4253, loop=0):
    def write(w):
        w.write(LEFT, b"\xa5" * 192)
        w.write(RIGHT, bytes(range(192)))
        w.write(DATA, bytes(range(256)) * 3)
        w.ptr(LEFT + 16, DATA)
        w.u32(LEFT, 0x10203040)
        w.u32(RIGHT, word)
        w.u32(LEFT + 0x84, 0x4253)
        w.u32(RIGHT + 0x84, port)
        w.u8(LEFT + 0xb0, loop)
        w.u32(NEXT, 55)
    return write


def add(name, ret, args, packing=False):
    CASES.append({"name": "Bd" + name, "ret": ret, "builds": STORES,
                  "inputs": [{"args": [LEFT] + a, "setup": setup(*s)} for a, s in args],
                  "fakes": {"BdPlatformLog": lambda _: 0} if packing else {},
                  "observe": {"BdPlatformLog": "issssis"} if packing else {}})


for name in ("ConstructInetAddr", "InitPlatformAddress", "InetAddrAny", "CommonAddrGetPublicAddr"):
    add(name, "ptr", [([], ())])
for name in ("InetAddrGetInAddr", "CopyInetAddr", "CopyAddr", "ConstructInetAddrFromInAddr", "InetAddrSet", "InetAddrSetInAddr"):
    add(name, "void" if name.startswith("InetAddrSet") else "ptr", [([RIGHT], (i,)) for i in (0, 1, 0xffffffff)])
for name, ret in (("AddrGetPort", "ushort"), ("CommonAddrGetHash", "uint"), ("CommonAddrIsLoopback", "bool")):
    add(name, ret, [([], (0, 0, x)) for x in (0, 1)])
add("CommonAddrGetLocalAddrByIndex", "ptr", [([i], ()) for i in range(4)])
add("ConstructInetAddrFromWord", "ptr", [([x], ()) for x in (0, 0x10203040, 0xffffffff)])
for name in ("AddrSet", "AddrSetPort", "ConstructAddrWithPort"):
    add(name, "ptr" if name == "ConstructAddrWithPort" else "void",
        [([port] if name == "AddrSetPort" else [RIGHT, port], ()) for port in (0, 1, 65535, 32001)])
for name in ("Addr", "InetAddr"):
    add(name + "Equals", "bool", [([RIGHT], (word, port))
                                  for word in (0, 0x10203040) for port in (0, 0x4253)])
    for action in ("Serialize", "Deserialize"):
        add(name + action, "bool", [([DATA, n, start, NEXT], ()) for start in (0, 2)
                                     for n in range(start, start + 9)], True)
