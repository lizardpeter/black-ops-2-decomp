"""Compare the Store bdNet start-parameter constructor with modeled callees."""

import struct

from test_service_lifecycle import reg, get32


def init_address(mu):
    mu.mem_write(reg(mu, 0), bytes(0x86))


def init_upnp(mu):
    mu.mem_write(reg(mu, 0), b"\x01")


def construct_host(mu):
    mu.mem_write(reg(mu, 0), struct.pack("<Q", reg(mu, 1)))


def append_host(mu):
    count_address = reg(mu, 0) + 0xc
    count = get32(mu, count_address)
    assert count < 4
    host = ("us", "eu", "jp", "au")[count]
    text = f"stun.{host}.demonware.net\0".encode()
    address = struct.unpack("<Q", mu.mem_read(reg(mu, 1), 8))[0]
    assert bytes(mu.mem_read(address, len(text))) == text
    mu.mem_write(count_address, struct.pack("<I", count + 1))


CASES = [
    {"name": "BdInitNetStartParams", "builds": ["t6mp_msstore", "t6zm_msstore"], "ret": "uint64",
     "fakes": {
         "BdInitAddress": init_address,
         "BdInitSocketRouterConfig": lambda _: 0,
         "BdInitUpnpConfig": init_upnp,
         "BdInitStringFromCString": construct_host,
         "BdAppendDiscoveryHost": append_host,
         "BdDestroyAuthString": lambda _: 0,
     },
     "inputs": [[bytes(0x180)], [bytes([0xa5]) * 0x180]]},
]

# Nonzero fills expose writes into padding and the untouched tail of the address.
for name, size in (("BdInitAddress", 0x86), ("BdInitSocketRouterConfig", 0xa0), ("BdInitUpnpConfig", 0x10)):
    CASES.append({"name": name, "builds": ["t6mp_msstore", "t6zm_msstore"], "ret": "ptr",
                  "inputs": [[bytes([fill]) * size] for fill in (0, 0xa5, 0xff)]})


def parse_ipv4(_, mu):
    from unicorn import x86_const as x86
    dst = reg(mu, 2)
    assert reg(mu, 0) == 2
    assert bytes(mu.mem_read(dst, 4)) == b"\x00\xff\x00\xff"
    assert bytes(mu.mem_read(dst + 0x80, 2)) == b"\x02\x00"
    valid = bytes(mu.mem_read(reg(mu, 1), 1)) == b"1"
    if valid:
        mu.mem_write(dst, b"\x7f\0\0\1")
    mu.reg_write(x86.UC_X86_REG_RAX, int(valid))


CASES.extend([
    {"name": "BdParseSocketAddress", "builds": ["t6mp_msstore", "t6zm_msstore"], "ret": "ptr",
     "imports": {"ws2_32.dll!inet_pton": (parse_ipv4, 0)},
     "inputs": [[b"\xcc" * 0x84, text] for text in (b"127.0.0.1\0", b"invalid\0")]},
    {"name": "BdDestroyLobbyAddress", "builds": ["t6mp_msstore", "t6zm_msstore"], "ret": "void",
     "inputs": [[bytes(range(0x84))], [bytes(0x84)]]},
])
