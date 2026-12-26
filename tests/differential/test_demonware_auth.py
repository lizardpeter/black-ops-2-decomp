"""Compare the Store GDK task pump before the Demonware HTTP exchange."""

import struct

from harness import OBJECTS
from test_service_lifecycle import METHOD, OBJECT, RELEASE, TEST, get32, query_user, reg, user_setup

AUTH = OBJECTS + 0x30000
TASK = AUTH + 0x3600
VTABLE = TASK + 0x100
DESTROY = TASK + 0x200
TOKEN = TASK + 0x300


def setup(status, step, pending=False, allocate=True):
    def write(writer):
        writer.ptr(AUTH + 0x150, TASK)
        writer.u32(AUTH + 0x158, step)
        writer.ptr(TASK, VTABLE)
        writer.u32(TASK + 0x40, status)
        writer.ptr(TASK + 0x48, TOKEN)
        writer.u8(TASK + 0x60, pending)
        writer.u8(TASK + 0x61, allocate)
        writer.ptr(VTABLE, DESTROY)
        writer.write(TOKEN, b"test GDK error\0")
    return write


def create_token(mu):
    assert reg(mu, 0) == TASK + 0x400 and reg(mu, 1) == 0x333
    return TASK + 0x400


def copy_token(mu):
    assert reg(mu, 1) == TOKEN
    mu.mem_write(reg(mu, 0), struct.pack("<Q", TOKEN))
    return reg(mu, 0)


def send_auth(mu):
    assert reg(mu, 0) == AUTH
    assert get32(mu, AUTH + 0x158) == 2
    assert bytes(mu.mem_read(reg(mu, 1), 8)) == struct.pack("<Q", TOKEN)
    return 0


CASES = [{
    "name": "BdHandleGdkAuthTask", "builds": ["t6mp_msstore", "t6zm_msstore"], "ret": "void",
    "inputs": [{"args": [AUTH], "setup": setup(*args)} for args in
               ((4, 0, True), (4, 0), (2, 7), (2, 0), (2, 0, False, False), (2, 1))],
    "fakes": {
        "BdGdkAuthTaskIsPending": lambda mu: mu.mem_read(TASK + 0x60, 1)[0],
        "BdGdkAuthTaskError": lambda _: TASK + 0x48,
        "BdGdkAuthTaskUser": lambda _: 0x555,
        "BdGdkAuthTaskToken": lambda _: TOKEN,
        "BdSetGdkAuthUser": lambda _: 0,
        "XCurlEasyHandle": lambda _: 0x333,
        "BdAllocate": lambda mu: TASK + 0x400 if mu.mem_read(TASK + 0x61, 1)[0] else 0,
        "BdConstructTokenTask": create_token,
        "BdCopyAuthString": copy_token,
        "BdDestroyAuthString": lambda _: 0,
        "BdSendAuthRequest": send_auth,
        "BdPlatformLog": lambda _: 0,
        DESTROY: lambda _: 0,
    },
    "observe": {"BdSetGdkAuthUser": "qq", "BdConstructTokenTask": "qq", DESTROY: "qi",
                "BdPlatformLog": "issssis"},
}]


CASES.append({
    "name": "GdkUserCheckPrivilege", "builds": ["t6mp_msstore", "t6zm_msstore"], "ret": "uint",
    "inputs": [{"args": [0x1234, 0, 254, bytes(1), bytes(4)], "setup": user_setup(20, available)}
               for available in (False, True)],
    "fakes": {"GdkQueryApi": query_user, METHOD: lambda _: 7, RELEASE: lambda _: 0},
    "observe": {METHOD: "qqiiqq", RELEASE: "q"},
})


def query_user_gamertag(mu):
    """GdkQueryApi for XUserGetGamertag's interface: the XUser class, its gamertag interface (Store MP 1408AC420)."""
    assert bytes(mu.mem_read(reg(mu, 0), 16)).hex() == "77d1ac01f9916347a38eccbb55ce32e0"
    assert bytes(mu.mem_read(reg(mu, 1), 16)).hex() == "c0faf4ce7676944aa1194c43f9eb5b74"
    if not get32(mu, TEST):
        return 0x80004002
    mu.mem_write(reg(mu, 2), struct.pack("<Q", OBJECT))
    return 0


CASES.append({
    "name": "GdkUserGetGamertag", "builds": ["t6mp_msstore", "t6zm_msstore"], "ret": "uint",
    "inputs": [{"args": [user, 0, 16, bytes(16), bytes(8)], "setup": user_setup(3, available)}
               for user in (0x1234, 0) for available in (False, True)],
    "fakes": {"GdkQueryApi": query_user_gamertag, METHOD: lambda _: 0x80070057, RELEASE: lambda _: 0},
    "observe": {METHOD: "qqiqqq", RELEASE: "q"},
})


def auth_fields(user):
    def write(writer):
        writer.ptr(TASK + 0x48, TOKEN)
        writer.ptr(TASK + 0x50, user)
        writer.ptr(TASK + 0x58, TOKEN + 0x80)
    return write


def auth_string(count):
    def write(writer):
        writer.ptr(TASK, TOKEN + 0x18)
        writer.u32(TOKEN, count)
        writer.write(TOKEN + 0x18, b"abc\0")
    return write


STORES = ["t6mp_msstore", "t6zm_msstore"]
for name in ("BdGdkAuthTaskError", "BdGdkAuthTaskUser", "BdGdkAuthTaskToken"):
    CASES.append({"name": name, "builds": STORES, "ret": "ptr",
                  "inputs": [{"args": [TASK], "setup": auth_fields(user)} for user in (0, 0x123456789)]})

for name in ("BdHttpSetUpload", "BdHttpSetDownload"):
    CASES.append({"name": name, "builds": STORES, "ret": "bool",
                  "inputs": [[b"\xa5" * 0x830, data, size] for data in (0, TOKEN)
                             for size in (0, 1, 0x1400, 0xffffffff)]})

CASES.extend([
    {"name": "BdCopyAuthString", "builds": STORES, "ret": "ptr",
     "inputs": [{"args": [dest, TASK], "setup": auth_string(n)}
                for n in (1, 2, 0xffffffff) for dest in (TASK, TASK + 8)]},
    {"name": "BdDestroyAuthString", "builds": STORES, "ret": "void",
     "inputs": [{"args": [TASK], "setup": auth_string(n)} for n in (1, 2, 0xffffffff)],
     "fakes": {"BdFree": lambda _: 0}, "observe": {"BdFree": "q"}},
])

CASES.append({
    "name": "BdSetGdkAuthUser", "builds": STORES, "ret": "ptr",
    "inputs": [[struct.pack("<Q", previous), user] for previous in (0, 0x123456789)
               for user in (0, 0x123456789, 0xabcdef012)],
    "fakes": {"GdkUserCloseHandle": lambda _: 0}, "observe": {"GdkUserCloseHandle": "q"},
})
