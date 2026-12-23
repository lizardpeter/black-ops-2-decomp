"""game/g_active.cpp: SpectatorThink (Store MP).

Pmove is faked: it notes the pmove_t it is given up to what is kept from the last one, and moves the player. The inputs
cover each button pressed, held and let go, both kinds of spectator, and those following somebody.
"""
import struct

from harness import OBJECTS
from test_bg_movement import STATE, case, f32, i32, noted, va

ENT, CLIENT, CMD = OBJECTS + 0x1000, OBJECTS + 0x2000, OBJECTS + 0x800
KEPT = 0x270  # pmove_t.proximity_data
BITS = (1 << 29, 1 << 18, 1 << 30)


def setup(s):
    r = s.rnd
    client = r.choice((0, 5, 17))
    s.w.write(ENT, i32(r.choice((client, client, client, 0x3FF, 0x400))))
    s.w.write(ENT + 0xF8, bytes([1]))
    s.w.u64(ENT + 0x158, CLIENT)
    s.ints(CLIENT + 0x18, (0, 0, 0, 1, 2, 3))
    s.floats(CLIENT + 0x28, 4000, 4000, 900)
    s.ints(CLIENT + 0x94, (190,))
    s.ints(CLIENT + 0x1A0, (client,))
    s.ints(CLIENT + 0x1F4, (3,))
    s.ints(CLIENT + 0x5414, (-1, -1, -1, 0, 4))

    def buttons():
        bits = 0
        for b in BITS:
            bits |= b * (r.random() < 0.4)
        return bits | r.getrandbits(18), r.getrandbits(32)
    s.w.write(CLIENT + 0x5430, struct.pack("<II", *buttons()))
    s.ints(CLIENT + 0x54E8, (0, 0, 0x400, 0xFFFFFBFF))
    s.ints(CLIENT + 0x5680, (-1, 0, 7, 7))
    s.w.write(CLIENT + 0x568C, struct.pack("<8I", *buttons(), *buttons(), *buttons(), *buttons()))
    s.w.write(CMD, bytes(r.randrange(256) for _ in range(0x3C)))
    s.w.write(va("?g_pmove@@3PAUpmove_t@@A") + 0x15D0 * client, bytes([0x77]) * (KEPT + 0x20))


def pmove(mu):
    m, r = STATE["m"], STATE["calls"]
    pm = m._arg(mu, 0, "q")
    m.observed.append(("pmove", pm, bytes(mu.mem_read(pm, KEPT + 0x20))))
    m.program_write(CLIENT + 0x28, f32(*(r.uniform(-900, 900) for _ in range(3))))
    return 0


def follow(mu):
    """Following somebody starts here."""
    m, r = STATE["m"], STATE["calls"]
    m.observed.append(("cycle", m._arg(mu, 0, "q"), m._arg(mu, 1, "q") & 0xFFFFFFFF))
    m.program_write(CLIENT + 0x18, i32(r.choice((0, 2))))
    return 1


def drop(mu):
    m = STATE["m"]
    m.observed.append(("error", m._arg(mu, 0, "q") & 0xFFFFFFFF, m.read_cstr(m._arg(mu, 1, "q")), m._arg(mu, 2, "q") & 0xFFFFFFFF))
    m.end_call()  # it never returns


CASES = [case("SpectatorThink", "void", [ENT, CMD], setup, 600,
              {"Pmove": pmove, "StopFollowing": noted("stop", "q"), "Cmd_FollowCycle_f": follow, "Com_Error": drop,
               "CM_UnlinkEntity": noted("unlink", "q")})]
