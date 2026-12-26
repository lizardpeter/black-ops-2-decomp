"""Copies of startup parameters and independent shutdown of each network component."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32, reg

SELF = OBJECTS + 0x70000
PARAMS = SELF + 8
STORE = SELF + 0x188
COPY = SELF + 0x5000
TABLE = COPY + 0x200
DELETE = TABLE + 0x100
QUIT = DELETE + 16
COUNT = QUIT + 16
POOL = COUNT + 16
HOSTS = POOL + 0x800
IPS = HOSTS + 0x100
BUCKETS = IPS + 0x200
ENTRY = BUCKETS + 0x100
OBJ = ENTRY + 0x100
CASES = []


def state(count, mask):
    def write(w):
        w.write(PARAMS, bytes(range(256)) * 2)
        w.write(COPY, b"\x55" * 0x180)
        w.u8(PARAMS, 1)
        for i in (0xdc, 0x164, 0x168):
            w.u8(PARAMS + i, 1)
        for offset, address in ((16, HOSTS), (40, IPS)):
            w.ptr(PARAMS + offset, address)
            w.u32(PARAMS + offset + 8, 3 if count else 0)
            w.u32(PARAMS + offset + 12, count)
        w.write(IPS, bytes(range(256)) * 2)
        w.ptr(TABLE, DELETE)
        w.ptr(TABLE + 40, QUIT)
        for i, offset in enumerate((0x1e8, 0x1f8, 0x200, 0x208)):
            w.ptr(SELF + offset, OBJ + i * 32 if mask & (1 << i) else 0)
            w.ptr(OBJ + i * 32, TABLE)
            w.u32(OBJ + i * 32 + 8, i + 1)
        w.ptr(SELF + 0x4d48, IPS)
        w.u32(SELF + 0x4d54, count)
        w.u32(STORE + 8, count)
        w.u32(STORE + 12, 2)
        w.ptr(STORE + 24, BUCKETS)
        w.ptr(STORE + 32, OBJ + 96)
        w.ptr(STORE + 48, HOSTS)
        w.ptr(BUCKETS + 8, ENTRY if count else 0)
        for i in range(count):
            node = ENTRY + i * 32
            w.ptr(node, OBJ + i * 64)
            w.ptr(node + 8, OBJ + i * 64 + 32)
            w.ptr(node + 16, node + 32 if i + 1 < count else 0)
        w.u32(COUNT, 0)
    return write


def allocate(mu):
    cursor = get32(mu, COUNT)
    mu.mem_write(COUNT, struct.pack("<I", cursor + 512))
    return POOL + cursor


def copy_string(mu):
    dest = reg(mu, 0)
    mu.mem_write(dest, bytes(mu.mem_read(reg(mu, 1), 8)))
    return dest


def add(name, result, args, teardown=False):
    hooks = {"BdAllocate": ("q", allocate), "BdFree": ("q", lambda _: 0),
             "BdCopyAuthString": ("qq", copy_string), "BdDestroyAuthString": ("q", lambda _: 0),
             DELETE: ("qi", lambda _: 0), QUIT: ("q", lambda _: 0)}
    if teardown:
        for fn in ("DestroyUpnp", "HostLookupQuit", "NatClientQuit", "IpClientQuit",
                   "DestroyNatClient", "DestroyIpClient"):
            hooks["Bd" + fn] = "q", lambda _: 1
    CASES.append({"name": "Bd" + name, "ret": result,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": a, "setup": state(n, m)}
                             for a in args for n in (0, 1, 2) for m in (0, 5, 10, 15)],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


add("CopyUpnpConfig", "ptr", [[COPY, PARAMS + 0xc8]])
add("CopyNetStartParams", "ptr", [[COPY, PARAMS]])
add("CopyNetAddressArray", "ptr", [[COPY, PARAMS + 40]])
add("CopyNetHostArray", "ptr", [[COPY, PARAMS + 16]])
add("DestroyNetStartParams", "void", [[PARAMS]])
add("DestroyNetHostArray", "void", [[PARAMS + 16]])
add("DestroyConnectionStore", "void", [[STORE]])
add("ClearConnectionMap", "void", [[STORE + 8]])
add("DestroyConnectionArray", "void", [[STORE + 48]])
add("NetGetSocketRouter", "ptr", [[SELF]])
add("NetGetStatus", "uint", [[SELF]])
add("IpClientQuit", "void", [[COPY]])
add("DestroyNetImpl", "void", [[SELF]], True)
add("DeleteNetImpl", "ptr", [[SELF, f] for f in (0, 1, 4, 5)], True)
