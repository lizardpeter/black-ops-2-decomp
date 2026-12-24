"""Players' script commands, the bots' included (game_mp/g_client_script_cmd_mp.cpp), Store build.

Inputs come from the original functions (auto.py): made-up players and bots, and made-up results from the script argument
functions they call.
"""
import functools
import struct

from auto import POOL, auto
from harness import OBJECTS
from store_globals import at
from unicorn import x86_const as X

auto = functools.partial(auto, builds=["t6mp_msstore"])

SERVER_VM = 0x142483EF0  # gScrVmPub[SCRIPTINSTANCE_SERVER]
BOTS = 0x141D05980 + 0x60  # level.bots
CLIENTS = 0x142FFD580 + 0xB98  # svs.clients

ONLINE = 0x143ED9A14       # sSessionModeState
SV_RUNNING = 0x141F048F0   # sv_running
VARIANTS = 0x14265D3B0     # bg_weaponVariantDefs
BOT_MEMORY = OBJECTS + 0x60000     # four bot_t
CLIENT_MEMORY = OBJECTS + 0x80000  # four client_t


def strings(w, rnd):
    w.u64(at(0x142275610), POOL)  # the string table: ids up to a few thousand stay in made-up memory


def players(w, rnd):
    """Four players at the first four entities, numbers and all; now and then no player. With them the script VM's
    stack (sometimes full), the online flag and sv_running, as a bool or as a string."""
    strings(w, rnd)
    for n in range(4):
        ent = 0x141DEB320 + 0x368 * n
        w.write(ent, struct.pack("<I", n))
        w.u64(ent + 0x158, 0 if rnd.random() < 0.1 else POOL + 0x4000 + 0x800 * n)
        w.write(ent + 0x14C, struct.pack("<H", rnd.choice((0, 1, 2, 5))))
    w.write(SERVER_VM + 0x30, struct.pack("<I", rnd.randrange(4)))
    top = POOL + 0x3000
    w.u64(SERVER_VM + 0x20, top)
    w.u64(SERVER_VM + 0x08, top if rnd.random() < 0.1 else top + 0x100)
    w.write(top, struct.pack("<I", rnd.choice((4, 4, 1, 6))))
    w.write(ONLINE, struct.pack("<I", rnd.choice((4, 4, 4, 0, 3))))
    dvar = POOL + 0x3400
    w.u64(SV_RUNNING, 0 if rnd.random() < 0.1 else dvar)
    if rnd.random() < 0.7:
        w.write(dvar + 0x18, struct.pack("<I", 1))
        w.write(dvar + 0x20, bytes([rnd.random() < 0.8]))
    else:
        w.write(dvar + 0x18, struct.pack("<I", 7))
        w.u64(dvar + 0x20, w.cstr(rnd.choice(("0", "1"))))


def bots(w, rnd):
    """The players' clients, most of them bots, and what the bots are up to."""
    players(w, rnd)
    w.u64(CLIENTS, CLIENT_MEMORY)
    w.u64(BOTS, BOT_MEMORY)
    w.write(BOT_MEMORY, b"".join(struct.pack("<f", rnd.uniform(-500, 500)) for _ in range(0x540)))
    for n in range(4):
        cl, bot = CLIENT_MEMORY + 0x4E380 * n, BOT_MEMORY + 0x540 * n
        w.write(cl + 0x4048C, struct.pack("<I", rnd.random() < 0.8))
        w.u64(cl + 0x57A8, 0x141DEB320 + 0x368 * rnd.choice((n, n, 3 - n)))
        for i in range(4):
            w.write(bot + 8 + 0x28 * i + 0x20, struct.pack("<HxxI", rnd.randrange(3), rnd.choice((0, 1, 1))))
        w.write(bot + 0x45C, struct.pack("<h", rnd.choice((-1, 0, 1, 5))))
        w.write(bot + 0x538, struct.pack("<H", rnd.randrange(0x10000)))


def weapons(w, rnd):
    """Every weapon one of eight: offhand classes and slots, fire delays, models."""
    players(w, rnd)
    for i in range(8):
        variant, weapon, models = (POOL + 0x8000 + 0x1000 * i + k for k in (0, 0x100, 0xE00))
        w.u64(variant + 0x10, weapon)
        w.u64(weapon + 8, models)
        w.write(models, b"".join(struct.pack("<Q", rnd.choice((0, POOL))) for _ in range(16)))
        w.write(weapon + 0x7C, struct.pack("<II", rnd.randrange(6), rnd.choice((1, 1, 2, 2, 0))))
    w.write(VARIANTS, b"".join(struct.pack("<Q", POOL + 0x8000 + 0x1000 * rnd.randrange(8)) for _ in range(256)))


def held(w, rnd):
    """The players' weapons: the one in hand is mostly among the held ones, or none."""
    weapons(w, rnd)
    for n in range(4):
        ps = POOL + 0x4000 + 0x800 * n
        have = [rnd.choice((0, 0x100, 1, 2, 0x103, 5, 6)) for _ in range(15)]
        for i, weapon in enumerate(have):
            w.write(ps + 0x248 + 0x1C * i, struct.pack("<I", weapon))
        w.write(ps + 0x1B8, struct.pack("<I", rnd.choice(have + [0, 0x100, 9])))


def throwing(w, rnd):
    weapons(w, rnd)
    ps = POOL + 0x7000
    w.write(ps + 0x1D0, struct.pack("<I", rnd.randrange(0x14, 0x1E)))
    w.write(ps + 4, struct.pack("<i", rnd.choice((0, 9, 10, 12))))


def vector_out(register, values):
    return lambda mu: mu.mem_write(mu.reg_read(register), struct.pack("<3f", *values))


GET_VECTOR = {"fakes": {"Scr_GetVector": vector_out(X.UC_X86_REG_R8, (10.75, -20.5, 1e5))},
              "observe": {"Scr_GetVector": "iix"}}


def numbers(*floats):
    """What Scr_GetFloat gives: one of these for the whole of an input."""
    state = [0.0]

    def place(setup):
        def run(w, rnd):
            setup(w, rnd)
            state[0] = rnd.choice(floats)
        return run
    return place, {"Scr_GetFloat": lambda mu: state[0]}


def commands(names, setup, **more):
    return [auto(name, setup=setup, seeds=more.pop("seeds", 240), **more) for name in names.split()]


CASES = commands("""
PlayerCmd_SetViewmodel PlayerCmd_GetVehicleOccupied PlayerCmd_RecordKillstreak
PlayerCmd_RecordKillstreakEnd PlayerCmd_RecordGameEvent PlayerCmd_RecordMedal  PlayerCmd_SetSpreadOverride PlayerCmd_GetGuid PlayerCmd_SetRank
PlayerCmd_UnlinkFromMissile
""", players)
CASES += commands("""
PlayerCmd_BotCancelGoal PlayerCmd_BotHasGoal PlayerCmd_BotPressUseButton
PlayerCmd_BotGetLookaheadDist PlayerCmd_BotPressAttackButton
PlayerCmd_BotPressDTPButton PlayerCmd_BotAllowAttack PlayerCmd_BotPressMelee PlayerCmd_BotAllowAds
PlayerCmd_BotClearLookAt PlayerCmd_BotLeaveGame
""", bots)
place, fakes = numbers(-1.0, -0.0, 0.5, 4.0, 16382.5, 16383.0, 20000.0, float("nan"))
CASES += commands("PlayerCmd_SetSprintDuration PlayerCmd_SetSprintCooldown", place(players), fakes=fakes)
# Scr_GetPathnode's first argument isn't read: it always asks the server's VM
CASES += commands("PlayerCmd_BotSetFailsafeNode", bots, observe={"Scr_GetPathnode": "xi"})
CASES += commands("PlayerCmd_setOffhandSecondaryClass PlayerCmd_setOffhandPrimaryClass", weapons)
CASES += commands("PlayerCmd_BotLookAt", bots, **GET_VECTOR)


# Scr_AddVector's vector is on the caller's stack: compared by its contents
def added_vector(w):
    return lambda mu: w[0].m.program_write(POOL + 0x1F000, bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 12)))


def vectors(name, setup):
    world = [None]

    def place(w, rnd):
        setup(w, rnd)
        world[0] = w
    return auto(name, setup=place, seeds=240, calls={"Scr_AddVector": "v:ix"},
                fakes={"Scr_AddVector": added_vector(world)})


CASES += [vectors(name, bots) for name in ("PlayerCmd_BotGetGoal", "PlayerCmd_BotGetLookaheadDir")]


def find_threats():
    """0 to 3 of them, the entities a made-up order."""
    made = {}

    def setup(w, rnd):
        bots(w, rnd)
        made["threats"] = [rnd.randrange(4) for _ in range(rnd.randrange(-1, 4))]

    def threats(mu):
        out = mu.reg_read(X.UC_X86_REG_R8)
        for i, n in enumerate(made["threats"]):
            mu.mem_write(out + 16 * i, struct.pack("<Q", 0x141DEB320 + 0x368 * n))
        return len(made["threats"])
    return auto("PlayerCmd_BotFindThreats", setup=setup, seeds=240, keep=("chkstk",), fakes={"Bot_GetThreats": threats},
                observe={"Bot_GetThreats": "qfxx"})  # the Store compiled its size, the last, for 0x400


def throw():
    case = auto("ForceGrenadeThrow", setup=throwing, seeds=160)
    for made in case["inputs"]:
        made["args"] = [("q", POOL + 0x7000)]
    return case


def model():
    state = [0]

    def setup(w, rnd):
        held(w, rnd)
        state[0] = rnd.choice((0, 3, 15, 16, 0xFFFFFFFF, rnd.randrange(16)))
    return auto("PlayerCmd_SetHeldWeaponModel", setup=setup, seeds=240, fakes={"Scr_GetInt": lambda mu: state[0]})


def weapon_result():
    state = [0]

    def setup(w, rnd):
        held(w, rnd)
        state[0] = rnd.choice((0, 0x100, 1, 2, 0x103, 5, 6, 0x203))
    return {"setup": setup, "seeds": 240, "fakes": {"BG_GetWeaponForFullName": lambda mu: state[0]}}


CASES += [
    find_threats(),
    model(),
    throw(),
    auto("PlayerCmd_ForceGrenadeThrow", setup=players, seeds=120),
    auto("PlayerCmd_setBlockWeaponPickup", **weapon_result()),
    # the Store's Drop_Weapon doesn't read its third argument (the model) nor Drop_Item its last two, and the original
    # leaves whatever is in their registers
    auto("PlayerCmd_dropItem", observe={"Drop_Weapon": "qixi"}, **weapon_result()),
    auto("PlayerCmd_dropScavengerItem", observe={"Drop_Item": "qixx"}, **weapon_result()),
]


# vectors the original leaves on its stack: the callee's are compared by their contents
def two_vectors(mu):
    n = mu.reg_read(X.UC_X86_REG_RDX)
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<3f", 10.75 + n, -20.5, 1e5 * (n + 1)))


def by_contents(name, setup, fakes, observe, vectors):
    """vectors: {callee: the registers that hold a vec3_t's address}."""
    world, slot = [None], [0]

    def place(w, rnd):
        setup(w, rnd)
        world[0], slot[0] = w, 0

    def copy(registers, result):
        def run(mu):
            for r in registers:
                world[0].m.program_write(POOL + 0x1F000 + 12 * slot[0], bytes(mu.mem_read(mu.reg_read(r), 12)))
                slot[0] += 1
            return result(mu) if result else None
        return run
    return auto(name, setup=place, seeds=240, observe=observe,
                fakes={**fakes, **{k: copy(r, f) for k, (r, f) in vectors.items()}})


def body_view(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<3f", 7.0, 8.5, -9.0))


def centroid(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<3f", -7.0, 18.5, 90.0))


def camera():
    """va's arguments are as many as its format says: the point's three doubles are compared through memory."""
    world = [None]

    def setup(w, rnd):
        players(w, rnd)
        world[0] = w

    def va(mu):
        text = world[0].m.read_cstr(mu.reg_read(X.UC_X86_REG_RCX))
        if text.count(b"%") > 2:
            rest = struct.pack("<Q", mu.reg_read(X.UC_X86_REG_R9))
            if b"%f" in text:
                rest += bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RSP) + 0x28, 16))
            else:
                rest = rest[:4]
            world[0].m.program_write(POOL + 0x1F000, rest)
        return POOL
    return auto("PlayerCmd_CameraSetLookAt", setup=setup, seeds=240, fakes={"Scr_GetVector": two_vectors, "va": va},
                observe={"Scr_GetVector": "iix", "va": "sii"})


def xuid():
    def setup(w, rnd):
        players(w, rnd)
        for n in range(4):
            w.write(POOL + 0x4000 + 0x800 * n + 0x54F0, struct.pack("<I", rnd.randrange(18)))
        w.write(0x14300A830, b"".join(struct.pack("<Q", rnd.randrange(1 << 64)) for _ in range(18)))

    def text(mu):
        mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), b"%x\0" % mu.reg_read(X.UC_X86_REG_R9))
    return auto("PlayerCmd_GetXuid", setup=setup, seeds=240, calls={"snprintf_legacy": "i:xqsq"},
                fakes={"snprintf_legacy": text})


CASES += [
    by_contents("PlayerCmd_spawn", players, {"Scr_GetVector": two_vectors}, {"Scr_GetVector": "iix", "ClientSpawn": "qxx"},
                {"ClientSpawn": ((X.UC_X86_REG_RDX, X.UC_X86_REG_R8), None)}),
    by_contents("PlayerCmd_BotSightTracePassed", bots,
                {"Scr_GetVector": two_vectors, "G_GetPlayerBodyViewOrigin": body_view, "G_EntityCentroid": centroid},
                {"Scr_GetVector": "iix", "G_GetPlayerBodyViewOrigin": "qxi", "G_EntityCentroid": "qx",
                 "G_BotSightTrace": "qqx"},
                {"G_BotSightTrace": ((X.UC_X86_REG_R8,), lambda mu: mu.reg_read(X.UC_X86_REG_RDX) >> 3 & 1)}),
    camera(),
    xuid(),
]


def client_dvar():
    """A text with quotes and Windows' apostrophe, or one longer than the 1023 characters that fit."""
    texts = [b"", b"plain", b'say "hi"', b"it\x92s", b'"\x92' * 300, b"x" * 1100, b"y" * 1023]
    state = {}

    def setup(w, rnd):
        players(w, rnd)
        state["w"] = w
        w.write(POOL + 0x3000, struct.pack("<I", rnd.choice((3, 3, 2))))  # the argument: a localized string or another
        w.write(0x1444B5590, b"left over" * 100)
        text = rnd.choice(texts)
        state["text"] = text if len(text) < 1024 else text[:1023]
        w.write(POOL + 24 * 0x300 + 4, text + b"\0")
        state["id"] = rnd.choice((0x300, 0x300, 0x300, 0))

    def message(mu):
        mu.mem_write(mu.reg_read(X.UC_X86_REG_R9), state["text"] + b"\0")
    return auto("SetClientDvar", setup=setup, seeds=240, observe={"Scr_ConstructMessageString": "iisxi", "va": "sii"},
                fakes={"Scr_ConstructMessageString": message, "Scr_GetConstString": lambda mu: state["id"]})


def default_class():
    slots = 44
    state = {}

    def setup(w, rnd):
        bots(w, rnd)
        state["w"], state["class"], state["n"] = w, rnd.choice((0, 3, 14, 0xFFFFFFFF)), 0
        items = 0x1443B2110  # s_unlockableItems
        w.write(items + 0x9808, struct.pack("<660h", *(rnd.choice((-1, 0, 5, 200)) for _ in range(15 * slots))))
        w.write(items + 0xA538, struct.pack("<44h", *(rnd.randrange(-1, 256) for _ in range(slots))))
        for i in range(slots):
            w.u64(0x140D2E920 + 8 * i, rnd.choice((0, POOL, POOL, POOL)))

    def root(mu):
        mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<QQ", POOL + 8, POOL + 16))
        return mu.reg_read(X.UC_X86_REG_RCX)

    def item(mu):
        state["w"].m.program_write(POOL + 0x1F000 + 16 * state["n"], bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 16)))
        state["n"] += 1
    return auto("PlayerCmd_BotSetDefaultClass", setup=setup, seeds=120, calls={"Scr_GetCACRoot": "q:xqi"},
                fakes={"BG_UnlockablesGetClassIndexFromName": lambda mu: state["class"], "Scr_GetCACRoot": root,
                       "BG_UnlockablesSetLoadoutItem": item}, observe={"BG_UnlockablesSetLoadoutItem": "xiii"})


CASES += [client_dvar(), default_class()]
