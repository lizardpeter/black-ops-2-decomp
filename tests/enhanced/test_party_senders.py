"""P0189: "rejoin", "profiles", "voicefail" and "localJoinFailed" are taken from the lobby's host only (B0323-B0325).

- Store MP: every differential input of the four handlers (tests/differential/test_party_store.py: made-up lobbies whose
  hosts' addresses turn up in one another and in the sender's) is run original and enhanced. When the sender is the host,
  or the host of the party being joined (the exe's own two functions say so), both do the same; otherwise the enhanced
  one changes nothing and sends nothing. Each handler gets both kinds.
- Both modes: one lobby, with a sender that is its host, the host of the party being joined, a stranger, and a stranger
  while the lobby waits for another host. The original acts on every one of them; the enhanced build on the first two.
- The runtime sends the exe's four handlers to these.
"""
import struct

import test_party_store as T
from harness import OBJECTS
from store_globals import STORE_BUILDS

PATCH = "P0189"
BUILDS = list(STORE_BUILDS)
NAMES = ("PartyClient_HandleReconnect", "PartyClient_HandleProfilesMsg", "Party_HandleVoiceFailMsg",
         "PartyClient_HandleLocalJoinFailed")
HOST, JOINING, STRANGER = ((ip, 3074, 4, 0, 0) for ip in (0x0100000A, 0x0200000A, 0x0300000A))


def packed(ip, port, kind, net, server):
    return struct.pack("<IHxxiiHxx", ip, port, kind, net, server)


def check_redirected(ctx):
    exe, table = ctx.m.images[0], ctx.recon.exports["t6_redirects"]
    count, = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(table, 8)))
    entries = {}
    for k in range(count):
        rva, target = struct.unpack("<QQ", bytes(ctx.m.mu.mem_read(table + 8 + 32 * k, 16)))
        entries[exe.base + rva] = target
    for name in NAMES:
        assert entries.get(ctx.original(name)) == ctx.enhanced(name), f"the game runs its own {name}"


def quiet(ctx, observed):
    """The calls observed, apart from the handlers' own tests before they act."""
    tests = set(ctx.hooks({"IsServerRunning": None}))
    return not [c for c in observed if c[0] not in tests]


def check_the_host_is_heard_as_before(ctx):
    if ctx.build != "t6mp_msstore":
        return  # the inputs are written with Store MP's addresses
    for name in NAMES:
        case = next(c for c in T.CASES if name in c["name"])
        fakes, observe = ctx.hooks(case.get("fakes")), ctx.hooks(case.get("observe"))
        ctx.m.reset_imports()
        ctx.imports(case.get("imports") or {})
        heard = dropped = 0
        for i, one in enumerate(case["inputs"]):
            args, setup = one["args"], one["setup"]
            fromHost = any(ctx.m.call(ctx.original(test), [args[0], args[2]], "int", setup)[0]
                           for test in ("Party_PacketIsFromHost", "Party_PacketIsFromPotentialHost"))
            got = ctx.m.call(ctx.enhanced(name), args, "void", setup, fakes, observe)
            if fromHost:
                want = ctx.m.call(ctx.original(name), args, "void", setup, fakes, observe)
                assert got[0] == want[0], f"{name} input {i}: {got[0]}, the original {want[0]}"
                assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), f"{name} input {i}: other writes"
                kinds = {va: k.split(":")[-1] for va, k in observe.items() if isinstance(k, str)}
                calls = [(ctx.canon.code(c[0]), *(ctx.canon.code(x) if k == "q" and isinstance(x, int) else x
                          for k, x in zip(kinds.get(c[0], ""), c[1:]))) for c in got[3]]
                assert calls == want[3], f"{name} input {i}: calls {calls}, the original {want[3]}"
                heard += 1
            else:
                assert not got[2] and quiet(ctx, got[3]), f"{name} input {i}: acted on a stranger's message"
                dropped += 1
        assert heard > 20 and dropped > 20, f"{name}: {heard} from the host, {dropped} not"


PARTY = OBJECTS + 0x100000
SESSION, ADDRESS, MSG = (OBJECTS + o for o in (0x110000, 0x118000, 0x119000))
ACTS = {"PartyClient_HandleReconnect": "PartyProber_StartInvite", "PartyClient_HandleProfilesMsg": "NET_OutOfBandPrint",
        "Party_HandleVoiceFailMsg": "Party_SetVoiceConnectivityBits",
        "PartyClient_HandleLocalJoinFailed": "StoreSetControllerInUse"}


def lobby(sender, joining):
    def setup(w, rnd=None):
        data = bytearray(T.PARTY_SIZE)
        struct.pack_into("<QQ", data, 0, SESSION, SESSION + 0x1000)
        data[0x9F38:0x9F4C], data[0x9FB8:0x9FCC] = packed(*HOST), packed(*JOINING)
        struct.pack_into("<4i", data, 0xA08C, 0, joining, not joining, 1)  # areWeHost, joining, inParty, active
        w.write(PARTY, bytes(data))
        w.write(ADDRESS, packed(*sender))
        w.write(T.TLS_BLOCK + 0xB0, struct.pack("<Q", T.VALUES))
        w.write(T.VALUES, struct.pack("<QQQQQ", 0, 0, 0, 0, T.CMDARGS))
        w.u32(T.CMDARGS + 0xA8, 2)
        w.u64(T.CMDARGS + 0xC8, T.ARGV)
        for i in range(3):
            w.write(T.ARGTEXT + 0x40 * i, b"3\0")
            w.u64(T.ARGV + 8 * i, T.ARGTEXT + 0x40 * i)
    return setup


def check_strangers_are_not_heard(ctx):
    senders = {"the host": (HOST, 0, True), "the host being joined": (JOINING, 1, True),
               "a stranger": (STRANGER, 0, False), "a stranger, while joining": (STRANGER, 1, False),
               "the host of another party": (JOINING, 0, False)}
    nothing = lambda mu: 0
    fakes = ctx.hooks({**{n: nothing for n in ACTS.values()}, "IsServerRunning": nothing, "MSG_ReadData": nothing,
                       "MSG_ReadByte": lambda mu: 6, "MSG_ReadBit": nothing, "va": nothing})
    ctx.imports({"atoi": (lambda m, mu: 3, 1)})
    for name in NAMES:
        acts = ctx.hooks({ACTS[name]: "i"})
        for who, (sender, joining, heard) in senders.items():
            args = [("q", PARTY), 0, ("q", ADDRESS), ("q", MSG)]
            for build, va, acting in (("original", ctx.original(name), True), ("enhanced", ctx.enhanced(name), heard)):
                got = ctx.m.call(va, args, "void", lobby(sender, joining), fakes, acts)
                assert not isinstance(got[0], str), f"{name} from {who}, {build}: {got[0]}"
                assert len(got[3]) == acting, f"{name} from {who}, {build}: {len(got[3])} calls of {ACTS[name]}"
                if not acting:
                    assert not got[2], f"{name} from {who}, {build}: wrote {len(got[2])} bytes"


CHECKS = [check_redirected, check_the_host_is_heard_as_before, check_strangers_are_not_heard]
