"""More of the client game (cgame/, cgame_mp/, DynEntity/, sound/, EffectsCore/, ragdoll/), Store build.

Inputs are auto.py's with the client's state of test_cg_script_functions.py, as test_cgame_store.py's. Branches no input can
reach: a second local client (MAX_LOCAL_CLIENTS is 1), an entity's or a DObj's address compared with null (14014046C), and
the thread's variables not yet made (140169AEA: the C runtime's own).
"""
import random
import struct

from unicorn import x86_const as X

import test_cg_script_functions as client
import test_script_functions as server
from auto import POOL
from harness import OBJECTS, TLS_BLOCK
from test_cg_script_functions import CG, CLIENT_UI, ENTITIES, ENTITY_SIZE, SNAPSHOT, case
from test_cgame_store import ALL, P, PS, dvars, fixed, one_of, stop, weapon_state, with_sections
from test_script_functions import log, made, numbers, weapons

MAGIC, SND_INIT = 0x1424A3580, 0x1424A3584
COMMANDS, NOTIFIES = POOL + 0x6000, POOL + 0x7000


def magic(w, rnd):
    w.write(MAGIC, struct.pack("<II", rnd.choice((0x23459876, 0x23459876, 0x23459876, 5)), rnd.choice((0, 1, 1))))


def commands(w, rnd):
    magic(w, rnd)
    for i in range(3):
        w.u64(COMMANDS + 0xA0 * i, COMMANDS + 0xA0 * (i + 1) if i < 2 else 0)
    w.u64(0x1424E6DA8, rnd.choice((0, COMMANDS, COMMANDS + 0x140)))


def sound_update(mu):
    """SND_UpdateWait: the sound thread gives commands back, at the second time."""
    made["waits"] = made.get("waits", 0) + 1
    if made["waits"] > 1:
        mu.mem_write(0x1424E6DA8, struct.pack("<Q", COMMANDS + 0xA0))


def notifies(w, rnd):
    magic(w, rnd)
    for i in range(4):
        w.u64(NOTIFIES + 0x28 * i, NOTIFIES + 0x28 * (i + 1) if i < 3 else 0)
    w.u64(0x1424EDDC8, rnd.choice((0, NOTIFIES, NOTIFIES + 0x78)))
    head = rnd.choice((0, 5, 511))
    count = rnd.choice((0, 1, 3, 511))
    w.write(0x1424EDDD8 + 0x1000, struct.pack("<II", head, (head - count) % 512))
    for i in range(1, 4):
        w.u64(0x1424EDDD8 + 8 * ((head - i) % 512), NOTIFIES + 0x100 + 0x28 * i if rnd.random() < 0.9 else 0)
    if count == 511:
        w.u64(0x1424EDDD8 + 8 * ((head - count) % 512), 0)


BANK = OBJECTS + 0x76000


def bank(w, rnd):
    w.u64(BANK, POOL + 24 * made["words"][3] + 4)
    w.write(BANK + 0x50, struct.pack("<i", rnd.choice((-1, 5, 0))))
    w.write(BANK + 0x97A, struct.pack("<i", rnd.choice((-1, 7, 0))))
    w.u64(0x142579470, rnd.choice((0, BANK, POOL)))


def banks(w, rnd):
    w.write(0x14255CF90, struct.pack("<II", rnd.choice((0, 0, 1, 5)), 8))
    for i in range(8):
        w.u64(0x14255D098 + 8 * i, rnd.choice((0, POOL + 0x40 * i)))


BODY, STUBS = POOL + 0x5000, OBJECTS + 0x72000


def stub(at, answer, changes):
    """A state's function: it notes what it is given, may change the body's state, and answers."""
    return (b"\x48\xb8" + struct.pack("<Q", at + 0x40) + b"\x89\x10\x44\x89\x40\x04\x48\x89\x48\x08" +
            (b"\xc7\x41\x30\x03\0\0\0" if changes else b"") + b"\xb0" + bytes([answer]) + b"\xc3")


def ragdoll_state(w, rnd):
    w.write(BODY, numbers(rnd, 0x50))
    w.write(BODY + 0x30, struct.pack("<i", rnd.randrange(5)))
    for i in range(5):
        for k in range(2):
            at = STUBS + 0x80 * (2 * i + k)
            w.write(at, stub(at, rnd.choice((1, 1, 0)), k == 0 and rnd.random() < 0.3))
            w.u64(0x140A72C60 + 24 * i + 8 * k, 0 if rnd.random() < 0.4 else at)


def action_slots(w, rnd):
    held = [rnd.choice((0, 5, 6, 0x105, 0x206)) for _ in range(15)]
    for i, weapon in enumerate(held):
        w.write(CG + PS + 0x248 + 0x1C * i, struct.pack("<I", weapon))
    for i in range(4):
        w.write(CG + PS + 0x550 + 4 * i, struct.pack("<i", rnd.choice((0, 1, 1, 1, 2, 3, 4))))
        w.write(CG + PS + 0x560 + 4 * i, struct.pack("<I", rnd.choice((0, held[0], held[14], held[3], 0x100, 0x777))))


def gamepad(w, rnd):
    w.write(0x1425A3308, struct.pack("<i", rnd.choice((0, 2, 2))))
    w.write(0x142653908, bytes([rnd.randrange(2)]))
    w.u64(0x142653900, POOL + 0x4000)
    w.write(POOL + 0x4014, bytes([rnd.choice((0, 0, 1))]))
    w.write(CG + 0x14, struct.pack("<i", rnd.choice((0, 0, 1))))
    w.write(CLIENT_UI + 4, struct.pack("<i", rnd.choice((0, 1, 16))))
    w.write(0x14212560C, struct.pack("<i", rnd.choice((8, 8, 0, 3))))


def links(w, rnd):
    w.u64(0x142275680, POOL)


def waypoints(w, rnd):
    w.write(0x143BFB094, struct.pack("<4i", *(rnd.choice((0, 1, 3, 41, -1)) for _ in range(4))))
    w.write(0x143BFD550, numbers(rnd, 0x668))
    for i in range(41):
        w.write(0x143BFD550 + 0x28 * i + 0x20, bytes(rnd.randrange(2) for _ in range(3)))


def perks(w, rnd):
    for i in range(4):
        w.write(CG + 0x6B988 + 0x870 * i, struct.pack("<i", rnd.randrange(2)))
        w.write(CG + 0x6B988 + 0x870 * i + 0x70, struct.pack("<II", rnd.getrandbits(32), rnd.getrandbits(32)))


EFFECTS, HANDLES = OBJECTS + 0x78000, OBJECTS + 0x7A000


def effects(w, rnd):
    """An effect system with three effects, and the handles that name them, some of them out of date."""
    w.u64(0x143E19760, POOL + 0x4000)
    w.u64(POOL + 0x4000 + 0x2B0, EFFECTS)
    w.u64(POOL + 0x4000 + 0x388, 0 if rnd.random() < 0.1 else HANDLES)
    for i in range(3):
        handle = i + 1 << 16 | 7
        w.write(HANDLES + 16 * i, struct.pack("<iIH6x", 0, handle if rnd.random() < 0.85 else handle + 1, 0x11 * i if rnd.random() < 0.85 else 0xFFFF))
        w.write(EFFECTS + 0x110 * i + 0xD8, struct.pack("<I", handle if rnd.random() < 0.85 else 9))
        w.write(EFFECTS + 0x110 * i + 0x100, struct.pack("<I", rnd.choice((1, 0x4001, 0x8001, 0x18002, 0x10001, 0x8000, 0x10000, 0x18000))))


HANDLE = one_of(0x10007, 0x20007, 0x30007, 0, 0x10008)
EFFECT = one_of(*(("q", EFFECTS + 0x110 * i) for i in range(3)))


def busy(mu):
    """Sleep(0): another thread lets go of the effect."""
    made["sleeps"] = made.get("sleeps", 0) + 1
    if made["sleeps"] > 1:
        for i in range(3):
            mu.mem_write(EFFECTS + 0x110 * i + 0x103, b"\0")


def locked(w, rnd):
    effects(w, rnd)
    for i in range(3):
        w.write(EFFECTS + 0x110 * i + 0x100, struct.pack("<I", rnd.choice((1, 0x4001, 0x20000001, 0x3FFFFFFF, 0x1FFFFFFF))))


def bone(mu):
    """DObjGetBoneIndex, which starts at *index."""
    at = mu.reg_read(X.UC_X86_REG_R8)
    log(mu.mem_read(at, 1))
    found = made["rnd"].randrange(3)
    mu.mem_write(at, bytes([(0xFF, 0, 0x30)[found]]))
    return int(found > 0)


def clients(w, rnd):
    w.write(TLS_BLOCK + 8, b"\1")
    w.write(TLS_BLOCK + 0x28, struct.pack("<Q", CG + 0x6B8B8))
    for ent in ALL:
        w.write(ent + 0x2E7, bytes([rnd.randrange(18)]))


def gametype(w, rnd):
    server.words(w, rnd, ("", "tdm", "dm", "x" * 60))
    at = POOL + 0x7000  # an enumeration, or a string; or none
    w.u64(0x141D05948, 0 if rnd.random() < 0.2 else at)
    w.write(at + 0x18, struct.pack("<i", rnd.choice((7, 7, 8))))
    w.u64(at + 0x20, POOL + 24 * made["words"][1] + 4)
    if bytes(w.m.mu.mem_read(at + 0x18, 1)) == b"\7":
        w.u64(at + 0x20, rnd.randrange(3))
    w.write(at + 0x50, struct.pack("<i4xQ", rnd.choice((0, 3)), at + 0x80))
    for i in range(3):
        w.u64(at + 0x80 + 8 * i, POOL + 24 * made["words"][i] + 4)


def fields(w, rnd):
    count = rnd.randrange(5)
    for i in range(count):
        w.write(0x1408E5A30 + 0x28 * i, struct.pack("<Q", POOL + 24 * made["words"][i] + 4))
    w.write(0x1408E5A30 + 0x28 * count, struct.pack("<Q", 0))


def cycling(w, rnd):
    """Every state that stops the cycling, one at a time and mostly none."""
    weapon_state(w, rnd)
    w.write(0x1425A3308, struct.pack("<i", rnd.choice((0, 1, 1, 0, 0, 0, 2))))
    bad = rnd.randrange(16)
    w.write(CG + PS + 0xC, struct.pack("<I", {0: 0x400, 1: 0x800, 2: 4, 3: 0x200000}.get(bad, 0x80)))
    w.write(CG + PS + 0x18, struct.pack("<I", {4: 0x400, 5: 0x2000}.get(bad, 0x10)))
    w.write(CG + PS + 0x4, struct.pack("<I", {6: 7, 7: 8}.get(bad, 6)))
    w.write(CG + PS + 0x10, struct.pack("<Q", {8: 0x80, 9: 0x200}.get(bad, 0x100000100)))
    w.write(CG + PS + 0x5B8, struct.pack("<i", 4 if bad == 10 else 3))
    if bad == 11:
        w.write(CG + PS + 0x1D0, struct.pack("<i", 0x2C))
    w.write(CG + 0x6B558, struct.pack("<i", struct.unpack("<i", bytes(w.m.mu.mem_read(CG + 0x4808C, 4)))[0] + (1 if bad == 12 else -rnd.randrange(2))))
    w.write(SNAPSHOT + 0x28, struct.pack("<I", 0 if bad == 13 else 4))
    w.write(CG + 0x6B55C, bytes([bad == 14]))
    w.u64(CG + 0x30, SNAPSHOT)


CASES = [
    case("SND_GetNewCommand", setup=commands, fakes={"SND_UpdateWait": sound_update, "Com_Error": lambda mu: None}),
    case("SND_GetNewNotify", setup=notifies, fakes={"Com_Error": lambda mu: None}),
    fixed("SND_NotifyPush", [P], setup=notifies, imports=with_sections()),
    case("SND_NotifyPeek", setup=notifies),
    case("SND_NotifyPump", setup=notifies, keep=("SND_NotifyPeek",)),
    fixed("SND_BankLoadError", [("q", BANK)], setup=bank, fakes={"SND_GetNewNotify": lambda mu: 0 if made["rnd"].random() < 0.2 else NOTIFIES}),
    fixed("SNDL_AddBank", [P], setup=banks, imports=with_sections()),
    fixed("CG_UpdateFakeEntityLink", [0, ("q", ENTITIES), one_of(0x3FF, 0x3FF, 1), one_of(0, 5)], setup=links),
    fixed("CG_ShouldUpdateViewAngles", [one_of(0, 0, 0, -1)], setup=gamepad, seeds=300),
    fixed("CScr_GetAnimTree", [one_of(*(("q", a) for a in ALL[:5]))], ret="uint64", setup=client.animation, fakes={"Scr_ErrorInternal": stop}, seeds=200),
    fixed("RB_DrawWaypoints_Client", [0, P], setup=waypoints),
    fixed("CG_ActionSlotIsUsable", [0, one_of(0, 1, 2, 3)], setup=action_slots, seeds=300),
    fixed("FX_PlayOrientedEffect", [0, P, one_of(0, 500), ("q", POOL + 0x100), ("q", POOL + 0x140)], setup=effects),
    fixed("FX_EffectRemoveBaseRefByHandle", [("q", POOL + 0x4000), HANDLE], setup=effects, seeds=200),
    fixed("FX_AcquireEffectLock", [EFFECT], ret="void", setup=locked, imports={"kernel32.dll!Sleep": (lambda m, mu: busy(mu), 1)}),
    fixed("FX_ThroughWithEffect", [("q", POOL + 0x4000), EFFECT, one_of(0, 1)], setup=effects, seeds=200),
    fixed("CG_PlayBoltedEffect", [0, P, one_of(0, 1, 2, 3), one_of(0, 5)], setup=client.dobjs, fakes={"DObjGetBoneIndex": bone}, observe={"DObjGetBoneIndex": "qixi"}),
    fixed("ClientInfoForEntity", [0, one_of(0, 1, 2, 3)], setup=clients, keep=("_dyn_tls_on_demand_init",)),
    fixed("Ragdoll_BodyNewState", [("q", BODY), one_of(0, 1, 2, 3, 4)], setup=ragdoll_state, seeds=300),
    case("CScr_LoadGameTypeScript", setup=gametype, observe={"Com_sprintf": "xit"},
         fakes={"Com_sprintf": lambda mu: mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), b"clientscripts/tdm\0")}),
    case("CScr_PostLoadScripts", setup=fields),
    fixed("CG_ClientHasPerk", [0, one_of(0, 1, 2, 3), one_of(0, 1, 31, 32, 33, 62)], setup=perks, seeds=200),
    fixed("WeaponCycleAllowed", [("q", CG)], setup=cycling, seeds=400),
    fixed("MapHitLocationToRagdollBoneName", [one_of(*range(-1, 22)), P], seeds=300),
]
