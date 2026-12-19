"""client/cl_input.cpp (Store MP and ZM): CL_SendCmd with its inlined CL_ReadyToSendPacket.

CL_WritePacket is faked (its call recorded). Sys_IsLANAddress is faked by the address it is handed: true for a
10.x address, so passing the wrong address shows. The inputs cover demo playback, every connection state, the
migration states, the time since the last packet either side of one second, loopback, LAN and internet addresses,
and the time since the last sent packet either side of 33 ms, with the sequence wrapping the packet backup mask.
"""
import random
import struct

from unicorn.x86_const import UC_X86_REG_RCX

import symbols
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
CLIENTS = OBJECTS                 # clientActive_t (only outPackets and packetBackupMask are read)
OUT_PACKETS = OBJECTS + 0x1000    # outPacket_t[packetBackupCount]
CONNECTION = OBJECTS + 0x100000   # clientConnection_t (Store: netchan at 0x24558)
NETCHAN = 0x24558
STATE = {}
rng = random.Random(0x1401955B0)


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def is_lan(mu):
    adr = bytes(mu.mem_read(mu.reg_read(UC_X86_REG_RCX), 0x14))
    return int(adr[0] == 10)


def setup(build, p):
    def run(w):
        demo = va(build, "demo")
        w.write(demo + 0x88, struct.pack("<i", p["demoState"]))
        ui = va(build, "clientUIActives")
        w.write(ui + 8, struct.pack("<i", p["state"]))
        w.write(ui + 0x10, struct.pack("<i", p["migration"]))
        w.write(va(build, "clientConnections"), struct.pack("<Q", CONNECTION))
        w.write(va(build, "clients"), struct.pack("<Q", CLIENTS))
        w.write(va(build, "cl_maxLocalClients"), struct.pack("<i", 1))
        w.write(va(build, "cls") + 0x158, struct.pack("<i", p["realtime"]))
        w.write(CONNECTION + 8, struct.pack("<i", p["lastPacketSentTime"]))
        w.write(CONNECTION + NETCHAN, struct.pack("<i", p["sequence"]))
        w.write(CONNECTION + NETCHAN + 0x10, bytes(p["ip"]) + struct.pack("<HxxiiHxx", 28960, p["type"], 0, 0))
        w.write(CLIENTS + 0x40, struct.pack("<Q", OUT_PACKETS))
        w.write(CLIENTS + 0x54, struct.pack("<i", p["mask"]))
        for k, t in enumerate(p["sent"]):
            w.write(OUT_PACKETS + 0xC * k, struct.pack("<iii", 100 + k, 5000 + k, t))
    return run


def params():
    out = []
    for _ in range(400):
        realtime = rng.choice([50000, 123456, 1000, 33])
        mask = rng.choice([31, 15])
        sent = [realtime - rng.choice([0, 1, 16, 32, 33, 34, 100, 999, 1000, 5000]) for _ in range(mask + 1)]
        out.append({"demoState": rng.choice([0, 0, 0, 1, 2]), "state": rng.choice([1, 3, 6, 7, 8, 9, 10, 10, 10, 2]),
                    "migration": rng.choice([0, 0, 0, 1, 2, 3]), "realtime": realtime,
                    "lastPacketSentTime": realtime - rng.choice([0, 500, 999, 1000, 1001, 60000]),
                    "sequence": rng.choice([0, 1, 7, 32, 33, 1000, 0x7FFFFFFF]), "mask": mask, "sent": sent,
                    "ip": rng.choice([[10, 0, 0, 2], [8, 8, 8, 8], [192, 168, 1, 5]]),
                    "type": rng.choice([2, 4, 4, 4, 0, 1])})
    return out


FAKES = {"Sys_IsLANAddress": is_lan, "CL_WritePacket": lambda mu: None}
OBSERVE = {"CL_WritePacket": "i"}


def by_build(build):
    return {"fakes": FAKES, "observe": OBSERVE,
            "inputs": [{"args": [0], "setup": setup(build, p)} for p in params()]}


CASES = [{"name": "CL_SendCmd", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: by_build(b) for b in BUILDS}}]
