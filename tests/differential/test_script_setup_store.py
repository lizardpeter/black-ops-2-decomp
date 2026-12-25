"""The server game's commands and field setters added last, Store MP: precached names, players', actors' and vehicles'
fields, triggers, movers, turrets and bombs (src/game/, src/game_mp/)."""
import functools
import struct

import symbols
from auto import POOL, auto
from unicorn import x86_const as X
from test_script_commands import strings, vectors

BUILD = "t6mp_msstore"
auto = functools.partial(auto, builds=[BUILD])
S = {}
ENT, CLIENT = POOL + 0x2000, POOL + 0x8000


@functools.lru_cache(None)
def va(name):
    return symbols.resolve(BUILD, name)[0]


def reg(mu, r):
    return mu.reg_read(getattr(X, "UC_X86_REG_" + r))


@functools.lru_cache(None)
def consts(name):
    """The address of scr_const.`name`, from the header the reconstruction uses."""
    import re
    from pathlib import Path
    offset = 0
    for field, count in re.findall(r"unsigned short (\w+)(?:\[(\d+)\])?;",
                                   (Path(__file__).parents[2] / "include/scr_const.h").read_text()):
        if field == name:
            return va("scr_const") + 2 * offset
        offset += int(count or 1)
    raise KeyError(name)


def put(address, fmt, *values):
    S["m"].program_write(address, struct.pack("<" + fmt, *values))


def words(w, rnd, *texts):
    """Script strings: id i + 1 is texts[i]; every configstring is one of them or none."""
    strings(w, rnd)
    S.update(m=w.m, rnd=rnd, texts=texts)
    table = POOL + 0x10000
    w.u64(va("scrMemTreePub"), table)
    for i, text in enumerate(texts):
        w.write(table + 24 * (i + 1), struct.pack("<I", 1) + text.encode() + b"\0")


WORDS = ("", "axis", "Axis", "icon_a", "ICON_A", "b", "menu", "x" * 15)


def configstrings(w, rnd):
    words(w, rnd, *WORDS)
    # mostly used up, now and then a free one among them; the string asked for is one of them half the time
    used = rnd.sample(range(2, len(WORDS) + 1), 3)
    free = rnd.choice((0, 0.02, 0.3))
    ids = [0 if rnd.random() < free else 1 if rnd.random() < free else rnd.choice(used) for _ in range(2805)]
    w.write(va("sv") + CONFIGSTRINGS, struct.pack("<2805H", *ids))
    w.u64(va("level"), CLIENT)


CONFIGSTRINGS = 0x14210C6F8 - 0x14210A6C0 - 2 * 0x80A  # server_t.configstrings
WORD = {"Scr_GetConstString": lambda mu: S["rnd"].randrange(0 if S["rnd"].random() < 0.2 else 1, len(S["texts"]) + 1)}
PRECACHE = [auto(name, setup=configstrings, seeds=160, fakes=WORD, observe={"SV_SetConfigstring": "iq"}) for name in
            ("GScr_PrecacheMenu", "GScr_PrecacheStatusIcon", "GScr_PrecacheHeadIcon", "GScr_PrecacheLocationSelector")]


def client(name, setup, **more):
    """A field's setter, called on one of level.clients (or past them)."""
    def run(w, rnd):
        setup(w, rnd)
        w.u64(va("level"), CLIENT)
        w.write(va("level") + 0x80, struct.pack("<I", rnd.choice((0, 1, 2, 2, 2))))
    case = auto(name, "0p", setup=run, seeds=120, **more)
    for i, one in enumerate(case["inputs"]):
        one["args"][0] = ("q", CLIENT + 0x57F8 * (i % 2))
    return case


def named(*fields):
    """Scr_GetConstString answers one of these engine strings, one that is none of them, or 0; every engine string is
    its own number."""
    def setup(w, rnd):
        words(w, rnd, *(f"s{i}" for i in range(20)))
        base = va("scr_const")
        w.write(base, struct.pack("<700H", *(1 + i for i in range(700))))
        S["ids"] = [1 + (consts(f) - base) // 2 for f in fields] + [699, 0]
        w.write(va("demo") + 0x88, struct.pack("<I", rnd.choice((0, 1, 1, 1, 2))))
        w.write(va("demo") + 0x200E4, struct.pack("<I", 3))
        for i in range(2):
            w.write(CLIENT + 0x57F8 * i + 0x54F0, struct.pack("<I", rnd.choice((3, 3, 4))))
        w.u64(va("scrMemTreePub"), POOL + 0x10000 - 0x2000)
    return setup


NAMED = {"Scr_GetConstString": lambda mu: S["rnd"].choice(S["ids"])}


def actor(name, setup, **more):
    def run(w, rnd):
        setup(w, rnd)
        w.u64(CLIENT + 8, ENT)
    case = auto(name, "0p", setup=run, seeds=200, **more)
    for one in case["inputs"]:
        one["args"][0] = ("q", CLIENT)
    return case


def field(w, rnd):
    strings(w, rnd)
    S.update(m=w.m, rnd=rnd)
    w.write(ENT, struct.pack("<QIi", POOL + 0x1000, 0, 4 * rnd.randrange(100)))
    w.write(POOL + 0x1000, b"field\0")
    w.u64(CLIENT + 0x180, CLIENT + 0x2000)


def clamp(name):
    case = auto(name, "00", setup=field, seeds=60, observe={"va": "ssq"}, fakes={
        "Scr_GetFloat": lambda mu: S["rnd"].choice((0.0, 1.0, -0.0, 0.5, 1.5, -2.0, 1e9, float("nan"), 0.999))})
    for one in case["inputs"]:
        one["args"] = [("q", CLIENT), ("q", ENT)]
    return case


def species(w, rnd):
    strings(w, rnd)
    S.update(m=w.m, rnd=rnd)
    names = va("g_AISpeciesNames")
    S["ids"] = [struct.unpack("<H", bytes(w.m.mu.mem_read(struct.unpack("<Q", bytes(
        w.m.mu.mem_read(names + 8 * i, 8)))[0], 2)))[0] for i in range(4)]
    for i in range(4):  # the four are told apart
        w.write(struct.unpack("<Q", bytes(w.m.mu.mem_read(names + 8 * i, 8)))[0], struct.pack("<H", 40 + i))
    S["ids"] = [40, 41, 42, 43, 44, 0]


CLASSES = ("script_brushmodel", "script_model", "script_origin", "light")


def mover(w, rnd):
    strings(w, rnd)
    S.update(m=w.m, rnd=rnd)
    w.write(va("scr_const"), struct.pack("<700H", *(1 + i for i in range(700))))
    for i in range(4):
        w.write(va("g_entities") + 0x368 * i + 0x192, w.m.mu.mem_read(consts(rnd.choice(CLASSES + ("axis",))), 2))


def vector(*choices):
    def run(mu):
        out = reg(mu, "R8")
        mu.mem_write(out, struct.pack("<3f", *(S["rnd"].choice(choices) for _ in range(3))))
    return run


MOVE = dict(setup=mover, seeds=200, observe={"va": "sqqq", "Scr_GetVector": "iix"}, fakes={
    "Scr_GetVector": vector(1.5, -2.25, 1000.0, 0.1, 12345.678, 7.0, 8.0, 9.0, 1e3, 5.0, 6.0, float("inf"))})


def vars_(w, rnd, valid=True):
    """A SpawnVar of a few keys; none at all for some."""
    strings(w, rnd)
    S.update(m=w.m, rnd=rnd)
    keys = rnd.sample(("radius", "height", "wait", "RADIUS", "Height", "WAIT", "accumulate", "threshold", "origin"),
                      rnd.randrange(8))
    out, text = struct.pack("<BxxxI", rnd.random() < 0.7, len(keys)), POOL + 0x3000
    for key in keys:
        for s in (key, rnd.choice(("", "0", "-1", "12", "0.5", "100"))):
            w.write(text, s.encode() + b"\0")
            out += struct.pack("<Q", text)
            text += 0x20
    w.write(CLIENT, out)
    w.write(ENT + 0x188, struct.pack("<H", rnd.randrange(2)))
    w.write(ENT + 0x1A0, struct.pack("<I", rnd.choice((0, 1, 2, 4, 8, 16, 31, 0x80, 0x40, 0x200))))


def atof(m, mu):
    text = m.read_cstr(reg(mu, "RCX"))
    m.observed.append(("atof", text))
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(text or 0)))[0])


IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 0)}


def spawn(name, scripted=True, **more):
    case = auto(name, "00", setup=vars_, seeds=300, imports=IMPORTS, keep=("I_stricmp",), **more)
    for i, one in enumerate(case["inputs"]):
        one["args"] = [("q", ENT), ("q", 0 if scripted and i % 4 == 0 else CLIENT)]
    return case


def once():
    case = auto("SetTriggerOnceFlag", "000", setup=vars_, seeds=120, imports=IMPORTS, keep=("I_stricmp",))
    for i, one in enumerate(case["inputs"]):
        one["args"] = [("q", ENT), 0x200, ("q", 0 if i % 9 == 0 else CLIENT)]
    return case


def spawn_int():
    case = auto("G_SpawnInt", "0000", setup=vars_, seeds=120, keep=("I_stricmp",))
    keys = ("accumulate", "threshold", "Radius", "origin", "none")
    for i, one in enumerate(case["inputs"]):
        one["args"] = [("q", CLIENT), keys[i % 5].encode() + b"\0", b"17\0", ("q", ENT)]
    return case


def sizes(name):
    case = auto(name, "0ff", setup=vars_, seeds=60, keep=("InitSentientTrigger",))
    for one in case["inputs"]:
        one["args"][0] = ("q", ENT)
    return case


def entity(w, rnd):
    vars_(w, rnd)
    w.write(ENT, struct.pack("<I", rnd.randrange(4)))
    w.write(va("serverObjMap"), struct.pack("<4h", 0, 3, 0, 5))


def one_entity(name, **more):
    case = auto(name, "0p", setup=entity, seeds=120, **more)
    for one in case["inputs"]:
        one["args"][0] = ("q", ENT)
    return case


def box_use():
    """The entity's old class name has this trigger's reference only, or more."""
    def setup(w, rnd):
        words(w, rnd, *("n" * i for i in range(8)))
        w.write(va("scr_const"), struct.pack("<700H", *(1 + i % 7 for i in range(700))))
        i = rnd.randrange(1, 8)
        w.write(ENT + 0x192, struct.pack("<H", i))
        # a string's word: how many use it, its users and its length's low byte; now and then 256 bytes shorter than
        # the string is
        w.write(POOL + 0x10000 + 24 * i, struct.pack("<HBB", rnd.choice((1, 1, 2)), 4, rnd.choice((i, i, i - 1 or 1))))
    case = auto("SP_trigger_box_use", "0p", setup=setup, seeds=120)
    for one in case["inputs"]:
        one["args"][0] = ("q", ENT)
    return case


def hints(w, rnd):
    words(w, rnd, *WORDS)
    w.write(va("scr_const"), struct.pack("<700H", *(1 + i for i in range(700))))
    w.write(ENT + 0x192, w.m.mu.mem_read(consts(rnd.choice(
        ("trigger_use", "trigger_use_touch", "trigger_radius", "trigger_box", "trigger_radius", "trigger_box", "axis"))), 2))
    vm = va("gScrVmPub")
    w.write(POOL + 0x5000, struct.pack("<I", rnd.choice((2, 2, 3))))
    w.u64(vm + 0x20, POOL + 0x5000)
    w.write(vm + 0x30, struct.pack("<I", rnd.choice((0, 1, 1, 2, 2))))


def hint_index(mu):
    mu.mem_write(reg(mu, "RCX"), struct.pack("<I", S["index"]))
    return S["rnd"].random() < 0.8


def hint(mu):
    S["index"] = S["rnd"].randrange(256)
    mu.mem_write(reg(mu, "R9"), b"hint\0")


def turret(w, rnd):
    words(w, rnd, "sentry", "tow", "microwave", "Sentry", "TOW", "none", "")
    w.u64(ENT + 0x170, POOL + 0x4000)


def bomb(w, rnd):
    words(w, rnd, "a", "A", "primary", "b", "B", "Secondary", "none", "")


def launch(w, rnd):
    words(w, rnd, "", "bomb_mp", "gun")
    w.u64(ENT + 0x158, 0 if rnd.random() < 0.1 else CLIENT)
    S["weapon"] = rnd.choice((0, 1, 2, 3, 4, 5, 6, 7, 0x100, 0x105))
    for i in range(8):
        w.u64(va("bg_weaponVariantDefs") + 8 * i, CLIENT + 0x20 * i)
        w.u64(CLIENT + 0x20 * i + 0x10, CLIENT + 0x1000 + 0x40 * i)
        w.write(CLIENT + 0x1000 + 0x40 * i + 0x34, struct.pack("<I", i))


def drop(mu):
    """What G_DropBomb is given, by contents."""
    stack = reg(mu, "RSP") + 8
    velocity, target, offset = struct.unpack("<3Q", bytes(mu.mem_read(stack + 0x20, 24)))
    S["m"].observed.append(("drop", target, *(bytes(mu.mem_read(p, 12)) for p in (reg(mu, "R8"), reg(mu, "R9"), velocity, offset))))
    return ENT


def dvar(w, rnd, name, address, values):
    """A dvar of one of the types Dvar_GetInt reads, or none."""
    value = rnd.choice(values)
    kind = rnd.choice((1, 2, 5, 6, 6, 7))
    w.u64(va(name), 0 if rnd.random() < 0.1 else address)
    w.write(address + 0x40, str(value).encode() + b"\0")
    w.write(address + 0x18, struct.pack("<I", kind))
    w.write(address + 0x20, struct.pack("<Q", address + 0x40) if kind == 5 else struct.pack("<f", value) if kind == 2
            else struct.pack("<i", value != 0 if kind == 1 else value))


def league(w, rnd):
    strings(w, rnd)
    S.update(m=w.m, rnd=rnd)
    w.write(va("store_143ED8224"), struct.pack("<I", rnd.choice((0x40, 0x40, 0x40, 0x41, 0x10))))
    clients = 0x143000000  # far enough apart: anywhere in the exe's data
    w.u64(va("svs_clients"), clients)
    for i in range(18):
        w.write(clients + 0x4E380 * i + 0x4048C, struct.pack("<I", rnd.choice((0, 0, 1, 2))))
    w.write(va("scr_const"), struct.pack("<700H", *(1 + i for i in range(700))))
    S["ids"] = [struct.unpack("<H", bytes(w.m.mu.mem_read(consts(f), 2)))[0] for f in ("allies", "axis", "axis", "allies", "none")]
    for i in range(18):
        w.u64(va("g_entities") + 0x368 * i + 0x158, rnd.choice((0, CLIENT, CLIENT + 0x100)))
    for i in range(2):
        w.write(CLIENT + 0x100 * i + 0x5428, struct.pack("<I", rnd.choice((2, 2, 2, 1))))
        w.write(CLIENT + 0x100 * i + 0x54F4, struct.pack("<I", rnd.randrange(1, 3)))
    for name in ("leagueWinnerBonus", "leagueLoserBonus"):
        dvar(w, rnd, name, POOL + (0x6100 if "Winner" in name else 0x6000), (0, 7, 1000, -3, 250))


def quake(w, rnd):
    strings(w, rnd)
    S.update(m=w.m, rnd=rnd)
    w.write(va("gScrVmPub") + 0x30, struct.pack("<I", rnd.choice((3, 4, 5, 5, 6))))
    for i in range(4):
        w.u64(va("g_entities") + 0x368 * i + 0x158, rnd.choice((0, CLIENT, CLIENT)))
    w.write(CLIENT + 0x1A0, struct.pack("<I", rnd.randrange(32)))


def FINITE(mu):
    if S["rnd"].random() < 0.1:
        mu.mem_write(reg(mu, "R8"), bytes(12))
    else:
        vector(1.5, -2.25, 1000.0, 0.0, 12345.678, -0.5, -7.99)(mu)



def ANY(mu):
    return S["rnd"].choice((0.5, 1.0, 0.0, -1.0, 0.0004, 0.0005, 0.0015, 2.5, 850.25))


def spheres(w, rnd):
    strings(w, rnd)
    dvar(w, rnd, "sv_maxPhysExplosionSpheres", POOL + 0x6000, (0, 5, 1, -1, -5, -5))
    w.write(va("gNumPhysExplosionSpheres"), struct.pack("<I", rnd.randrange(8)))
    w.write(ENT, struct.pack("<3f", *(rnd.choice((1.5, -2.75, 3e3, 0.0, 1e10)) for _ in range(3))))


def temp():
    case = auto("G_TempEntity", "00", setup=spheres, seeds=240, calls={"G_Spawn": "q:"},
                fakes={"G_Spawn": lambda mu: CLIENT})
    for i, one in enumerate(case["inputs"]):
        one["args"] = [("q", ENT), (0x58, 0x58, 0x69, 0, 0x57)[i % 5]]
    return case


# Not reached, because it can't be: a configstring number out of range (14026B680, 14026B9D0, 1402D998A and like it), and
# "" at the address 0 (1402D7215).
CASES = PRECACHE + [
    client("ClientScr_SetStatusIcon", configstrings, fakes=WORD),
    client("ClientScr_SetHeadIcon", configstrings, fakes=WORD),
    client("ClientScr_SetSessionTeam", strings),
    client("ClientScr_SetFFATeam", named("axis", "allies", "team3", "none", "spectator"), fakes=NAMED),
    client("ClientScr_SetSessionState", named("playing", "dead", "spectator", "intermission", "intermission"), fakes=NAMED),
    actor("ActorScr_SetSpecies", species, fakes=NAMED),
    actor("ActorScr_SetCombatMode", named("cover", "no_cover", "only_cover", "ambush", "ambush_nodes_only",
                                          "exposed_nodes_only", "any_exposed_nodes_only"), fakes=NAMED),
    clamp("ActorScr_Clamp_0_1"),
    clamp("VehicleScr_Clamp_0_1"),
    auto("ScriptEntCmd_GravityMove", **MOVE),
    auto("ScriptEntCmd_MoveSlide", **MOVE),
    one_entity("SP_script_brushmodel"),
    one_entity("SP_script_model"),
    spawn("SP_trigger_radius"),
    spawn("SP_trigger_disk", scripted=False),
    spawn("SP_trigger_damage", observe={"G_SpawnInt": "qsxq"}),  # the default, "0", isn't passed
    box_use(),
    one_entity("InitSentientTrigger"),
    once(),
    spawn_int(),
    sizes("init_trigger_radius"),
    auto("GScr_SetReviveHintString", setup=hints, seeds=300, observe={"Scr_ConstructMessageString": "iisxi",
         "G_GetHintStringIndex": "xs"},
         fakes={**WORD, "GetEntity": lambda mu: ENT, "Scr_ConstructMessageString": hint, "G_GetHintStringIndex": hint_index}),
    auto("GScr_SetTurretType", setup=turret, seeds=120, fakes={**WORD, "GetEntity": lambda mu: ENT}, keep=("I_stricmp",)),
    auto("GScr_SetBombTimer", setup=bomb, seeds=120, fakes=WORD),
    auto("GScr_LaunchBomb", setup=launch, seeds=300, observe={"Scr_GetVector": "iix", "G_DropBomb": "qixx"},
         calls={"BG_GetWeaponForFullName": "i:sx"}, fakes={
             **WORD, "GetEntity": lambda mu: ENT, "Scr_GetVector": FINITE, "G_DropBomb": drop,
             "BG_GetWeaponForFullName": lambda mu: S["weapon"]}),
    auto("GScr_RecordLeagueWinner", setup=league, seeds=200, fakes=NAMED, observe={"va": "siii", "GScr_GetXPScaled": "ii",
                                                                                "GScr_AddRankXPToPlayerEnt": "qii"}),
    auto("GScr_Earthquake", setup=quake, seeds=300, calls={"G_Spawn": "q:"}, observe={"Scr_GetVector": "iix"}, fakes={
        "Scr_GetVector": FINITE, "Scr_GetFloat": ANY, "G_Spawn": lambda mu: ENT,
        "Scr_GetEntityRef": lambda mu: S["rnd"].choice((0, 1, 2, 3, 0x10002))}),
    temp(),
]
