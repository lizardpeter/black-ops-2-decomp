"""server/sv_snapshot.cpp: SV_SendMessageToClient (Store MP 1403DBE50, with SV_AdjustRateForClient inlined), and
server_mp/sv_snapshot_mp.cpp: SV_RateMsec (Store MP 1403E0CA0). ZM's are the same code (tools/match/twins.py).

One client, in every state that matters: loopback or the internet, a LAN, online or offline session, few or many
messages behind, fragments left or not and reliable or not, a reason to drop it, and the last second's messages adding
up to more or less than its rate. The compression, the transmits and the heuristic are faked and observed.
"""
import random
import struct

from harness import OBJECTS
from unicorn import x86_const as x86

BUILDS = ["t6mp_msstore"]
# where the build keeps what the functions use (Store MP's; tests/enhanced/test_snapshot_send.py puts another's here)
AT = {"svs": 0x142FFD580, "sv": 0x14210A6C0, "session": 0x143ED9A14, "throttled": 0x1420FA550,
      "clock started": 0x14449E974, "clock base": 0x1421E448C}
CLIENT, MESSAGE, DATA, DVAR, TEXT = OBJECTS, OBJECTS + 0x50000, OBJECTS + 0x51000, OBJECTS + 0x52000, OBJECTS + 0x53000
FRAME = 0x2A40
state = {}
rng = random.Random(0xB248)


def transmit(mu):
    """Netchan_Transmit: the next message has the next number"""
    chan = mu.reg_read(x86.UC_X86_REG_RCX)
    n, = struct.unpack("<i", bytes(mu.mem_read(chan, 4)))
    mu.mem_write(chan, struct.pack("<i", n + 1))
    mu.mem_write(chan + 0x3C, struct.pack("<i", state["fragments"]))
    return 1


def fragment(mu):
    """SV_Netchan_TransmitNextFragment: one fewer to go; the client may go away"""
    chan = mu.reg_read(x86.UC_X86_REG_RDX)
    left, = struct.unpack("<i", bytes(mu.mem_read(chan + 0x3C, 4)))
    mu.mem_write(chan + 0x3C, struct.pack("<i", max(0, left - 1)))
    if left == 2:
        mu.mem_write(chan + 0xF0, struct.pack("<i", 9))
    if state["leaves"] == left:
        mu.mem_write(CLIENT, bytes(4))
    return 1


def setup(connection=5, address=4, session=4, behind=1, delta=None, fragments=0, reliable=0, flush=0, drop=0, own=0,
          throttled=None, heuristic=100, size=300, leaves=-1, sent=None, rate=5000, count=32, sequence=200, now=100000,
          dedicated=0):
    def go(w):
        state.update(fragments=fragments, leaves=leaves, heuristic=heuristic, size=size, dedicated=dedicated)
        w.write(CLIENT, bytes([0x5A]) * 0x748)
        w.write(CLIENT, struct.pack("<iii", connection, 1, sequence + 1 - behind if delta is None else delta))
        w.write(CLIENT + 0xC, struct.pack("<i", 7))
        w.write(CLIENT + 0x18, struct.pack("<i", sequence))
        w.write(CLIENT + 0x30 - 8, struct.pack("<iii", 0, 0, address))
        w.write(CLIENT + 0x54, struct.pack("<ii", 0, 1))
        w.write(CLIENT + 0x68, struct.pack("<Q", DATA if own else 0x1234))
        w.write(CLIENT + 0x108, struct.pack("<i", 3))
        w.write(CLIENT + 0x740, struct.pack("<Q", TEXT if drop else 0))
        w.write(CLIENT + 0x580C, struct.pack("<ii", -1, -1))
        w.write(CLIENT + 0x2FC28, struct.pack("<i", rate))
        for i in range(32):
            size_, ago = (sent or [(0, 0)])[i % len(sent or [0])]
            w.write(CLIENT + 0x5818 + FRAME * ((sequence - i) & 31) + 0x2A14,
                    struct.pack("<iiiiiii", 1, 2, 3, 4, now - ago, 6, size_))
        w.write(TEXT, b"EXE_REASON\0")
        w.write(DATA, bytes(range(64)))
        w.write(MESSAGE, struct.pack("<iiQQiiiiiiii", 0, 0, DATA, 0, 0x20000, 64, 0, 0, 0, 0, flush, 1))
        w.write(AT["svs"] + 4, struct.pack("<ii", count, 31))
        w.write(AT["svs"] + 0xB84, struct.pack("<i", 50000))
        w.write(AT["svs"] + 0xBC0, struct.pack("<iii", 11, 22, 33))
        w.write(AT["sv"] + 0xA69C, struct.pack("<i", 1000))
        w.write(AT["session"], struct.pack("<i", session))
        w.write(AT["clock started"], struct.pack("<i", 1))   # Sys_Milliseconds: started, at 0
        w.write(AT["clock base"], struct.pack("<i", 0))
        w.write(AT["throttled"], struct.pack("<Q", 0 if throttled is None else DVAR))
        w.write(DVAR + 0x18, struct.pack("<i4xi", 1, throttled or 0))
        state["now"] = now
    return go


CALLS = {"MSG_WriteBitsCompress": "bqiq", "Netchan_Transmit": "qiqb", "SV_DropClient": "qsb",
         "SV_Netchan_TransmitNextFragment": "qq", "SV_SnapshotRateHeuristic": "", "Com_IsDedicatedServer": ""}
FAKES = {"MSG_WriteBitsCompress": lambda mu: state["size"], "Netchan_Transmit": transmit, "SV_DropClient": lambda mu: None,
         "SV_Netchan_TransmitNextFragment": fragment, "SV_SnapshotRateHeuristic": lambda mu: state["heuristic"],
         "Com_IsDedicatedServer": lambda mu: state["dedicated"]}
IMPORTS = {"winmm.dll!timeGetTime": (lambda m, mu: mu.reg_write(x86.UC_X86_REG_RAX, state["now"]), 0)}
LOOPBACK, INTERNET = 2, 4
BUSY, HEAVY = [(500, 0), (500, 100), (500, 300)], [(900, 0), (900, 100), (900, 200), (900, 2000)]
SENDS = [dict(kw) for kw in (
    {}, {"heuristic": 50}, {"connection": 1}, {"connection": 3}, {"connection": 4}, {"session": 2}, {"session": 0},
    {"address": LOOPBACK}, {"address": LOOPBACK, "session": 0}, {"address": LOOPBACK, "throttled": 1},
    {"address": LOOPBACK, "throttled": 0}, {"address": LOOPBACK, "throttled": 1, "session": 0},
    {"address": LOOPBACK, "session": 2, "throttled": 1}, {"delta": -1}, {"delta": 0}, {"behind": 5}, {"behind": 6},
    {"behind": 7, "heuristic": 50}, {"behind": 9}, {"behind": 25}, {"behind": 40}, {"drop": 1}, {"own": 1},
    {"sent": BUSY}, {"sent": HEAVY}, {"sent": BUSY, "session": 2}, {"sent": HEAVY, "address": LOOPBACK},
    {"fragments": 3}, {"fragments": 3, "flush": 1}, {"fragments": 3, "flush": 1, "reliable": 1},
    {"fragments": 1, "flush": 1}, {"flush": 1}, {"fragments": 3, "flush": 1, "leaves": 2},
    {"fragments": 3, "flush": 1, "leaves": 3, "reliable": 1}, {"fragments": 3, "flush": 1, "sent": HEAVY})]
RATES = [dict(sent=[(rng.choice((-1, 0, 60, 200, 700, 1400)), rng.randrange(0, 1400)) for _ in range(rng.randrange(1, 32))],
              rate=rng.choice((1000, 2500, 5000, 25000)), count=rng.choice((0, 1, 8, 32)),
              sequence=rng.choice((0, 1, 5, 31, 32, 900)), now=rng.choice((500, 100000)))
         for _ in range(60)] + [{"dedicated": 1}, {"session": 2}, {"address": LOOPBACK}, {"session": 6}]
CASES = [
    {"name": "SV_SendMessageToClient", "ret": "void", "builds": BUILDS, "observe": CALLS, "fakes": FAKES,
     "imports": IMPORTS, "inputs": [{"args": [MESSAGE, CLIENT, kw.get("reliable", 0)], "setup": setup(**kw)} for kw in SENDS]},
    {"name": "SV_RateMsec", "ret": "int", "builds": BUILDS, "fakes": FAKES, "imports": IMPORTS,
     "inputs": [{"args": [CLIENT, 0], "setup": setup(**kw)} for kw in RATES]},
]
