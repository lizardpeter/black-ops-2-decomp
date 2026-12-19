"""client/cl_input.cpp (Store MP and ZM): CL_CreateNewCommands, by name for either build.

test_cl_input.py's CL_CreateNewCommands case holds these for the Store builds (one case per function); its own Store
inputs use MP addresses. CL_CreateCmd is faked: it returns a command stamped with the client's serverTime and
cmdNumber, so where the caller stores it shows; MSG_SetDefaultUserCmd is faked and its arguments compared. The inputs
cover the connection state either side of CA_PRIMED, every migration state, the ring wrapping and cmdNumber
overflowing, and a server time equal to the last command's or not (tests/enhanced/test_command_rate.py relies on that).
"""
import random
import struct

from unicorn import x86_const as x86

import symbols
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
CLIENTS = OBJECTS + 0x100000  # clientActive_t (0x8A400 bytes in the Store)
CMDS, CMD_NUMBER, SERVER_TIME, CMD_SIZE = 0x42CC4, 0x44AC4, 0x2ABC, 0x3C
STATE = {}
rng = random.Random(0x1401954D0)


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def create_cmd(mu):
    """CL_CreateCmd's fake (x64): the hidden result buffer gets the serverTime, the cmdNumber and a marker."""
    out = mu.reg_read(x86.UC_X86_REG_RCX)
    n, = struct.unpack("<i", bytes(mu.mem_read(CLIENTS + CMD_NUMBER, 4)))
    t, = struct.unpack("<i", bytes(mu.mem_read(CLIENTS + SERVER_TIME, 4)))
    STATE["machine"].program_write(out, struct.pack("<iiI", t, n, 0xA5A5A5A5) + bytes(range(CMD_SIZE - 12)))
    return out


def setup(build, p):
    def run(w):
        STATE.clear()
        STATE["machine"] = w.m
        ui = va(build, "clientUIActives")
        w.write(ui + 8, struct.pack("<i", p["state"]))
        w.write(ui + 0x10, struct.pack("<i", p["migration"]))
        w.write(va(build, "clients"), struct.pack("<Q", CLIENTS))
        w.write(va(build, "cl_maxLocalClients"), struct.pack("<i", 1))
        w.write(CLIENTS + CMD_NUMBER, struct.pack("<i", p["cmdNumber"]))
        w.write(CLIENTS + SERVER_TIME, struct.pack("<i", p["serverTime"]))
        last = CLIENTS + CMDS + (p["cmdNumber"] & 0x7F) * CMD_SIZE
        w.write(last, struct.pack("<I", p["lastTime"] & 0xFFFFFFFF) + bytes([0x5A]) * (CMD_SIZE - 4))
    return run


def params():
    out = []
    for _ in range(300):
        time = rng.choice([0, 1, 5000, 123456, 0x7FFFFFFF])
        out.append({"state": rng.choice([8, 9, 10, 10, 10]), "migration": rng.choice([0, 0, 0, 1, 2, 3]),
                    "cmdNumber": rng.choice([0, 1, 126, 127, 128, 5000, 0x7FFFFFFF]), "serverTime": time,
                    "lastTime": rng.choice([time, time, time - 1, time + 3, 0])})
    return out


FAKES = {"CL_CreateCmd": create_cmd, "MSG_SetDefaultUserCmd": lambda mu: None}
OBSERVE = {"CL_CreateCmd": "xi", "MSG_SetDefaultUserCmd": "qq"}


def by_build(build):
    return {"fakes": FAKES, "observe": OBSERVE,
            "inputs": [{"args": [0], "setup": setup(build, p)} for p in params()]}


STORE = {b: by_build(b) for b in BUILDS}  # test_cl_input.py's CL_CreateNewCommands case uses these
