"""More of the functions scripts call (game/g_scr_main.cpp, game_mp/g_scr_main_mp.cpp), Store build.

Inputs are auto.py's, as in test_script_commands.py: made-up entities, clients and globals, and made-up results from the
script argument functions. What reads tables (the game types, the corpses, the item table, the players of the session)
gets one written here.
"""
import random
import re
import struct

from unicorn import x86_const as X

from auto import POOL, auto
from harness import OBJECTS
from store_globals import at

ENT = POOL + 0x2000     # an entity whose pointers are all valid
CLIENTS = OBJECTS + 0x60000  # level.clients, three of them; the entity has the first
CLIENT, CLIENT_SIZE = CLIENTS, 0x57F8
LEVEL = at(0x141D05980)
SERVER_CLIENT = OBJECTS + 0x100000  # svs.clients
SPAWNED, LOG = POOL + 0x14000, POOL + 0x15000  # what G_Spawn and G_TempEntity give; see log()
G_ENTITIES = at(0x141DEB320)
SCR_CONST = at(0x141EF6A00)


def text(m, va):
    found = m.read_cstr(va) if va else ""
    return found if isinstance(found, str) else bytes(found).decode("latin1")


def atof(m, mu):
    """The number the text starts with, 0 without one."""
    found = re.match(r"\s*[-+]?(\d+\.?\d*|\.\d+)", text(m, mu.reg_read(X.UC_X86_REG_RCX)))
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(found[0]) if found else 0.0))[0])


def strtoui64(m, mu):
    """Hexadecimal digits up to the first other character (the functions here pass no end pointer and base 16)."""
    found = re.match(r"\s*(?:0[xX])?([0-9a-fA-F]+)", text(m, mu.reg_read(X.UC_X86_REG_RCX)))
    return int(found[1], 16) & 0xFFFFFFFFFFFFFFFF if found else 0


CONVERT = "api-ms-win-crt-convert-l1-1-0.dll!"
IMPORTS = {CONVERT + "atof": (atof, 1), CONVERT + "_strtoui64": (strtoui64, 1)}
MOVE_TO = {"DDL_MoveTo": "i:qxiss"}  # two names here: the member and the value in it


def strings(w, rnd):
    w.u64(at(0x142275610), POOL)  # the string table: ids up to a few thousand stay in made-up memory


# The script strings the arguments name, by id: each in the 96 bytes from WORD_IDS + 4 * its place on
WORD_IDS = 0x1000
WORDS = ("", "none", "NONE", "default", "SCDFL_DISABLE_LOGGING", "scdfl_disable_logging", "scdfl_other", "1f", "0", "-12",
         "zzz", "7.5", "yaw", "pitch")
VM, STACK = at(0x142483EF0), POOL + 0x1F000  # gScrVmPub, and the values its top points into
MAXSTACK, TOP, INPARAMS, OUTPARAMS = VM + 8, VM + 0x20, VM + 0x2C, VM + 0x30


def words(w, rnd, texts=WORDS):
    """Real texts for Scr_GetConstString's results."""
    strings(w, rnd)
    made["words"] = [WORD_IDS + 4 * i for i in range(len(texts))]
    for i, word in zip(made["words"], texts):
        w.write(POOL + 24 * i + 4, word.encode("latin1") + b"\0")


def vm(w, rnd):
    """The script VM's stack: some arguments of any type, and (mostly) room for a result."""
    for i in range(-10, 12):
        w.write(STACK + 8 * i, struct.pack("<ii", rnd.choice((0, 1, 2, 2, 2, 6, 7, 7, 7)), rnd.randrange(200)))
    w.u64(TOP, STACK)
    w.u64(MAXSTACK, STACK if rnd.random() < 0.05 else STACK + 0x100)
    w.write(INPARAMS, struct.pack("<II", rnd.randrange(3), rnd.choice((0, 1, 1, 2, 2, 3, 3, 4, 5, 6, 9))))


# An entity with (mostly) all its parts, the one commands are called on; its fields are made-up values
FIELDS = {0x158: CLIENT, 0x160: POOL + 0xA000, 0x168: POOL + 0xE000, 0x170: POOL + 0xE400, 0x178: POOL + 0xE800,
          0x180: POOL + 0xF000, 0x2D0: POOL + 0xF800, 0x330: POOL + 0xFA00, 0x260: POOL + 0xFC00}


def some_numbers():
    rnd = random.Random("numbers")
    return b"".join(struct.pack("<i", rnd.choice((0, 0, 1, 2, -1, rnd.randrange(8), rnd.randrange(2048),
                                                  rnd.getrandbits(32) - (1 << 31))))
                    for _ in range(0x8000))


NUMBERS = some_numbers()


def numbers(rnd, size):
    """`size` bytes of 32-bit numbers, mostly small ones."""
    at_ = 4 * rnd.randrange((len(NUMBERS) - size) // 4)
    return NUMBERS[at_:at_ + size]


def entity(w, rnd, ent=ENT, number=None, kinds=(0, 1, 1, 2, 3, 4, 4, 6, 14, 16, 17), missing=0.1, flags=None):
    """`kinds`: its eType is one of them, or made up in one of ten."""
    w.write(ent, numbers(rnd, 0x368))
    w.write(ent, struct.pack("<i", rnd.randrange(3) if number is None else number))
    w.write(ent + 0xD8, struct.pack("<H", rnd.choice(kinds) if rnd.random() < 0.9 else rnd.randrange(20)))
    w.write(ent + 0xFB, bytes([rnd.random() < 0.9]))
    # half of the time a class the commands ask for
    w.write(ent + 0x192, struct.pack("<H", rnd.choice(made["classes"]) if rnd.random() < 0.7 else rnd.randrange(40)))
    for field, at_ in FIELDS.items():
        w.u64(ent + field, 0 if rnd.random() < missing else at_)
    return ent


def constants(w, rnd):
    """scr_const: a string of its own for every field, a few of them none."""
    made["consts"] = [0x100 + i for i in range(0x400)]
    w.write(SCR_CONST, struct.pack("<1024H", *made["consts"]))
    classes = (0xD0, 0xD2, 0x13A, 0x13C, 0x142, 0x144, 0x148, 0xCC)
    made["classes"] = [0x100 + (o >> 1) for o in classes]
    if rnd.random() < 0.2:
        w.write(SCR_CONST + rnd.choice(classes), b"\0\0")


def world(w, rnd, **more):
    """All of the above, and the client the entity's points to."""
    words(w, rnd)
    vm(w, rnd)
    constants(w, rnd)
    w.u64(at(0x142FFE118), SERVER_CLIENT)
    entity(w, rnd, **more)
    for i in range(3):
        client = CLIENTS + CLIENT_SIZE * i
        w.write(client, numbers(rnd, CLIENT_SIZE))
        w.write(client + 0x5428, struct.pack("<I", rnd.choice((0, 1, 2, 2, 2))))
        w.write(client + 0x1A0, struct.pack("<I", rnd.randrange(18)))
        w.write(client + 0x54F4, struct.pack("<I", rnd.randrange(4)))
        for name in (0x54AC, 0x5534):
            w.write(client + name, rnd.choice((b"", b"Rezn0v", b"Mason", b"Rezn", b"a name of thirty-two characters.")).ljust(32, b"\0"))
    w.write(LEVEL, struct.pack("<QQii", CLIENTS, G_ENTITIES, 0x368, rnd.choice((0, 1, 4, 4))))
    w.write(LEVEL + 0x78, struct.pack("<iii", rnd.randrange(2), 0, rnd.choice((0, 1, 3, 3))))
    w.write(LEVEL + 0x7D0, struct.pack("<i", rnd.randrange(100000)))
    for i in range(3):  # the server's clients, whose fields are far apart
        base = SERVER_CLIENT + 0x4E380 * i
        w.write(base + 0x4048C, struct.pack("<I", rnd.choice((0, 0, 1))))
        w.write(base + 0x57F0, struct.pack("<II", rnd.choice((0, 0x8000, 0xFFFF)), rnd.getrandbits(32)))


# results passed back through a pointer: filled in with made-up values, the same in both runs. The pointer itself is to
# the caller's stack, so it isn't compared
made = {}


def begin(w, name):
    made["rnd"] = random.Random(f"{name} results")
    made["machine"] = w.m


def log(data):
    """Keeps (and so compares) what a pointer that isn't compared itself points to."""
    made["machine"].program_write(LOG + made.setdefault("log", 0), bytes(data).ljust(16, b"\0"))
    made["log"] += 16


def temp_entity(mu):
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 12))
    return SPAWNED


def origin_error(mu):
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 12))


def vector(mu):
    values = [made["rnd"].choice((0.0, 1.0, -1.0, made["rnd"].uniform(-40000, 40000), 1e30)) for _ in "xyz"]
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<3f", *values))


def client_stat(mu):
    value = made["rnd"].choice((0, 1, 0x7FFFFFFF, 0x80000001, 0xFFFFFFFF, 0x3FC00000, 0xC2F00000))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<I", value))
    return made["rnd"].randrange(3)


def const_string(mu):
    r = made["rnd"].random()
    if r < 0.15:
        return 0
    return made["rnd"].choice(made["words"] if r < 0.7 else made["ask"])


def entity_ref(mu):
    """Mostly one of the first four entities; now and then something that isn't an entity."""
    return made["rnd"].choice((0, 0, 0, 0, 0, 0, 0, 1)) << 16 | made["rnd"].randrange(4)


FAKES = {"Scr_GetVector": vector, "SV_GetClientStat": client_stat, "GetEntity": lambda mu: ENT,
         "GetPlayerEntity": lambda mu: ENT, "Scr_GetConstString": const_string, "Scr_GetEntityRef": entity_ref,
         "G_TempEntity": temp_entity, "Scr_NetworkOriginError": origin_error, "G_Spawn": lambda mu: SPAWNED}
OBSERVE = {"G_TempEntity": "xi", "Scr_NetworkOriginError": "sx", "Scr_GetVector": "iix", "SV_GetClientStat": "iqx", "Scr_GetArrayValues_Vector": "iixis"}


def case(name, setup=None, seeds=150, fakes=None, observe=None, imports=None, ask=(), **more):
    """auto() with the parts above. ask: fields of scr_const (offsets) the function compares a string argument with."""
    def both(w, rnd):
        made.clear()
        made["rnd"], made["machine"] = random.Random(f"{name} {rnd.random()} results"), w.m
        world(w, rnd)
        for i in range(4):
            entity(w, rnd, G_ENTITIES + 0x368 * i, i if rnd.random() < 0.9 else 18 + i)
            if i < 3 and rnd.random() < 0.9:
                w.u64(G_ENTITIES + 0x368 * i + 0x158, CLIENTS + CLIENT_SIZE * i)
        made["ask"] = [0x100 + (o >> 1) for o in ask] or made["consts"][:8]
        if setup:
            setup(w, rnd)

    fakes, observe = {**FAKES, **(fakes or {})}, {**OBSERVE, **(observe or {})}
    fakes.pop(name, None)  # not the function itself
    observe.pop(name, None)
    return auto(name, setup=both, seeds=seeds, fakes=fakes, observe=observe, imports={**IMPORTS, **(imports or {})}, **more)


def not_an_entity():
    """fakes: Scr_GetEntity's error ends the run, since what follows reads the entity it doesn't have."""
    def message(mu):
        made["stop"] = bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 14)) == b"not an entity\0"

    def internal(mu):
        if made.pop("stop", False):
            made["machine"].end_call()

    return {"Scr_SetErrorMessage": message, "Scr_ErrorInternal": internal}


def with_entity(name, fakes=None, **more):
    """A function that takes an entity from the script and goes on with it."""
    return case(name, fakes={**not_an_entity(), **(fakes or {})}, **more)


def maybe_none(mu):
    return ENT if made["rnd"].random() < 0.9 else 0


def session(w, rnd):
    """g_serverSession's users: registered or not, with or without a xuid."""
    for i in range(4):
        w.write(at(0x143044BC0) + 0x68 + 0x48 * i, struct.pack("<BxxxxxxxQ", rnd.random() < 0.8, rnd.choice((0, 5, 1 << 40))))


def blockers(w, rnd):
    """level.fxVisibilityEnts: some free, sometimes the entity's own among them, or all taken."""
    kind, own = rnd.randrange(4), rnd.randrange(32)
    for i in range(32):
        ent = G_ENTITIES + 0x368 * (100 + i) if kind == 3 or rnd.random() < 0.7 else 0
        if kind == 1 and i == own:
            ent = G_ENTITIES + 0x368 * rnd.randrange(4)
        w.write(at(0x141D05980) + 0x3B40 + 16 * i, struct.pack("<Qf4x", ent, 1.0))


def configstrings(w, rnd, start, count):
    """sv.configstrings from `start` on: names, then none; or full."""
    taken = rnd.randrange(1, count) if rnd.random() < 0.8 else count
    values = [0x500 + i if i < taken else made["consts"][0] for i in range(count)]
    w.write(at(0x14210A6C0) + 0x1024 + 2 * start, struct.pack(f"<{count}H", *values))


def corpses(w, rnd):
    """Player corpses by entity number, and the animation trees there are."""
    trees = [POOL + 0x1000 + 0x40 * i for i in range(6)]
    for i in range(4):
        w.write(at(0x141EDBC90) + 0x5FA0 + 0x888 * i, struct.pack("<Qi", trees[i], rnd.randrange(4)))
    count = rnd.randrange(5)
    w.write(at(0x14226A540) + 0x814, struct.pack("<I", count))
    for i, tree in enumerate(trees):
        w.u64(tree, POOL + 0x5000 + 8 * i)
        w.u64(at(0x14226A540) + 0x410 + 8 * i, POOL + 0x5000 + 8 * rnd.randrange(6))
    w.write(ENT + 0xD8, struct.pack("<H", rnd.choice((2, 2, 2, 1))))


# ---- the cases -----------------------------------------------------------------------------------------------------
COMMANDS = """
GScr_linelist Scr_RandomIntRange Scr_RandomFloatRange GScr_GetWeaponStatIndex GetStatFromState
GScr_AddRankXPValue GScr_SetLocalProfileVar GScr_SetLocalProfileArrayVar GScr_SetEMPJammed GetPlayerEntity
ScrCmd_EnableLinkTo CheckTimes Scr_NetworkOriginError GScr_GetXPScaled GScr_HasSeasonPass
Scr_PlaySoundAtPosition Scr_GetSpawnerTeamArray
Scr_SetWeapon GScr_DisconnectPaths GScr_TriggerIgnoreTeam
Scr_PrecacheItem Scr_CreateStreamerHint GScr_GetPartName
GScr_SetViewModelDepthOfField GScr_ViewKick GScr_LoadMap GScr_GetBaseWeaponItemIndex GScr_GetGameTypeEnumFromName
GScr_ReleaseClaimedTrigger GScr_GiveAchievement InfluencerTypeValidation GScr_GetEntAnimTree
GScr_MissileDroneSetVisible GScr_GetItemAttachmentAllocationCost
ScrCmd_stopanimscripted GScr_RecordLeaguePreLoser GScr_GetMoverEnt GScr_UpdateClientNames GScr_SetSpawnClientFlag
Scr_GetGameTypeNameForScript
""".split()
ENTITY_ARGUMENTS = """
ScrCmd_ShowToPlayer GScr_SetPlayerFinalForMatchRecording GScr_SetIgnoreEntForTrigger
ScrCmd_PlayerLinkedSetUseBaseAngleForViewClamp
""".split()
CASES = [case(name) for name in COMMANDS]
CASES += [case(name, fakes={"GetEntity": maybe_none}) for name in ("GScr_SetBurn", "GScr_SetElectrified", "GScr_SetWaterDrops")]
CASES += [with_entity(name) for name in ENTITY_ARGUMENTS]
CASES += [
    case("Scr_VerifyWeaponIndex", strings=(None, "none", "NONE", "nones", "", "m16_mp"), values=(0x100,)),
    # what the original leaves in a register an argument it no longer passes would be in isn't compared: the local
    # client Scr_NotifyId doesn't read, the tree Scr_GetAnim doesn't, the party Party_GetAssignedTeam doesn't
    case("ScrCmd_Delete", observe={"Scr_NotifyId": "ixiii"}),
    case("GScr_ClearAnim", observe={"Scr_GetAnim": "iix"}),
    with_entity("GScr_GetAssignedTeam", setup=lambda w, rnd: session(w, rnd), observe={"Party_GetAssignedTeam": "xq"}),
    case("GetPlayerStatValue", calls=MOVE_TO, observe={"GetStatFromState": "ix"}),
    case("GScr_SetNemesisXuid", calls=MOVE_TO, observe={"SV_SetClientStat": "ixq"}),
    with_entity("GScr_SetMissileOwner", calls={"setEnt@EntHandle": "v:qq"}),
    with_entity("Scr_FXBlockSight", setup=lambda w, rnd: blockers(w, rnd)),
    case("Scr_PrecacheShellShock", setup=lambda w, rnd: configstrings(w, rnd, 0x7FA, 16)),
    case("GScr_GetCorpseAnim", setup=lambda w, rnd: corpses(w, rnd)),
]
