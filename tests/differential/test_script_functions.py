"""More of the functions scripts call (game/g_scr_main.cpp, game_mp/g_scr_main_mp.cpp), Store build.

Inputs are auto.py's, as in test_script_commands.py: made-up entities, clients and globals, and made-up results from the
script argument functions. What reads tables (the game types, the corpses, the item table, the players of the session)
gets one written here.

Branches no input can reach: an array element's address compared with null (GScr_SetPlayerStatsForMatchRecording and the
other two that ask whether g_entities[n] is there, GScr_UpdateClientNames' name, GScr_IsSpawnPointVisible), a string
comparison that runs out of its 0x7FFFFFFF characters (Com_DevhostSystemForName, Scr_VerifyWeaponIndex,
GScr_SetHintString), a bounds test of a loop's own index (GScr_GetScriptMenuIndex, GScr_GetWeaponOptic), "codestate"
equal to a name already found to be "animscript" (Com_DevhostSystemForName), "fx/" ending before its third character
(Scr_LoadFX), the parameter count tested again (GScr_Detonate), and I_strncat overflowing a text whose length was just
checked or given null after its strlen (GScr_LogPrint).
"""
import functools
import random
import re
import struct

from unicorn import x86_const as X

from auto import POOL, auto
from harness import OBJECTS

# the addresses here are Store MP's; Zombies' functions are shown to be the same code (tools/match/twins.py)
auto = functools.partial(auto, builds=["t6mp_msstore"])


def at(va):
    return va

ENT = POOL + 0x2000     # an entity whose pointers are all valid
CLIENTS = OBJECTS + 0x60000  # level.clients, three of them; the entity has the first
CLIENT, CLIENT_SIZE = CLIENTS, 0x57F8
LEVEL = at(0x141D05980)
SERVER_CLIENT = OBJECTS + 0x100000  # svs.clients
VA_TEXTS = OBJECTS + 0x80000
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


def tolower(m, mu):
    """ASCII, as in the C locale the game runs in."""
    c = mu.reg_read(X.UC_X86_REG_ECX)
    return c + 32 if 65 <= c <= 90 else c


def result(model):
    """An import's model whose return value goes into rax."""
    def run(m, mu):
        mu.reg_write(X.UC_X86_REG_RAX, model(m, mu) & 0xFFFFFFFFFFFFFFFF)
    return run


CONVERT = "api-ms-win-crt-convert-l1-1-0.dll!"
STRING = "api-ms-win-crt-string-l1-1-0.dll!"
IMPORTS = {CONVERT + "atof": (atof, 1), CONVERT + "_strtoui64": (result(strtoui64), 1),
           STRING + "tolower": (result(tolower), 1), STRING + "strtok": (result(lambda m, mu: strtok(m, mu)), 1)}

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
    w.write(ent + 0x192, struct.pack("<H", rnd.choice(made["classes"]) if rnd.random() < 0.7 else 0 if rnd.random() < 0.3 else rnd.randrange(40)))
    for field, at_ in FIELDS.items():
        w.u64(ent + field, 0 if rnd.random() < missing else at_)
    return ent


def constants(w, rnd):
    """scr_const: a string of its own for every field, a few of them none."""
    made["consts"] = [0x100 + i for i in range(0x400)]
    w.write(SCR_CONST, struct.pack("<1024H", *made["consts"]))
    classes = (0xD0, 0xD2, 0x13A, 0x13C, 0x142, 0x144, 0x148, 0xCC)
    made["classes"] = [0x100 + (o >> 1) for o in classes]
    if rnd.random() < 0.4:
        for offset in rnd.sample(classes, 3):
            w.write(SCR_CONST + offset, b"\0\0")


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


def va(mu):
    """The text itself, with the arguments its format names, so that they are compared with it."""
    m, stack = made["machine"], mu.reg_read(X.UC_X86_REG_RSP)
    registers = [mu.reg_read(r) for r in (X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)]
    arguments = iter(registers + list(struct.unpack("<16Q", bytes(mu.mem_read(stack + 0x28, 128)))))

    def one(found):
        kind, value = found[0][-1], next(arguments)
        if kind == "s":
            return text(m, value)
        if kind in "fg":
            return repr(struct.unpack("<d", struct.pack("<Q", value))[0])
        return str(value if found[0] == "%llu" else chr(value & 0xFF) if kind == "c" else value & 0xFFFFFFFF)

    made["va"] = made.get("va", 0) + 1
    out = VA_TEXTS + 0x800 * (made["va"] % 8)
    m.program_write(out, re.sub(r"%[.0-9]*(?:llu|ld|[csidfg])", one, text(m, mu.reg_read(X.UC_X86_REG_RCX))).encode("latin1")[:0x7FF] + b"\0")
    return out


def vector(mu, more=()):
    values = [made["rnd"].choice((0.0, 1.0, -1.0, made["rnd"].uniform(-40000, 40000), 1e30, *more)) for _ in "xyz"]
    if made["rnd"].random() < 0.1:
        values = (0.0, 0.0, 0.0)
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


FAKES = {"va": va, "Scr_GetVector": vector, "SV_GetClientStat": client_stat, "GetEntity": lambda mu: ENT,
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


def not_an_entity(last):
    """fakes: the error about an argument that isn't an entity ends the run, since what follows reads the entity it
    doesn't have. `last`: how the last such error ends."""
    def message(mu):
        made["stop"] = text(made["machine"], mu.reg_read(X.UC_X86_REG_RDX)).endswith(last)

    def internal(mu):
        if made.pop("stop", False):
            made["machine"].end_call()

    return {"Scr_SetErrorMessage": message, "Scr_ErrorInternal": internal}


def with_entity(name, fakes=None, last="not an entity", **more):
    """A function that takes an entity from the script and goes on with it."""
    return case(name, fakes={**not_an_entity(last), **(fakes or {})}, **more)


def maybe_va(mu):
    return va(mu) if made["rnd"].random() < 0.9 else 0


def maybe_none(mu):
    return ENT if made["rnd"].random() < 0.9 else 0


# ---- the second part's state ----------------------------------------------------------------------------------------
# a position in the stats: (size in bits, elements, type) of its member; mostly one that can be read
MAX_CLIENTS_DVAR = 0x141F04878
MEMBERS, DDL, DVARS, FIELD = POOL + 0x18000, POOL + 0x18800, POOL + 0x18A00, POOL + 0x19000
KINDS = [(8, 1, 0), (32, 1, 2), (1, 1, 0), (96, 6, 1), (64, 2, 3), (32, 1, 3), (32, 1, 4), (32, 1, 5), (32, 1, 6), (32, 1, 7),
         (33, 1, 2), (0, 1, 2), (8, 1, 8), (8, 1, 9), (16, 2, 10)]
DDL_SIZE = 5000


def stats(w, rnd):
    for i, (size, count, kind) in enumerate(KINDS):
        w.write(MEMBERS + 0x30 * i, struct.pack("<QiiiiIIIiii", 0, size, 0, kind, 0, 0, 0, 0, count, 0, 0))
    w.write(DDL, struct.pack("<ii", 1, DDL_SIZE))
    w.write(at(0x143ED9A14), struct.pack("<I", rnd.choice((4, 4, 4, 0, 1, 2, 6, 8, 12))))
    w.write(at(0x143ED8224), struct.pack("<I", rnd.choice((0, 0, 4, 0x40))))


def move(mu, register, chance=0.85):
    """Leaves a position in the ddlState_t `register` points to; 1, or 0 (not found)."""
    rnd = made["rnd"]
    if rnd.random() > chance:
        return 0
    offset = rnd.choice((0, 5, 1000, DDL_SIZE - 1, DDL_SIZE, -3) if rnd.random() < 0.4 else (8, 64))
    member = 0 if rnd.random() < 0.03 and made.get("null member") else MEMBERS + 0x30 * rnd.randrange(len(KINDS))
    mu.mem_write(mu.reg_read(register), struct.pack("<iiQQQ", offset, -1, member, DDL, 0))
    return rnd.choice((1, 2))


def log_state(register, result=None):
    """A fake that keeps the position it is handed (its return code isn't set by the callers), and gives `result`()."""
    def fake(mu):
        log(mu.mem_read(mu.reg_read(register), 0x10))
        return result() if result else None
    return fake


def move_to(mu):
    return move(mu, X.UC_X86_REG_RDX)


def lookup(mu):
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 0x10))
    return move(mu, X.UC_X86_REG_R8)


def bits(mu):
    return made["rnd"].choice((0, 0, 1, 2, 7, 100, 0xFFFFFFFF))


def client_value(mu):
    """64 bits: a number, or for a text its address."""
    rnd = made["rnd"]
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<Q", rnd.choice(
        (0, 1, 0x3FC00000, 0xC2F00000, POOL + 24 * rnd.choice(made["words"]) + 4))))
    return rnd.randrange(3)


def dvar(w, rnd, pointer, at_, kinds=(1,), values=(0, 1), texts=(b"0", b"1", b"-7", b"")):
    """A dvar at at_: none one in five times, else of one of `kinds` (dvarType_t) with one of `values`, or a text."""
    kind = rnd.choice(kinds) if rnd.random() < 0.8 else 8
    w.write(at_, struct.pack("<QQiIi", 0, 0, 0, 0, kind))
    value = rnd.choice(values)
    w.write(at_ + 0x20, struct.pack("<Q", at_ + 0x80) if kind == 8 else struct.pack("<f4x", value) if kind == 2 else
            struct.pack("<q", value))
    w.write(at_ + 0x80, rnd.choice(texts) + b"\0")
    w.u64(at(pointer), 0 if rnd.random() < 0.1 else at_)


def switches(*pointers, more=None):
    """Bool dvars, mostly off."""
    def setup(w, rnd):
        stats(w, rnd)
        for i, pointer in enumerate(pointers):
            dvar(w, rnd, pointer, DVARS + 0x100 * i, values=(0, 0, 0, 1), texts=(b"0", b"0", b"", b"1"))
        if more:
            more(w, rnd)
    return setup


def game_type(w, rnd):
    """g_gametype: a text, or one of an enumeration's (none in it, once in a while)."""
    at_ = DVARS + 0x400
    dvar(w, rnd, 0x141D05948, at_, texts=(b"tdm", b"dom"))
    if rnd.random() < 0.5:
        w.write(at_ + 0x18, struct.pack("<I", 7))
        w.write(at_ + 0x20, struct.pack("<Q", rnd.randrange(2)))
        w.write(at_ + 0x50, struct.pack("<iiQ", rnd.choice((0, 2, 2)), 0, at_ + 0xA0))
        w.write(at_ + 0xA0, struct.pack("<QQ", at_ + 0xC0, at_ + 0xC8))
        w.write(at_ + 0xC0, b"tdm\0\0\0\0\0dom\0")


WEAPON, WEAPON_DEF, ATTACHMENTS = POOL + 0x19400, POOL + 0x19800, POOL + 0x1A800


def weapons(w, rnd):
    """Every weapon the same made-up one."""
    w.write(at(0x14265D3B0), struct.pack("<Q", WEAPON) * 256)
    w.write(WEAPON, numbers(rnd, 0x300))
    w.u64(WEAPON + 0x10, WEAPON_DEF if rnd.random() < 0.9 or not made.get("no weapon") else 0)
    w.u64(WEAPON + 0x30, ATTACHMENTS)
    w.write(WEAPON + 0x20C, struct.pack("<I", rnd.choice((0, 2, 2, 1 << 5, 1 << 29))))
    w.u64(ATTACHMENTS, rnd.choice((0, ATTACHMENTS + 0x40)))
    w.write(WEAPON_DEF, numbers(rnd, 0xC40))
    w.write(WEAPON_DEF + 0x34, struct.pack("<I", rnd.choice((0, 1, 1, 1, 2, 3))))
    w.write(WEAPON_DEF + 0x9A4, struct.pack("<I", rnd.choice((7, 7, 1))))


def weapon(mu):
    return made["rnd"].choice((0, 0x100, 0x105, 0x1005, 5, 0x105, 0x1E07, 5 << 14 | 0x207, 9 << 20 | 0x307))


def client_field(w, rnd):
    """A field of 1 to 31 bits among a player's or an entity's networked state."""
    size = rnd.choice((1, 2, 5, 8, 16, 31))
    low = rnd.randrange(32 - size)
    least = rnd.choice((0.0, -1.0, 10.0))
    w.write(FIELD, struct.pack("<28xIIffI8xB3xII", 4 * rnd.randrange(30), rnd.choice((0, 0, 1, 1, 2)), least,
                               least + rnd.choice((1.0, 100.0)), ((1 << size) - 1) << low, low, size, 1))


def field_set(mu):
    rnd = made["rnd"]
    if rnd.random() < 0.85:
        mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<i", rnd.randrange(12)))
        mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<Q", CLIENT))


OBJECTS_AT, CHILDREN_AT, VALUES_AT = POOL + 0x1B000, POOL + 0x1B400, POOL + 0x1B800


def script_arrays(w, rnd, kinds, values):
    """gScrVarGlob: 32 objects (some entities) and 32 values, each the next one's sibling up to an array's last."""
    for offset, at_ in ((0, OBJECTS_AT), (0x80, CHILDREN_AT), (0x180, VALUES_AT)):
        w.u64(at(0x142483A00) + offset, at_)
    for i in range(32):
        # an array's length, an entity's number (its two high bits are another thing's)
        w.write(OBJECTS_AT + 8 * i, struct.pack("<HHI", 0, rnd.choice((0, 1, 2, 3, 3, 0x4002)), rnd.choice((0x14,) * 6 + (0x15, 0x94))))
        w.write(CHILDREN_AT + 8 * i, struct.pack("<II", rnd.randrange(32), 0))
        w.write(VALUES_AT + 0x1C * i, struct.pack("<IIIBBHIII", rnd.choice(values), 0, 0, rnd.choice(kinds), 0, 0, 0,
                                                  0 if i % 6 == 5 else i + 1 & 31, 0))


def hint(mu):
    text = made["rnd"].choice((b"Press F", b"", b"x" * 1023))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R9), text + b"\0")


def hint_index(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<i", made["rnd"].choice((0, 5, 95, -1))))
    return made["rnd"].choice((0, 1, 1, 1))


def log_vectors(*registers, result=None):
    """A fake that keeps the vectors it is handed."""
    def fake(mu):
        for register in registers:
            log(mu.mem_read(mu.reg_read(register), 12))
        return result() if result else None
    return fake


def fx_angles(mu):
    for i in range(3):
        log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX) + 12 * i, 12))


def spawn_system(w, rnd):
    base = at(0x143E49810)
    for team in range(9):
        w.write(base + 0x328 * team, struct.pack("<4i", *(rnd.randrange(5) for _ in range(4))))
    for point in range(5):
        w.write(base + 0x1C68 + 0xC0 * point + 0x54, struct.pack("<i", rnd.randrange(4)))


ITEMS = at(0x1443B2110)
ITEM_INDEXES = (-1, 0, 1, 5, 255)


def items(w, rnd):
    for i in ITEM_INDEXES[1:]:
        record = bytearray(0x98)
        record[0xB] = rnd.choice((4, 4, 4, 5, 0, 1, 6))
        record[0xE] = rnd.randrange(3)
        record[0x34] = rnd.randrange(4)
        w.write(ITEMS + 8 + 0x98 * i, bytes(record))
    for i in range(3):
        w.write(at(0x140A53E38) + 0x98 * i, struct.pack("<I", 1 << rnd.randrange(4)))


def item_index(mu):
    return made["rnd"].choice(ITEM_INDEXES) & 0xFFFFFFFF


def root(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<QQ", POOL + 0x40, POOL + 0x80 + 8 * made["rnd"].randrange(4)))
    return mu.reg_read(X.UC_X86_REG_RCX)


def loadout_item(mu):
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 16))
    return item_index(mu)


def strtok(m, mu):
    """The next part of a text between any of the delimiters."""
    text_at, delimiters = mu.reg_read(X.UC_X86_REG_RCX), bytes(m.read_cstr(mu.reg_read(X.UC_X86_REG_RDX)))
    text_at = text_at or made["strtok"]
    while (c := bytes(mu.mem_read(text_at, 1))) != b"\0" and c in delimiters:
        text_at += 1
    end = text_at
    while (c := bytes(mu.mem_read(end, 1))) != b"\0" and c not in delimiters:
        end += 1
    if end == text_at:
        made["strtok"] = end
        return 0
    made["strtok"] = end if c == b"\0" else end + 1
    mu.mem_write(end, b"\0")
    return text_at


def item_text(mu):
    text_at = POOL + 0x1C000
    if made["rnd"].random() < 0.1:
        return 0
    made["machine"].program_write(text_at, made["rnd"].choice((b"specialty_a\0", b"specialty_a|specialty_b\0", b"\0", b"|x||y|\0")).ljust(32, b"\0"))
    return text_at


CHANNELS = at(0x143C483E0)


def channels(w, rnd):
    for i in range(6):
        w.write(CHANNELS + 0x21 * i, rnd.choice((b"", b"script", b"none", b"zzz")).ljust(32, b"\0") + bytes([rnd.randrange(2)]))


def dobjs(w, rnd):
    """The entities' DObjs, and what the last request left in the cache the function gets."""
    w.write(at(0x143FCE1A0), struct.pack("<20h", *(rnd.choice((0, 1, 1, 7)) for _ in range(20))))
    w.write(CONFIGSTRINGS + 2 * 0x436, struct.pack("<16H", *(rnd.choice((0, 0x1004, 0x1008)) for _ in range(16))))
    w.write(ENT + 0x188, struct.pack("<H", rnd.randrange(16)))
    number, = struct.unpack("<i", bytes(w.m.mu.mem_read(ENT, 4)))
    time, = struct.unpack("<i", bytes(w.m.mu.mem_read(LEVEL + 0x7D0, 4)))
    w.write(CACHE, struct.pack("<iiH", time + rnd.choice((0, 0, 0, 1)), number + rnd.choice((0, 0, 0, 1)), rnd.choice((7, 7, 8))))


CONFIGSTRINGS = at(0x14210A6C0) + 0x1024
CACHE = POOL + 0x1D000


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


def configstrings(w, rnd, start, count, ids=None):
    """sv.configstrings from `start` on: names (ids: only these), then none; or full."""
    taken = rnd.randrange(1, count) if count > 1 and rnd.random() < 0.8 else count
    values = [(rnd.choice(ids) if ids else 0x500 + i) if i < taken else made["consts"][0] for i in range(count)]
    w.write(CONFIGSTRINGS + 2 * start, struct.pack(f"<{count}H", *values))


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


def players(w, rnd):
    """com_maxclients in each form it is read in, svs, and the clients' connections."""
    dvar(w, rnd, MAX_CLIENTS_DVAR, DVARS, kinds=(6, 6, 7, 1, 2), values=(0, 1, 3, 3), texts=(b"3", b"2", b"0"))
    w.write(at(0x142FFD580), struct.pack("<i", rnd.choice((0, 1, 3))))
    w.write(at(0x142FFD580) + 0xB84, struct.pack("<i", 1234))
    for i in range(3):
        w.write(SERVER_CLIENT + 0x4E380 * i, struct.pack("<i", rnd.choice((0, 2, 3, 5))))


def long_words(w, rnd):
    """Texts up to more than there is room for."""
    made["words"] = [WORD_IDS + 0x40 * i for i in range(4)]
    for i, length in enumerate((3, 40, 700, 1023)):
        w.write(POOL + 24 * made["words"][i] + 4, bytes([97 + i]) * length + b"\0")


def effects(w, rnd):
    words(w, rnd, ("", "fx/a", "fx", "fxa", "weapon/flash", "FX/x"))
    configstrings(w, rnd, 0x636, 196)


def zombie_names(w, rnd):
    for i, pointer in enumerate((0x1427E7268, 0x1427E7270)):
        dvar(w, rnd, pointer, DVARS + 0x100 * i)
    w.write(at(0x141EF91E0) + 4, struct.pack("<ii", rnd.choice((0, 0, 1)), rnd.randrange(4)))
    w.write(at(0x140A53D88), struct.pack("<i", 0))
    w.write(at(0x140D3AC10), struct.pack("<i", rnd.choice((-1, -1, 0, 4, 9, 10, 11))))


def optics(w, rnd):
    """The weapon, the attachments' places on it, and whether he looks through the sight."""
    weapons(w, rnd)
    w.write(CLIENT + 0x1E0, struct.pack("<f", rnd.choice((1.0, 1.0, 1.0, 0.5))))
    for i in range(6):
        w.write(at(0x1443C19C0) + 0x48 * i, struct.pack("<ii56xB7x", rnd.choice((1, 2, 5, 5, 8, 9, 0x1E)), rnd.choice((0, 1, 1, 2)), rnd.random() < 0.8))
    w.write(at(0x1443C2230), struct.pack("<i", rnd.choice((0, 3, 6))))


# ---- the cases -----------------------------------------------------------------------------------------------------
COMMANDS = """
GScr_linelist Scr_RandomIntRange Scr_RandomFloatRange
GScr_AddRankXPValue GScr_SetLocalProfileVar GScr_SetLocalProfileArrayVar GScr_SetEMPJammed GetPlayerEntity
ScrCmd_EnableLinkTo CheckTimes Scr_NetworkOriginError GScr_HasSeasonPass
Scr_PlaySoundAtPosition Scr_GetSpawnerTeamArray
Scr_SetWeapon GScr_DisconnectPaths GScr_TriggerIgnoreTeam
Scr_PrecacheItem Scr_CreateStreamerHint
GScr_SetViewModelDepthOfField GScr_ViewKick GScr_LoadMap GScr_GetBaseWeaponItemIndex GScr_GetGameTypeEnumFromName
GScr_ReleaseClaimedTrigger GScr_GiveAchievement InfluencerTypeValidation GScr_GetEntAnimTree
GScr_GetItemAttachmentAllocationCost
ScrCmd_stopanimscripted GScr_RecordLeaguePreLoser GScr_GetMoverEnt GScr_UpdateClientNames GScr_SetSpawnClientFlag
Scr_GetGameTypeNameForScript
""".split()
ENTITY_ARGUMENTS = """
ScrCmd_ShowToPlayer GScr_SetIgnoreEntForTrigger
ScrCmd_PlayerLinkedSetUseBaseAngleForViewClamp
""".split()
CASES = [case(name) for name in COMMANDS]
CASES += [
    case("GScr_GetXPScaled", setup=lambda w, rnd: dvar(w, rnd, 0x141F04918, DVARS, kinds=(2, 2, 6), values=(1, 2, 3, 0),
                                                       texts=(b"1.5", b"0.5", b""))),
    case("GScr_MissileDroneSetVisible", setup=lambda w, rnd: weapons(w, rnd)),
    case("GScr_GetWeaponStatIndex", ranges={0: (0, 5)},
         fakes={"G_GetBaseWeaponItemIndex": lambda mu: made["rnd"].choice((0xFFFFFFFF, 0, 7))}, seeds=300),
]
CASES += [case(name, fakes={"GetEntity": maybe_none}) for name in ("GScr_SetBurn", "GScr_SetElectrified", "GScr_SetWaterDrops")]
CASES += [with_entity(name) for name in ENTITY_ARGUMENTS]
CASES += [
    case("Scr_VerifyWeaponIndex", strings=(None, "none", "NONE", "nones", "", "m16_mp"), values=(0x100,)),
    # what the original leaves in a register an argument it no longer passes would be in isn't compared: the local
    # client Scr_NotifyId doesn't read, the tree Scr_GetAnim doesn't, the party Party_GetAssignedTeam doesn't
    case("ScrCmd_Delete", observe={"Scr_NotifyId": "ixiii"}),
    case("GScr_ClearAnim", observe={"Scr_GetAnim": "iix"}),
    with_entity("GScr_SetPlayerFinalForMatchRecording", last="is not an entity."),
    with_entity("GScr_GetAssignedTeam", last="is not an entity.", setup=lambda w, rnd: session(w, rnd), observe={"Party_GetAssignedTeam": "xq"}),
    case("GetPlayerStatValue", calls=MOVE_TO, observe={"GetStatFromState": "ix"}),
    case("GScr_SetNemesisXuid", calls=MOVE_TO, observe={"SV_SetClientStat": "ixq"}),
    with_entity("GScr_SetMissileOwner", calls={"setEnt@EntHandle": "v:qq"}),
    with_entity("Scr_FXBlockSight", setup=lambda w, rnd: blockers(w, rnd)),
    case("Scr_PrecacheShellShock", setup=lambda w, rnd: configstrings(w, rnd, 0x7FA, 16),
         fakes={"SL_FindLowercaseString": lambda mu: made["rnd"].choice((0, 0x501, 0x503, 0x50A, 0x700))}),
    case("GScr_GetCorpseAnim", setup=lambda w, rnd: corpses(w, rnd)),
]

# ---- the second part -------------------------------------------------------------------------------------------------
RCX, RDX, R8, R9 = (getattr(X, f"UC_X86_REG_{r}") for r in ("RCX", "RDX", "R8", "R9"))
NO_SET, NO_TRACK, DEFER = 0x141F04970, 0x141F04980, 0x14265CE40
STATE = {"GScr_MoveToStatPath": lambda mu: move(mu, RCX), "DDL_MoveTo": move_to, "DDL_Buffer_ReadBits": bits}
STATE_SEEN = {"GScr_MoveToStatPath": "xi"}
AMOUNT = {"GetStatValueFromParams": "i"}


def on(made_case, pointers):
    """The case with these arguments instead of made-up ones."""
    for one in made_case["inputs"]:
        for i, pointer in pointers.items():
            one["args"][i] = ("q", pointer)
    return made_case


def one_stat(w, rnd):
    stats(w, rnd)
    w.write(STAT, struct.pack("<iiQQQ", 8, -1, MEMBERS + 0x30 * rnd.randrange(len(KINDS)), DDL, 0))


STAT = POOL + 0x18900


def spawned():
    return SPAWNED


CASES += [
    on(case("GetStatFromState", setup=lambda w, rnd: one_stat(w, rnd), seeds=300), {1: STAT}),
    # stats. The new value given to SV_SetClientStat is 32 bits: the upper half is never set
    case("GScr_MoveToStatPath", args="pi", setup=stats, fakes={"DDL_Lookup_MoveTo": lookup}, observe={"DDL_Lookup_MoveTo": "xsx"},
         ranges={1: (0, 9)}, seeds=300),
    case("GScr_GetDStat", setup=stats, fakes={**STATE, "SV_GetClientStat": client_value},
         observe={**STATE_SEEN, "SV_GetClientStat": "ixx"}, seeds=300),
    case("GScr_GetDStatArrayCount", setup=stats, fakes=STATE, observe=STATE_SEEN),
    case("GetGameTypeStatValue", setup=switches(more=game_type), calls={"DDL_MoveTo": "i:qxisss"},
         fakes={**STATE, "va": maybe_va, "GetStatFromState": log_state(RDX, lambda: 7.5)}, observe={"GetStatFromState": "ix"}),
    case("SetPlayerStatValue", setup=stats, calls={"DDL_MoveTo": "i:qxiss"},
         fakes={**STATE, "SV_SetClientStat": log_state(RDX)}, observe={"SV_SetClientStat": "ixi"}),
    case("SetGameTypeStatValue", setup=switches(more=game_type), calls={"DDL_MoveTo": "i:qxisss"},
         fakes={**STATE, "va": maybe_va, "SV_SetClientStat": log_state(RDX)}, observe={"SV_SetClientStat": "ixi"}),
    case("UpdateStatRatio_GetStatName"),
    case("GetStatValueFromParams"),
    case("GScr_UpdateStatRatio", setup=switches(NO_TRACK), strings=(None, "KILLS", "DEATHS"), seeds=300),
    case("GScr_AddDStat", seeds=400, setup=switches(NO_SET), fakes={**STATE, "GScr_AddStatFromState": log_state(RDX)},
         observe={**STATE_SEEN, "GScr_AddStatFromState": "xxiq"}),
    case("GScr_AddPlayerStat", setup=switches(NO_TRACK)),
    case("GScr_AddPlayerStatWithGameTypeInternal", setup=switches(NO_TRACK), seeds=300),
    case("GScr_AddGameTypeStatInternal", setup=switches(more=game_type), calls={"DDL_MoveTo": "i:qxiss"},
         fakes=STATE, observe={"GScr_AddGameTypeStatMoreInternal": "qisqxi"}, strings=(None, "KILLS", "DEATHS")),
    case("GScr_GameHistoryFinishMatch", setup=switches(NO_SET)),
    case("GScr_CheckWeaponMastery", setup=stats, calls={"DDL_MoveTo": "i:qxissss", "DDL_Buffer_ReadBits": "i:qii"}, fakes=STATE,
         ranges={1: (0, 2)}),
    case("GScr_GetNumChallengesComplete", setup=switches(0x1425A1F48), seeds=300,
         calls={"DDL_MoveTo": "i:qxisss", "DDL_Buffer_ReadBits": "i:qii", "LiveStorage_VerifyStatsPresent": "b:iissi",
                "LiveStorage_GetStatsBufferWithCaller": "q:iib"}, fakes=STATE),
    with_entity("GScr_UploadStats", setup=lambda w, rnd: players(w, rnd)),
    case("ItemRestricted", setup=switches(0x141F049B0, more=items), calls={"DDL_MoveTo": "i:qxis", "DDL_Buffer_ReadBits": "i:qii"},
         fakes=STATE, ranges={0: (0, 2), 1: (-1, 5)}, seeds=300),
    with_entity("GScr_SetPlayerStatsForMatchRecording", last="is not an entity.", setup=stats, seeds=300,
                fakes={"MatchRecord_SearchCreateForPlayer": lambda mu: 5 if move(mu, RDX) else 0xFFFFFFFF, "DDL_Lookup_MoveTo": lookup},
                observe={"MatchRecord_SearchCreateForPlayer": "qx", "DDL_Lookup_MoveTo": "xsx"}),
    # entities, grenades, turrets and triggers
    case("GScr_Launch", fakes={"Scr_GetVector": lambda mu: vector(mu, (float("inf"), float("nan")))}),
    case("GScr_StartFadingBlur", fakes={"GetEntity": maybe_none}),
    case("GScr_SetBlur", fakes={"GetEntity": maybe_none}),
    with_entity("ScrCmd_SetVisionSetForPlayer"),
    case("GScr_printChannelSet", setup=channels, seeds=500),
    case("Com_DevhostSystemForName", strings=(None, "", "entinfo", "EntInfo", "animscript", "animscripts", "codestate", "CODESTATE", "zzz")),
    case("GScr_LogPrint", setup=lambda w, rnd: long_words(w, rnd), observe={"G_LogPrintf": "s"}),
    case("ScrCmd_SetPhysParams", setup=lambda w, rnd: w.write(at(0x143ED9A14), struct.pack("<I", rnd.choice((0x10, 0x10, 4))))),
    case("GScr_SetMode", ask=(0x314, 0x316, 0x318, 0x31A)),
    case("GScr_SetConvergenceTime", seeds=300),
    with_entity("GScr_ReviveObituary", seeds=300),
    case("ScrCmd_SpawnActor"),
    case("ScrCmd_SetSlowMotion", setup=lambda w, rnd: players(w, rnd)),
    case("ScrCmd_ItemWeaponSetAmmo", fakes={"Scr_GetInt": lambda mu: made["rnd"].choice((0, 1, 1, 7, 30, 0xFFFFFFFF))}, seeds=300),
    case("GScr_IsBonusCardActive", fakes={"Scr_GetInt": lambda mu: made["rnd"].choice((0, 1, 3, 7, 8, 9, 10, 11, 14, 15))}, seeds=300),
    case("Scr_Objective_SetSize", fakes={"Scr_GetInt": lambda mu: made["rnd"].choice((0, 1, 31, 32))}, seeds=300),
    case("GScr_SpawnCollision", seeds=100),
    with_entity("GScr_Detonate", setup=switches(DEFER, more=lambda w, rnd: weapons(w, rnd)), calls={"setEnt@EntHandle": "v:qq"}, seeds=300),
    case("GScr_SetPerkForTrigger"),
    with_entity("GScr_ClientClaimTrigger", seeds=300),
    with_entity("GScr_ClientReleaseTrigger", seeds=300),
    case("GScr_SetHintString", fakes={"Scr_ConstructMessageString": hint, "G_GetHintStringIndex": hint_index},
         observe={"Scr_ConstructMessageString": "iisxi", "G_GetHintStringIndex": "xs"}),
    case("GScr_SetHintStringForPerk", fakes={"Scr_ConstructMessageString": hint, "G_GetHintStringIndex": hint_index},
         observe={"Scr_ConstructMessageString": "iisxi", "G_GetHintStringIndex": "xs"}, seeds=300),
    case("GScr_GibEnt", ask=(0x4FE, 0x500), setup=lambda w, rnd: script_arrays(w, rnd, (7,) * 12 + (2,), (0, 1, 2, 3, 4, 5, 6, 7) * 3 + (8,)),
         fakes={"Scr_GetPointerType": lambda mu: made["rnd"].choice((0x15, 0x15, 0x15, 0x14)), "Scr_GetObject": lambda mu: made["rnd"].randrange(32)}),
    case("GScr_AddSpawnPoints", setup=lambda w, rnd: script_arrays(w, rnd, (1,) * 12 + (2,), range(32)),
         fakes={"Scr_GetObject": lambda mu: made["rnd"].randrange(32), "GetVariable": lambda mu: made["rnd"].randrange(32)}),
    # the angles aren't passed: what the register holds is left over
    case("GScr_IsSpawnPointVisible", seeds=100,
                fakes={"SpawnSystem_IsSpawnPointVisible": log_vectors(RCX, result=lambda: made["rnd"].randrange(2))},
                observe={"SpawnSystem_IsSpawnPointVisible": "xxiqbqq"}),
    with_entity("GScr_GetSortedSpawnPoints", setup=spawn_system, fakes={
        "Scr_GetTeam": lambda mu: made["rnd"].randrange(9), "SpawnSystem_UpdateSpawnPointsForPlayer": lambda mu: made["rnd"].randrange(4)}),
    case("GScr_GetScriptMenuIndex", setup=lambda w, rnd: configstrings(w, rnd, 0x80A, 32, made["words"] + [0]),
         strings=(None, "none", "default", "", "class_menu"), fakes={}, seeds=100),
    case("Scr_LoadFX", setup=lambda w, rnd: effects(w, rnd), seeds=300,
         fakes={"SL_FindLowercaseString": lambda mu: made["rnd"].choice((0, 0x501, 0x503, 0x50A, 0x700))}),
    case("Scr_SpawnFX", keep=("Vec3Normalize",), seeds=300, fakes={"Scr_SetFxAngles": fx_angles}, observe={"Scr_SetFxAngles": "ixq"}),
    case("Scr_SetExponentialFog", seeds=100),
    on(case("GScr_UpdateTagInternal", args="pip", setup=dobjs, ranges={1: (6, 9)}, seeds=300), {0: ENT, 2: CACHE}),
    case("GScr_SetMiniMap", keep=("_libm_sse2_sincosf_",), setup=lambda w, rnd: configstrings(w, rnd, 0x422, 1, made["words"] + [0]) if
         rnd.random() < 0.9 else None, seeds=100),
    # networked fields
    case("GScr_CodeSetClientField", setup=client_field, seeds=300, fakes={
        "GetEntity": maybe_none, "GScr_GetFieldSetForEntityType": field_set,
        "BG_GetClientField": lambda mu: FIELD if made["rnd"].random() < 0.9 else 0}, observe={"GScr_GetFieldSetForEntityType": "qxx"}),
    case("GScr_CodeSetPlayerStateClientField", setup=client_field, seeds=300, fakes={"BG_GetClientField": lambda mu: FIELD}),
    case("GScr_CodeGetPlayerStateClientField", setup=client_field, fakes={"BG_GetClientField": lambda mu: FIELD}),
    case("GScr_SetZombieName", seeds=400, setup=lambda w, rnd: zombie_names(w, rnd), observe={"SV_ZombieNameRandomFriend": "ix"}),
    case("GScr_GetPartName", calls={"SV_XModelGet": "q:s"}),
    case("GScr_GetLoadoutPerks", setup=items, seeds=100, observe={"Scr_GetCACRoot": "xqi", "BG_UnlockablesGetLoadoutItem": "xii"}, fakes={
        "Scr_GetCACRoot": root, "BG_UnlockablesGetLoadoutItem": loadout_item, "BG_UnlockablesGetItemIndexFromRef": item_index,
        "BG_UnlockablesGetColStringForItemIndex": item_text, "Scr_GetInt": lambda mu: made["rnd"].choice((0, 9, 10, 14))}),
    case("GScr_GetWeaponOptic", setup=lambda w, rnd: optics(w, rnd), fakes={"BG_GetWeaponForFullName": weapon}, seeds=300),
]
# thrown grenades: the vectors handed over are the caller's own
GRENADE = {"G_FireGrenade": log_vectors(RDX, R8, result=spawned), "BG_GetWeaponForFullName": weapon}
CASES += [case(name, setup=weapons, fakes=GRENADE, observe={"G_FireGrenade": "qxxibii"}) for name in
          ("ScrCmd_MagicGrenadeType", "GScr_MagicGrenade")]


# ---- arrays of vectors -----------------------------------------------------------------------------------------------
def vector_values(w, rnd):
    """script_arrays' values as vectors, by handles into the table of them."""
    script_arrays(w, rnd, (4,) * 20 + (6,), range(32))
    w.u64(at(0x142EFEE08), POOL + 0x1C400)
    for i in range(32):
        w.u64(POOL + 0x1C400 + 8 * i, POOL + 0x1C600 + 12 * i)
        w.write(POOL + 0x1C600 + 12 * i, struct.pack("<3f", *(rnd.uniform(-500, 500) for _ in "xyz")))


def lock(m, mu):
    """_Mtx_lock and _Mtx_unlock: which, on what; now and then it can't be locked."""
    log(struct.pack("<Q", mu.reg_read(RCX)))
    return 5 if made["rnd"].random() < 0.01 else 0


def throw(m, mu):
    log(struct.pack("<Q", mu.reg_read(RCX) & 0xFFFFFFFF))
    m.end_call()
    return 0


def vector_array(mu):
    count = made["rnd"].choice((0, 1, 3, 7))
    for i in range(count):
        mu.mem_write(mu.reg_read(R8) + 12 * i, struct.pack("<3f", *(made["rnd"].choice((0.0, 1.0, -7.5, 100.0)) for _ in "xyz")))
    return count


def sort(m, mu):
    """qsort of scored points by their second number, as the comparison both runs hand over does (tested on its own)."""
    base, count, size = (mu.reg_read(r) for r in (RCX, RDX, R8))
    data = bytes(mu.mem_read(base, count * size))
    points = sorted((data[i:i + size] for i in range(0, len(data), size)), key=lambda p: struct.unpack("<3f", p)[1])
    mu.mem_write(base, b"".join(points))
    return 0


CPP = "MSVCP140.dll!"
SCORES = (0.0, 1.0, -1.0, 2.5, 1e30)


def scores(w, rnd):
    w.write(POOL + 0x40, struct.pack("<3f", 1.0, rnd.choice(SCORES), 2.0))
    w.write(POOL + 0x80, struct.pack("<3f", 2.0, rnd.choice(SCORES), 1.0))


CASES += [
    case("Scr_GetArrayValues_Vector", args="iipis", setup=vector_values, ranges={0: (0, 2), 1: (0, 31), 3: (2, 5)}, seeds=400,
         fakes={"GetVariable": lambda mu: made["rnd"].randrange(32)},
         imports={CPP + "_Mtx_lock": (result(lock), 1), CPP + "_Mtx_unlock": (result(lock), 1),
                  CPP + "?_Throw_C_error@std@@YAXH@Z": (result(throw), 1)}),
    on(case("sort_scored_spawn_point_vectors_ascending", args="pp", setup=scores, seeds=60), {0: POOL + 0x40, 1: POOL + 0x80}),
    case("GScr_QSortScoredSpawnPointArrayAscending", seeds=100, observe={"Scr_AddVector": "ix"},
         imports={"api-ms-win-crt-utility-l1-1-0.dll!qsort": (result(sort), 4)},
         fakes={"Scr_GetPointerType": lambda mu: made["rnd"].choice((0x15, 0x15, 0x15, 0x14)),
                "Scr_GetArrayValues_Vector": vector_array, "Scr_AddVector": log_vectors(RDX)}),
]
