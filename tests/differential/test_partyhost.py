"""client_mp/partyhost.cpp: PartyHost_HandleJoinPartyRequest (server 0052CE20, Store MP 1401E7820) and
Party_CloseDWConnectionIfDone (server 005249D0; the Store inlines it into the handler).

The join request is a real message: msg_t sits in OBJECTS (its read position and overflow flag are compared after the
call) over bytes in scratch, read by the exe's own MSG_Read* functions in both runs (both builds' go through
_BigShort/_BigLong/_BigLong64, pointed at the no-swap functions their startup picks on a PC). The read sequence is the
test's spine: every subparty entry and every bit of the ban loop moves the read position, so an extra or missing read
shows as a different msg_t afterwards. The replies are observed with the text va() made of them (real va: the server
fakes Sys_GetValue, the Store points the thread's value table at a scratch va_info_t).

PartyHost_AttemptJoinParty is faked: it accepts or fails as the input says and sets response.challenge from netVersion
and the party pointer, which the accept message prints, so those two arguments are checked even where the server's
convention passes them in registers (EAX and ESI) that an observed call can't show. Its other arguments are observed,
except the ones a build doesn't pass (the Store leaves controllerIndex, playlistID and clientChangeList unset; the
server never passes lanChalRespKey).

Only requests the code is defined on are compared. A subparty count of 19 or more (B0120) overruns the stack array
(18 still fits: the server's bounds assert fires, faked to carry on, and the Store has none), and a request that ends
before the ban loop does never leave it (B0134): what either does next depends on the stack and the
instruction limit, not on the code. tests/enhanced/test_partyhost.py checks the fixes for both.
"""
from store_globals import at, store_build  # Store MP globals at the build under test
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH, TLS_BLOCK
from test_q_shared import ASSERT_FAKE, VA_INFO, returns

SERVER, STORE = "CoDMPServer_PC", store_build()  # the Store build under test (store_globals)
BOTH = [SERVER, STORE]
ADDR = {
    SERVER: {"g_lobbyData": 0x01316820, "lobbyBans": 0x9290, "partyId": 0x9528, "hostNum": 0x9408,
             "party_disconnectPlayerOnJoinFailed": 0x013162C0, "g_clientPlatform": 0x07AC40C8,
             "_BigShort": 0x07A8DCC0, "_BigLong": 0x07A8DCC4, "_BigLong64": 0x07A8DCB0,
             "ShortNoSwap": 0x0078DCE0, "LongNoSwap": 0x00834010, "Long64NoSwap": 0x0078DDD0},
    STORE: {"g_lobbyData": at(0x142D72DE0), "lobbyBans": 0x9E30, "partyId": 0xA0CC, "hostNum": 0x9FA8,
            "party_disconnectPlayerOnJoinFailed": at(0x140E630B8),
            # the swap pointers MSG_ReadShort/Long/Int64 call through (1403AD2D4, 1403AD3B1, 1403AD540) and the
            # no-swap functions its startup stores in them (14029BF9B, 140721570): movzx eax, cx / mov eax, ecx /
            # return the argument
            "_BigShort": at(0x1441C4FA8), "_BigLong": at(0x1441C4FA0), "_BigLong64": at(0x1441B2F38),
            "ShortNoSwap": at(0x140471A70), "LongNoSwap": at(0x140471A80), "Long64NoSwap": at(0x1400DEAB0)},
}
PARTY = OBJECTS + 0x100000   # the party (0xBE70 bytes covers both builds' PartyData_s)
MSG = OBJECTS + 0x80000      # msg_t
DVAR = OBJECTS + 0x90000     # party_disconnectPlayerOnJoinFailed's dvar
VALUES = OBJECTS + 0x98000   # the Store thread's value table (Sys_GetValue): [1] is its va_info_t
DATA = SCRATCH + 0x40000     # the message's bytes
REASON = SCRATCH + 0x60000   # PartyHost_AttemptJoinParty's failure reason
FORCED = SCRATCH + 0x60100   # the server's party_forceJoinFailureReason string
STATE = {}

NA_LOOPBACK, NA_IP = 2, 4
CLIENT_PLATFORM_PC, CLIENT_PLATFORM_XENON = 0, 2


def netadr(ip=(10, 0, 0, 7), port=3074, type_=NA_IP, local_net_id=0, server_id=0):
    return struct.pack("<4sH2xiiH2x", bytes(ip), port, type_, local_net_id, server_id)


def netadr_args(build, adr):
    """A netadr_t passed by value: five words on the server, a pointer to the caller's copy in the Store."""
    return list(struct.unpack("<5I", adr)) if build == SERVER else [adr]


def join_message(net_version=0x82B, checksum=0x1234ABCD, playlist_version=7, lan_key=0x0123456789ABCDEF,
                 playlist_id=3, ping=48, client_changelist=1511408, subparties=(), xuids=()):
    """The request's bytes as PartyHost_HandleJoinPartyRequest reads them: the header, one byte/long/float per
    subparty, then the ban loop's bits (one byte holds them: a 1 per xuid, then the 0 that ends it) and the xuids."""
    assert len(xuids) < 8
    out = struct.pack("<iiiQBhiB", net_version, checksum, playlist_version, lan_key, playlist_id, ping,
                      client_changelist, len(subparties))
    for count, start, skill in subparties:
        out += struct.pack("<Bif", count, start, skill)
    return out + bytes([(1 << len(xuids)) - 1]) + b"".join(struct.pack("<Q", x) for x in xuids)


def write_msg(w, data):
    """msg_t over `data`: 0x30 bytes on the server, 0x38 in the Store (data and splitData widen)."""
    w.write(DATA, data)
    if w.m.x64:
        w.write(MSG, struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, len(data), len(data), 0, 0, 0, 0, 0, 0))
    else:
        w.write(MSG, struct.pack("<iiIIiiiiiiii", 0, 1, DATA, 0, len(data), len(data), 0, 0, 0, 0, 0, 0))


def common_setup(w, platform=CLIENT_PLATFORM_PC):
    build = STORE if w.m.x64 else SERVER
    a = ADDR[build]
    STATE["x64"] = w.m.x64
    for ptr, fn in (("_BigShort", "ShortNoSwap"), ("_BigLong", "LongNoSwap"), ("_BigLong64", "Long64NoSwap")):
        w.ptr(a[ptr], a[fn])
    if w.m.x64:
        w.write(TLS_BLOCK + 0xB0, struct.pack("<Q", VALUES))
        w.write(VALUES, struct.pack("<QQ", 0, VA_INFO))
    else:
        w.u32(a["g_clientPlatform"], platform)
    return build, a


def setup(data, accept=True, reason=b"netcode", challenge_salt=0, bans=(), disconnect=1, members=0, dw_ok=1,
          forced=b"", party_id=41, host_num=5):
    def run(w):
        build, a = common_setup(w)
        write_msg(w, data)
        party = bytearray(0xBE70)
        struct.pack_into("<i", party, a["partyId"], party_id)
        struct.pack_into("<i", party, a["hostNum"], host_num)
        w.write(PARTY, bytes(party))
        for i, xuid in enumerate(bans):
            w.write(a["g_lobbyData"] + a["lobbyBans"] + 0x10 * i, struct.pack("<Qi", xuid, 1000 + i))
        dvar = bytearray(0x60)
        struct.pack_into("<i", dvar, 0x18 if w.m.x64 else 0x10, 1)  # DVAR_TYPE_BOOL
        dvar[0x20 if w.m.x64 else 0x18] = disconnect
        w.write(DVAR, bytes(dvar))
        w.ptr(a["party_disconnectPlayerOnJoinFailed"], DVAR)
        w.write(REASON, reason + b"\0")
        w.write(FORCED, forced + b"\0")
        STATE.update(accept=accept, salt=challenge_salt, members=members, dw_ok=dw_ok)
    return run


def _u(mu, va, size):
    return struct.unpack("<Q" if size == 8 else "<I", bytes(mu.mem_read(va, size)))[0]


def attempt_join_party(mu):
    """PartyHost_AttemptJoinParty: party in RCX (ESI on the server), netVersion in R9 (EAX), response the last
    argument (the Store's 13th, the server's 14th stack word: lanChalRespKey isn't passed there)."""
    if STATE["x64"]:
        party, net_version = mu.reg_read(x86.UC_X86_REG_RCX), mu.reg_read(x86.UC_X86_REG_R9) & 0xFFFFFFFF
        response = _u(mu, mu.reg_read(x86.UC_X86_REG_RSP) + 8 + 8 * 12, 8)
        mu.mem_write(response, struct.pack("<Q", 0 if STATE["accept"] else REASON))
        challenge_at = response + 8
    else:
        party, net_version = mu.reg_read(x86.UC_X86_REG_ESI), mu.reg_read(x86.UC_X86_REG_EAX)
        response = _u(mu, mu.reg_read(x86.UC_X86_REG_ESP) + 4 + 4 * 13, 4)
        mu.mem_write(response, struct.pack("<I", 0 if STATE["accept"] else REASON))
        challenge_at = response + 4
    challenge = (net_version * 0x10001 + (party & 0xFFFFFFFF) + STATE["salt"]) & 0xFFFFFFFF
    mu.mem_write(challenge_at, struct.pack("<I", challenge))
    return 1 if STATE["accept"] else 0


FAKES = {**ASSERT_FAKE, "Sys_GetValue": returns(VA_INFO), "NET_OutOfBandPrint": returns(1),
         "PartyHost_AttemptJoinParty": attempt_join_party,
         "dwNetadrToCommonAddr": lambda mu: STATE["dw_ok"],
         "Party_CountMembersAtAddr": lambda mu: STATE["members"],
         "dwCloseConnection": returns(1),
         "Com_DPrintf": returns(None), "Com_PrintWarning": returns(None),
         "Dvar_GetString": returns(FORCED)}
SEEN = {"NET_OutOfBandPrint": "iiiiiis",
        # controllerIndex, from (5 words), msgChecksum, playlistVersion, playlistID, ping, newSubPartyCount,
        # clientChangeList (the subparties and the response are pointers into the caller's frame)
        "PartyHost_AttemptJoinParty": "iiiiiiiiiiiixx",
        "dwNetadrToCommonAddr": "iiiiixii", "Party_CountMembersAtAddr": "qiiiiii", "dwCloseConnection": "x",
        "Com_DPrintf": "is", "Com_PrintWarning": "is", "Dvar_GetString": "i"}
STORE_FAKES = {"NET_OutOfBandPrint": returns(1), "PartyHost_AttemptJoinParty": attempt_join_party,
               "dwNetadrToCommonAddr": lambda mu: STATE["dw_ok"],
               "Party_CountMembersAtAddr": lambda mu: STATE["members"], "dwCloseConnection": returns(1)}
STORE_SEEN = {"NET_OutOfBandPrint": "ixs",
              # party, controllerIndex (unset), from (pointer), netVersion, msgChecksum, playlistVersion, playlistID
              # (unset), lanChalRespKey, ping, newSubPartyCount, clientChangeList (unset), subparties, response
              "PartyHost_AttemptJoinParty": "qxxiiixqiixxx",
              # the address (pointer), the buffer, its size (the Store leaves R8 unset) and the null security id
              "dwNetadrToCommonAddr": "xxxq", "Party_CountMembersAtAddr": "qxi", "dwCloseConnection": "x",
              "Com_IsDedicatedServer": ""}


def subparties(n, seed=0):
    return tuple(((i * 7 + seed) % 256, 1700000000 + 97 * i + seed, 0.125 * i - 1.5) for i in range(n))


def request_inputs():
    """(message, setup options, from) per behaviour the handler has."""
    lo = netadr(type_=NA_LOOPBACK, ip=(127, 0, 0, 1))
    out = [
        # accepted: no subparties, a few, the most an array holds (17 entries is the last in range), with xuids
        (join_message(), {}, netadr()),
        (join_message(subparties=subparties(3)), {}, netadr()),
        (join_message(subparties=subparties(17, 5), xuids=(0x1100000000000001,)), {"bans": (5, 6)}, netadr()),
        (join_message(subparties=subparties(18, 9)), {}, netadr()),
        (join_message(subparties=subparties(1), xuids=(1, 2, 3, 4, 5, 6, 7)), {}, netadr()),
        (join_message(net_version=0x7FFFFFFF, checksum=-1, ping=-1, playlist_id=255, client_changelist=-5,
                      lan_key=0xFFFFFFFFFFFFFFFF), {"party_id": -3, "host_num": 17, "challenge_salt": 9}, netadr()),
        # a loopback address isn't handed to DemonWare
        (join_message(subparties=subparties(2)), {}, lo),
        # DemonWare doesn't know the address: rejected before anything is read
        (join_message(), {"dw_ok": 0}, netadr()),
        # failed: the reason goes back; the DemonWare connection is closed when nobody else is at the address and
        # party_disconnectPlayerOnJoinFailed is set
        (join_message(), {"accept": False}, netadr()),
        (join_message(subparties=subparties(4)), {"accept": False, "reason": b"netchecksum", "members": 1}, netadr()),
        (join_message(), {"accept": False, "reason": b"playlistid", "disconnect": 0}, netadr()),
        (join_message(), {"accept": False, "reason": b"", "disconnect": 1, "members": 0}, lo),
        # banned: the second xuid is in the lobby's list (xuid 0 never is, even where an empty slot holds 0)
        (join_message(xuids=(7, 0x2200000000000002, 9)), {"bans": (0, 0x2200000000000002)}, netadr()),
        (join_message(subparties=subparties(5), xuids=(0,)), {"bans": (0, 0, 0)}, netadr()),
        (join_message(xuids=(0x33,)), {"bans": tuple(range(0x24, 0x34))}, netadr()),
        # a request longer than what's read: the rest is left
        (join_message(subparties=subparties(2)) + b"tail", {}, netadr()),
    ]
    return out


def inputs():
    out = []
    for data, options, adr in request_inputs():
        for build in BOTH:
            out.append({"args": [PARTY, 0, *netadr_args(build, adr), MSG], "setup": setup(data, **options),
                        "builds": [build]})
    # the server's development dvar party_forceJoinFailureReason fails every join with its text (the Store has no
    # such dvar)
    for forced in (b"forced", b"x"):
        out.append({"args": [PARTY, 0, *netadr_args(SERVER, netadr()), MSG],
                    "setup": setup(join_message(subparties=subparties(2)), forced=forced), "builds": [SERVER]})
    return out


def close_setup(members, platform):
    def run(w):
        common_setup(w, platform)
        STATE["members"] = members
    return run


def close_inputs():
    out = []
    for members in (0, 1, 3):
        for platform in (CLIENT_PLATFORM_PC, 1, CLIENT_PLATFORM_XENON, 3):
            for adr in (netadr(), netadr(type_=NA_LOOPBACK, ip=(127, 0, 0, 1), port=28960, server_id=4)):
                out.append({"args": [PARTY, *netadr_args(SERVER, adr)], "setup": close_setup(members, platform)})
    return out


CASES = [
    {"name": "PartyHost_HandleJoinPartyRequest", "ret": "void", "builds": BOTH, "inputs": inputs(),
     "fakes": FAKES, "observe": SEEN, "by_build": {STORE: {"fakes": STORE_FAKES, "observe": STORE_SEEN}}},
    # server only: the Store inlines it into the handler (covered there)
    {"name": "Party_CloseDWConnectionIfDone", "ret": "void", "builds": [SERVER], "inputs": close_inputs(),
     "fakes": {"Party_CountMembersAtAddr": lambda mu: STATE["members"], "dwCloseConnection": returns(1)},
     "observe": {"Party_CountMembersAtAddr": "qiiiiii", "dwCloseConnection": "x"}},
]
