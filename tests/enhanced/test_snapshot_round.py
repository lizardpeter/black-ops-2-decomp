"""P0060: SV_SendSnapshotRound is the send part of the Store's SV_SendClientMessages (MP).

Both run on the same host state: up to four clients in every connection state, due or not, fragments pending or not,
on loopback, the internet or as bots (test clients), with entities linked, broadcast, attached or flagged in each way
the position record tells apart, the byte budget running out before, between or after the two loops, msgInit set or
not, com_maxclients as an int or a float dvar. The callees are faked: SV_BuildClientSnapshot and
SV_WriteSnapshotToClient add a case's bytes to sv.bpsTotalBytes, and the fakes log the message each is handed (its
buffer, size, last entity and first word). Everything the original does after its send part (the demo snapshot, the
statistics, SV_ArchiveSnapshot) is faked too. The round must make the same calls with the same arguments and messages,
and leave the clients, the byte counters, lastClientSent and the position record as the original does; the
original's writes elsewhere (statistics) are its once-a-frame work, which the round leaves out.
"""
import random
import struct

from unicorn import x86_const as x86

import symbols
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0060"
CLIENT_SIZE = 0x4E380
ENTITIES = OBJECTS + 0x150000   # gentity_t, 0x368 each
BUFFERS = OBJECTS + 0x160000    # each client's netchan unsentBuffer, 0x100 apart
DVAR = OBJECTS + 0x1E0000
LOG = OBJECTS + 0x1F0000
S = {}
rng = random.Random(0x60)

# what the original SV_SendClientMessages calls after its send part (MP), faked: the demo snapshot test, the stats,
# the theater/killcam archive and the rest of the once-a-frame work
# (MP; ZM's are the same functions, paired by body, call target or call order)
AFTERS = {"t6mp_msstore": [0x1405D9D10, 0x1405F1220, 0x1405DA4C0, 0x1405F4E60, 0x140222480, 0x1407ED830, 0x1407ED570,
                           0x1407F6CF0, 0x1407F6B60, 0x1403D2300, 0x1403C5770, 0x140870AA2, 0x14039AEB0],
          "t6zm_msstore": [0x1405D9380, 0x1405F1120, 0x1405D9B30, 0x1405F4D60, 0x140223EE0, 0x1407EB370, 0x1407EB0B0,
                           0x1407F4830, 0x1407F46A0, 0x1403D23B0, 0x1403C5AB0, 0x14086E592, 0x14039B150]}
AFTER = []
BUILD = ["t6mp_msstore"]  # the build the running check is for


def va(name):
    hit = symbols.resolve(BUILD[0], name)
    assert hit, name
    return hit[0]


def arg(mu, i):
    return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])


def result(mu, v):
    mu.reg_write(x86.UC_X86_REG_RAX, v & 0xFFFFFFFFFFFFFFFF)


def log(m, tag, *values):
    n = struct.unpack("<I", bytes(m.mu.mem_read(LOG, 4)))[0]
    m.program_write(LOG + 8 + 40 * n, struct.pack("<Q", tag) + b"".join(struct.pack("<q", v) for v in values[:4])
                    + bytes(8 * (4 - len(values[:4]))))
    m.program_write(LOG, struct.pack("<I", n + 1))


def add_bytes(m, n):
    bps = va("sv") + 0xA69C
    total = struct.unpack("<i", bytes(m.mu.mem_read(bps, 4)))[0]
    m.program_write(bps, struct.pack("<i", total + n))


def msg_fields(mu, p):
    data, = struct.unpack("<Q", bytes(mu.mem_read(p + 8, 8)))
    maxsize, cursize = struct.unpack("<ii", bytes(mu.mem_read(p + 0x18, 8)))
    last, = struct.unpack("<i", bytes(mu.mem_read(p + 0x2C, 4)))
    first = struct.unpack("<i", bytes(mu.mem_read(data, 4)))[0] if data else 0
    return data, (maxsize << 32) | (cursize & 0xFFFFFFFF), last, first


def fake_build(mu):
    m = S["m"]
    log(m, 0xB1D, arg(mu, 0))
    add_bytes(m, S["p"]["buildBytes"])


def fake_write(mu):
    m = S["m"]
    log(m, 0x417E, arg(mu, 0), *msg_fields(mu, arg(mu, 1))[:3])
    log(m, 0x417F, arg(mu, 2) & 0xFF, arg(mu, 3) & 0xFF, msg_fields(mu, arg(mu, 1))[3])
    add_bytes(m, S["p"]["writeBytes"])


def fake_commands(mu):
    log(S["m"], 0xC0D, arg(mu, 0), *msg_fields(mu, arg(mu, 1)))


def fake_end(mu):
    log(S["m"], 0xE7D, arg(mu, 0), *msg_fields(mu, arg(mu, 1))[:2])


FAKES = {"Live_GetNecessaryBandwidth": lambda mu: S["p"]["bandwidth"], "SV_SetServerStaticHeader": lambda mu: None,
         "SV_RateMsec": lambda mu: S["p"]["rateMsec"], "SV_Netchan_TransmitNextFragment": lambda mu: 1,
         "SV_BuildClientSnapshot": fake_build, "SV_AddModifiedStats": lambda mu: None,
         "MSG_InitHuffman": lambda mu: None, "SV_UpdateServerCommandsToClient": fake_commands,
         "SV_WriteSnapshotToClient": fake_write, "SV_EndClientSnapshot": fake_end,
         "va": lambda mu: LOG + 0xF000,  # the profiler marker's name: the round doesn't format it
         }
OBSERVE = {"Live_GetNecessaryBandwidth": "i", "SV_SetServerStaticHeader": "", "SV_RateMsec": "q",
           "SV_Netchan_TransmitNextFragment": "qq", "SV_AddModifiedStats": "i", "MSG_InitHuffman": ""}


def setup(p):
    def run(w):
        S.clear()
        S.update(m=w.m, p=p)
        svs, sv = va("svs"), va("sv")
        w.write(svs + 0xB84, struct.pack("<i", p["time"]))
        w.write(svs + 0xB98, struct.pack("<Q", OBJECTS))
        w.write(va("com_maxclients"), struct.pack("<Q", DVAR))
        if p["dvarFloat"]:
            w.write(DVAR + 0x18, struct.pack("<i", 2))
            w.write(DVAR + 0x20, struct.pack("<f", p["count"] + 0.75))
        else:
            w.write(DVAR + 0x18, struct.pack("<i", 6))
            w.write(DVAR + 0x20, struct.pack("<i", p["count"]))
        w.write(va("t6s@server_mp/sv_snapshot_mp.cpp@@lastClientSent"), struct.pack("<i", p["lastClientSent"]))
        w.write(va("t6s@qcommon/msg.cpp@@msgInit"), struct.pack("<i", p["msgInit"]))
        w.write(va("t6s@universal/q_shared.cpp@@_BigLong"), struct.pack("<Q", va("LongNoSwap")))
        w.write(sv + 0xA69C, struct.pack("<i", 999))   # bpsTotalBytes and ubpsTotalBytes: reset first
        w.write(sv + 0xA6F4, struct.pack("<i", 999))
        w.write(sv + 0xA820, struct.pack("<i", p["archiveNext"]))
        for i, c in enumerate(p["clients"]):
            base = OBJECTS + CLIENT_SIZE * i
            w.write(base, struct.pack("<i", c["state"]))
            w.write(base + 0x30, struct.pack("<i", c["type"]))
            w.write(base + 0x54, struct.pack("<ii", c["fragments"], 0))
            w.write(base + 0x68, struct.pack("<Q", BUFFERS + 0x100 * i))
            w.write(base + 0x108, struct.pack("<i", c["lowestSend"]))
            w.write(base + 0x53A4, struct.pack("<i", c["lastCommand"]))
            w.write(base + 0x57A8, struct.pack("<Q", ENTITIES + 0x368 * i if c["entity"] else 0))
            w.write(base + 0x580C, struct.pack("<ii", c["nextSnapshot"], 0x5151))
            w.write(base + 0x4048C, struct.pack("<i", c["testClient"]))
            e = ENTITIES + 0x368 * i
            w.write(e + 0x18, struct.pack("<fff", 10.0 * i + 1, -2.5, 300.25))
            w.write(e + 0x3C, struct.pack("<fff", 5.0, 90.0 + i, 0.5))
            w.write(e + 0xBB, struct.pack("<B", c["linkFlags"]))
            w.write(e + 0xF8, struct.pack("<BBBBi", c["linked"], 0, c["svFlags"], 1, c["broadcast"]))
    return run


def params(n=400):
    out = []
    for _ in range(n):
        count = rng.choice([1, 2, 3, 4])
        time = rng.choice([5000, 123450, 60000])
        clients = []
        for _ in range(4):
            fragments = rng.choice([0, 0, 0, 3])
            clients.append({"state": rng.choice([0, 1, 2, 3, 4, 5, 5, 5]), "type": rng.choice([0, 2, 4, 4]),
                            "fragments": fragments,
                            "lowestSend": rng.choice([1, 2]), "lastCommand": rng.randrange(1 << 20),
                            "entity": rng.random() < 0.9, "nextSnapshot": time + rng.choice([-50, 0, 0, 1, 50]),
                            "testClient": rng.choice([0, 0, 1]), "linked": rng.choice([1, 1, 1, 0]),
                            "linkFlags": rng.choice([0, 0, 1]), "svFlags": rng.choice([0, 0, 1, 0x80, 0x81]),
                            "broadcast": rng.choice([0, 0, 0, 7000])})
        out.append({"count": count, "time": time, "clients": clients, "dvarFloat": rng.random() < 0.15,
                    "lastClientSent": rng.choice([-1, 0, 1, 2, 3]), "msgInit": rng.choice([1, 1, 0]),
                    "archiveNext": rng.choice([0, 5, 98, 99]), "bandwidth": rng.choice([160 * 4000, 160 * 900, 160 * 150, 0]),
                    "buildBytes": rng.choice([0, 200, 1000]), "writeBytes": rng.choice([0, 300, 1200]),
                    "rateMsec": rng.choice([-1, 0, 33])})
    return out


def kept(ctx, writes):
    """The writes the round must reproduce: clients, entities, buffers and the log; sv's byte counters and position
    record; lastClientSent."""
    sv = va("sv")
    last = va("t6s@server_mp/sv_snapshot_mp.cpp@@lastClientSent")
    ranges = [(OBJECTS, OBJECTS + 0x200000), (sv + 0xA69C, sv + 0xA6A0), (sv + 0xA6F4, sv + 0xA6F8),
              (sv + 0xA820, sv + 0xA824 + 100 * 0x1D8), (last, last + 4)]
    return {a: v for a, v in writes.items() if any(lo <= a < hi for lo, hi in ranges)}


def calls(ctx, got):
    return [(ctx.canon.code(c[0]),) + tuple(c[1:]) if isinstance(c[0], int) else c for c in got[3]]


def check_round_is_the_original_send(ctx):
    BUILD[0] = ctx.build
    AFTER[:] = AFTERS[ctx.build]
    fakes = ctx.hooks({**FAKES, **{a: (lambda mu: 0) for a in AFTER}})
    sends = archived = 0
    for k, p in enumerate(params()):
        s = setup(p)
        got = ctx.m.call(ctx.enhanced("SV_SendSnapshotRound"), [], "void", s, fakes, ctx.hooks(OBSERVE))
        want = ctx.m.call(ctx.original("SV_SendClientMessages"), [], "void", s, fakes, ctx.hooks(OBSERVE))
        assert not (isinstance(got[0], str) and got[0]), (k, got[0])
        assert not (isinstance(want[0], str) and want[0]), (k, want[0])
        g, w = kept(ctx, ctx.canon.writes(got[2])), kept(ctx, ctx.canon.writes(want[2]))
        assert g == w, (k, sorted(set(g) ^ set(w))[:6], [hex(a) for a in sorted(a for a in g if a in w and g[a] != w[a])][:6])
        assert calls(ctx, got) == [c for c in calls(ctx, want) if c[0] not in AFTER], k
        log_count = struct.unpack("<I", b"".join(g.get(LOG + i, b"\0") for i in range(4)))[0]
        sends += log_count > 0
        archived += any(a >= va("sv") + 0xA820 for a in g)
    assert sends > 100 and archived > 300, (sends, archived)


CHECKS = [check_round_is_the_original_send]
