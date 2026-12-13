"""client_mp/party.cpp: Party_ShouldDisplayChangelistWarning (server 00517FC0, Store MP 1401CBFE0).

The party is scratch memory with inParty and hostChangelist set. On the server Dvar_GetInt(party_maxChangeListDiff)
reads a scratch int dvar; the Store inlines it, and its scratch dvar takes each type the inlined read handles (int,
bool, float, string; 6 and 7 both read as ints) or is null (the Store's inlined read gives 0). On the server a
null kind is an int dvar. The server's own changelist is the exe's (1511408); the Store's is 0.
"""
import random
import struct

from harness import OBJECTS

SERVER, STORE = ["CoDMPServer_PC"], ["t6mp_msstore"]
STORE_DVAR = 0x140E62940  # party_maxChangeListDiff
SERVER_DVAR = 0x0131624C
P = {}
PARTY = OBJECTS + 0x100000  # the party
DVAR = OBJECTS + 0x80000    # the Store's scratch dvar
CHANGELIST = 1511408


def setup(in_party, host, kind, value, limit):
    def run(w):
        data = bytearray(0xBE70)
        x64 = w.m.x64
        struct.pack_into("<i", data, 0xA094 if x64 else 0x94F4, in_party)
        struct.pack_into("<i", data, 0xBDDC if x64 else 0xB228, host)
        w.write(PARTY, bytes(data))
        # the server's Dvar_GetInt is the original (int dvars only: other types print a warning); type and value at
        # 0x10 and 0x18 there, 0x18 and 0x20 in the Store
        if not x64:
            dvar = bytearray(0x60)
            struct.pack_into("<ii", dvar, 0x10, 6, value)  # DVAR_TYPE_INT
            w.write(DVAR, bytes(dvar))
            w.u32(SERVER_DVAR, DVAR)
            return
        dvar = bytearray(0x60)
        struct.pack_into("<i", dvar, 0x18, kind or 0)
        if kind == 1:
            dvar[0x20] = 1 if value else 0
        elif kind == 2:
            struct.pack_into("<f", dvar, 0x20, float(value))
        elif kind == 8:
            struct.pack_into("<Q", dvar, 0x20, w.cstr(str(value)))
        else:
            struct.pack_into("<i", dvar, 0x20, value)
        w.write(DVAR, bytes(dvar))
        w.ptr(STORE_DVAR, 0 if kind is None else DVAR)
    return run


def inputs(seed):
    r = random.Random(seed)
    out = []
    for _ in range(200):
        base = r.choice((0, CHANGELIST))
        host = base + r.choice((0, 1, -1, 5, -5, 99, 100, -100, 101))
        if r.random() < 0.1:
            host = r.choice((-2**31, 2**31 - 1, r.randint(-2**31, 2**31 - 1)))
        host = max(-2**31, min(2**31 - 1, host))
        value = r.choice((0, 1, 5, 99, 100, -1))
        out.append({"args": [PARTY], "setup": setup(r.choice((0, 1, 1, 3)), host, r.choice((6, 6, 7, 1, 2, 8, None)), value,
                                                     value)})
    return out


CASES = [
    {"name": "Party_ShouldDisplayChangelistWarning", "ret": "bool", "builds": ["CoDMPServer_PC", "t6mp_msstore"],
     "inputs": inputs(4004)},
]


# -- the pieces of a join request PartyHost_HandleJoinPartyRequest uses (server only: the Store inlines all three into
# it, covered by test_partyhost.py's Store cases)
import test_partyhost as host  # noqa: E402
from test_q_shared import ASSERT_FAKE, returns  # noqa: E402

G_CLIENT_PLATFORM = host.ADDR["CoDMPServer_PC"]["g_clientPlatform"]
BANS = host.ADDR["CoDMPServer_PC"]["g_lobbyData"] + host.ADDR["CoDMPServer_PC"]["lobbyBans"]
JOIN = {}


def msg_print_inputs():
    out = []
    for sock in (0, 4, 5):
        for adr in (host.netadr(), host.netadr((192, 168, 1, 20), 28960, 2, 1, 7)):
            for text in (b"7partyaccept 1a2b 3", b""):
                for double in (0, 1):
                    out.append([sock, *host.netadr_args("CoDMPServer_PC", adr), text + b"\0", double])
    return out


def net_to_platform_setup(platform, dw_ok):
    def run(w):
        w.u32(G_CLIENT_PLATFORM, platform)
        JOIN["dw_ok"] = dw_ok
    return run


def net_to_platform_inputs():
    """Every netadr type, on a PC and on the Xbox 360 (which sends raw UDP: no DemonWare address), with DemonWare
    knowing the address or not. The platform address starts as 0xCC so what's written shows."""
    out = []
    for type_ in (0, 1, 2, 3, 4):
        for platform in (0, 1, 2, 3):
            for dw_ok in (1, 0):
                adr = host.netadr((10, 1, 2, 3 + type_), 3074 + platform, type_, platform, dw_ok)
                out.append({"args": [*host.netadr_args("CoDMPServer_PC", adr), b"\xcc" * 0x3C],
                            "setup": net_to_platform_setup(platform, dw_ok)})
    return out


def bans_setup(bans):
    def run(w):
        for i, xuid in enumerate(bans):
            w.write(BANS + 0x10 * i, struct.pack("<Qi", xuid, i))
    return run


def ban_inputs():
    rng = random.Random(8606)
    full = [rng.getrandbits(64) for _ in range(16)]
    out = []
    for bans in ((), (0,) * 16, (5,), full, full[:7], (0xFFFFFFFFFFFFFFFF,), (1 << 32, 1)):
        for xuid in (0, 1, 5, 1 << 32, 0xFFFFFFFFFFFFFFFF, full[0], full[6], full[15], full[3] ^ 1, 0x100000005):
            out.append({"args": [xuid & 0xFFFFFFFF, xuid >> 32], "setup": bans_setup(bans)})
    return out


CASES += [
    {"name": "Party_MsgPrint", "ret": "void", "builds": SERVER, "inputs": msg_print_inputs(),
     "fakes": {"NET_OutOfBandPrint": returns(1)}, "observe": {"NET_OutOfBandPrint": "iiiiiis"}},
    {"name": "Party_NetAdrToPlatformNetAdr", "ret": "bool", "builds": SERVER, "inputs": net_to_platform_inputs(),
     "fakes": {**ASSERT_FAKE, "dwNetadrToCommonAddr": lambda mu: JOIN["dw_ok"], "Com_PrintWarning": returns(None)},
     "observe": {"dwNetadrToCommonAddr": "iiiiiqii", "Com_PrintWarning": "isiiii"}},
    {"name": "Party_IsInTempBannedXuidList", "ret": "int", "builds": SERVER, "inputs": ban_inputs()},
]
