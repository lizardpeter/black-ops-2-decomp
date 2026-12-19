"""client/cl_input.cpp (Store MP and ZM): IN_Stance_Up, the stance key's release.

The Store inlines the connection state check, IN_KeyUp, CL_GetLocalClientGlobals and the KB_PRONE/KB_DOWN test, and
calls CG_IsSprinting (faked: a scripted answer, its argument not compared since link-time code generation dropped it).
The inputs cover the connection state either side of CA_CONNECTED, the stance key's button in every state against
the releasing key (holding it, held by the other key too, not holding it) with and without a time, the driver flag
with the vehicle buttons in any state, the temporary-stance buttons, sprinting or not, and every stance, stance to
return to and held flag. tests/test_cl_input.py covers the server's.
"""
import random
import struct

import symbols
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
CLIENTS = OBJECTS + 0x100000   # clientActive_t (the Store's is about 0x8A400 bytes)
KB_SIZE, NUM_BUTTONS = 0x18, 0x2D
KB = {"DOWN": 11, "PRONE": 28, "STANCE": 31, "VEHICLEMOVEDOWN": 41}
PS_EFLAGS = 0x88 + 0xFC
STANCE_HELD, STANCE, STANCE_POSITION = 0x2BE4, 0x2BE8, 0x2BEC
STATE = {}
rng = random.Random(0x140192940)


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def kbutton(down0=0, down1=0, downtime=0, msec=0, active=0, pressed=0, val=0.0):
    return struct.pack("<iiIIBBxxf", down0, down1, downtime & 0xFFFFFFFF, msec & 0xFFFFFFFF, active, pressed, val)


def random_kbutton(keys=(0, 0, 0, 5, 9, 13)):
    return kbutton(rng.choice(keys), rng.choice(keys), rng.choice([0, 1000, 5000]), rng.choice([0, 3, 16, 50]),
                   rng.randrange(2), rng.randrange(2), rng.choice([0.0, 1.0, 0.05, 0.5]))


def setup(build, p):
    def run(w):
        STATE.clear()
        STATE.update(sprinting=p["sprinting"])
        w.write(va(build, "clientUIActives") + 8, struct.pack("<i", p["connection"]))
        w.write(va(build, "cl_maxLocalClients"), struct.pack("<i", 1))
        w.write(va(build, "clients"), struct.pack("<Q", CLIENTS))
        w.write(va(build, "frame_msec"), struct.pack("<i", p["frameMsec"]))
        kb = va(build, "t6s@client/cl_input.cpp@@playersKb")
        for name, data in p["kb"].items():
            w.write(kb + KB[name] * KB_SIZE, data)
        w.write(CLIENTS + PS_EFLAGS, struct.pack("<I", p["eFlags"]))
        w.write(CLIENTS + STANCE_HELD, struct.pack("<B", p["held"]))
        w.write(CLIENTS + STANCE, struct.pack("<ii", p["stance"], p["position"]))
    return run


def params():
    out = []
    for _ in range(300):
        key = rng.choice([5, 9, 13])
        stance = rng.choice([kbutton(key, 0), kbutton(0, key), kbutton(key, 9), kbutton(13, key), random_kbutton()])
        stance = stance[:8] + struct.pack("<II", rng.choice([0, 1000, 6990]), rng.choice([0, 3, 50])) + stance[16:]
        vehicle = rng.choice([kbutton(key, 0, 1000, 3, 1), kbutton(0, key), random_kbutton()])
        out.append({"key": key, "time": rng.choice([0, 0, 7000]), "connection": rng.choice([5, 6, 6, 10]),
                    "frameMsec": rng.choice([16, 33, 7, 1]), "eFlags": rng.choice([0, 0x4000, 0x4001, 0x8000]),
                    "kb": {"STANCE": stance, "VEHICLEMOVEDOWN": vehicle, "DOWN": random_kbutton(),
                           "PRONE": kbutton(active=rng.choice([0, 0, 1]))},
                    "sprinting": rng.randrange(2), "held": rng.randrange(2), "stance": rng.randrange(4),
                    "position": rng.randrange(4)})
    return out


FAKES = {"CG_IsSprinting": lambda mu: STATE["sprinting"]}
OBSERVE = {"CG_IsSprinting": "x"}


def by_build(build):
    return {"fakes": FAKES, "observe": OBSERVE,
            "inputs": [{"args": [0, p["key"], p["time"]], "setup": setup(build, p)} for p in params()]}


STORE = {b: by_build(b) for b in BUILDS}  # test_cl_input.py's IN_Stance_Up case uses these
