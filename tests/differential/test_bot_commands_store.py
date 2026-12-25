"""Where bots are going (game_mp/bot.cpp, bot_navigation.cpp) and the players' script commands added last
(game_mp/g_client_script_cmd_mp.cpp), Store MP. The made-up players and bots are test_client_script_commands.py's."""
import struct

import test_client_script_commands as players_test
from store_globals import at
from test_client_script_commands import BOT_MEMORY, CLIENT_MEMORY, CLIENTS, POOL, SERVER_VM, X, auto, bots, held, players
from test_script_setup_store import dvar, put, reg, va

S = {}
NODES = POOL + 0xA000
LEVEL = 0x141D05980
WORD = {"Scr_GetConstString": lambda mu: S["rnd"].choice(S["ids"])}


def world(setup):
    def run(w, rnd):
        setup(w, rnd)
        S.clear()
        S.update(m=w.m, rnd=rnd, ids=[0, 1, 2, 3])
        import test_script_setup_store
        test_script_setup_store.S.update(m=w.m, rnd=rnd)
    return run


def goals(w, rnd):
    """Bots whose goals have priorities and times of a small range, and whose paths go over a few nodes."""
    bots(w, rnd)
    world_data = POOL + 0x9F00
    w.u64(va("gameWorldCurrent"), world_data)
    w.u64(world_data + 0x10, NODES)
    for n in range(4):
        bot = BOT_MEMORY + 0x540 * n
        w.u64(bot, 0x141DEB320 + 0x368 * n)
        in_use = rnd.choice(((0, 1, 1, 2, 3), (0, 0, 0, 1)))
        for i in range(4):
            w.write(bot + 8 + 0x28 * i, struct.pack("<3f", *(rnd.uniform(-20, 20) for _ in range(3))))
            w.write(bot + 8 + 0x28 * i + 0x18, struct.pack("<fIHxxi", rnd.choice((5.0, 30.0)), rnd.randrange(3),
                                                            rnd.randrange(4), rnd.choice(in_use)))
        w.write(bot + 0x45C, struct.pack("<h", rnd.choice((-1, 0, 1, 2, 5))))
        w.write(bot + 0xA8, struct.pack("<I", rnd.choice((0, 0, 0, 0x100, 5))))
        w.write(bot + 0xB8, struct.pack("<I", rnd.choice((0, 1000, 1001))))
        for i in range(5):
            w.write(bot + 0xDC + 0x1C * i + 0x18, struct.pack("<i", rnd.randrange(-1, 4)))
        client = POOL + 0x4000 + 0x800 * n
        w.write(client + 0x54F4, struct.pack("<i", rnd.choice((0, 1, 2, 3, 8, 9))))
        cl = CLIENT_MEMORY + 0x4E380 * n
        w.write(cl, struct.pack("<I", rnd.choice((5, 5, 5, 4))))
        w.u64(cl + 0x57A8, rnd.choice((0, 0x141DEB320 + 0x368 * n, 0x141DEB320 + 0x368 * n)))
        w.write(0x141DEB320 + 0x368 * n + 0x134, struct.pack("<3f", *(rnd.uniform(-20, 20) for _ in range(3))))
    links = POOL + 0xB000
    for i in range(4):
        node, count = NODES + 0xB0 * i, rnd.randrange(4)
        w.write(node + 0x44, struct.pack("<H", count))
        w.u64(node + 0x48, links + 0x40 * i)
        w.write(node + 0x58, struct.pack("<I", rnd.choice((0x11111111, 0x81234567, 0, 0x99999999))))
        for k in range(count):
            w.write(links + 0x40 * i + 0x10 * k + 6, bytes((rnd.random() < 0.15,)))
    w.write(LEVEL + 0x7D0, struct.pack("<I", 1000))
    w.u64(LEVEL, POOL + 0x4000)  # level.clients: only the first is a whole one
    dvar(w, rnd, "com_maxclients", POOL + 0x3500, (0, 4, 4, 3))
    dvar(w, rnd, "bot_AllowGrenades", POOL + 0x3600, (0, 1, 1, 1))


def bot_function(name, args, **more):
    case = auto(name, "0" * len(args(0)), setup=world(goals), seeds=300, **more)
    for i, one in enumerate(case["inputs"]):
        one["args"] = args(i)
    return case


BOT = lambda i: ("q", BOT_MEMORY + 0x540 * (i % 4))
VECTORS = {"v": 0}


def vector(mu):
    n = reg(mu, "RDX")
    mu.mem_write(reg(mu, "R8"), struct.pack("<3f", 10.75 + n, -20.5, 1e5 * (n + 1)))


def contents(register, result=None, then=None):
    """Compares the vec3_t the callee is given by its contents."""
    def run(mu):
        S["m"].observed.append(("vector", bytes(mu.mem_read(reg(mu, register), 12))))
        if then:
            then(mu)
        return result(mu) if result else None
    return run


def text_of(mu):
    """va's arguments as the format says, those on the stack included."""
    text = S["m"].read_cstr(reg(mu, "RCX"))
    kinds = [text[i + 1:i + 2] for i in range(len(text)) if text[i:i + 1] == b"%"] if isinstance(text, bytes) else []
    given = [reg(mu, r) for r in ("RDX", "R8", "R9")]
    given += struct.unpack("<8Q", bytes(mu.mem_read(reg(mu, "RSP") + 0x28, 64)))
    out = [text]
    for kind, value in zip(kinds, given):
        out.append(S["m"].read_cstr(value) if kind == b"s" else value if kind == b"f" else value & 0xFFFFFFFF)
    S["m"].observed.append(("va", *out))
    return POOL


VA = {"fakes": {"va": text_of}, "observe": {"va": "x"}}


def types(w, rnd):
    players(w, rnd)
    top = POOL + 0x3000
    w.write(top - 8, struct.pack("<4I", rnd.choice((4, 4, 3, 3, 2, 6)), 0, rnd.choice((4, 4, 4, 1)), 0))


def trajectory(mu):
    tr = bytes(mu.mem_read(reg(mu, "RCX"), 0x24))
    S["m"].observed.append(("trajectory", tr[:1], tr[4:8], tr[12:], reg(mu, "RDX") & 0xFFFFFFFF))
    mu.mem_write(reg(mu, "R8"), struct.pack("<3f", 3.0, 4.5, -5.0))


def predicted(w, rnd):
    goals(w, rnd)
    for n in range(4):
        w.u64(0x141DEB320 + 0x368 * n + 0x158, rnd.choice((0, POOL + 0x4000)))
        w.write(0x141DEB320 + 0x368 * n, struct.pack("<I", 0 if rnd.random() < 0.7 else n))
    w.u64(LEVEL, POOL + 0x4000)


def throw(mu):
    """Bot_ProjectileTry: it may choose the weapon to throw."""
    S["m"].observed.append(("target", bytes(mu.mem_read(reg(mu, "RDX"), 12))))
    put(reg(mu, "RCX") + 0xA8, "I", S["rnd"].choice((0, 0x100, 5)))
    return 1


def spawn_weapon(w, rnd):
    held(w, rnd)
    w.u64(CLIENTS, CLIENT_MEMORY)
    w.u64(LEVEL + 0x60, BOT_MEMORY)
    w.write(va("bg_lastParsedWeaponIndex"), struct.pack("<I", rnd.choice((4, 6, 6, 6, 0xFFFFFFFF))))
    for i in range(8):
        w.write(POOL + 0x8000 + 0x1000 * i + 0x144, struct.pack("<I", rnd.choice((3, 3, 0))))
    for n in range(4):
        w.write(CLIENT_MEMORY + 0x4E380 * n + 0x4048C, struct.pack("<I", rnd.randrange(3)))


FLAGS = ("hud_visible", "g_compassShowEnemies", "radar_client", "killcam_nemesis", "Radar_Client", "none", "")
TEXTS = (b"", b"plain", b'say "hi"', b"it\x92s", b'"\x92' * 300, b"x" * 1100)


def named(texts, base=players):
    def run(w, rnd):
        base(w, rnd)
        w.u64(LEVEL, POOL + 0x4000)
        for n in range(1, 4):  # level.clients is an array: only the first is in made-up memory
            w.write(0x141DEB320 + 0x368 * n, struct.pack("<I", 0))
        table = POOL + 0x10000
        w.u64(at(0x142275610), table)
        for i, text in enumerate(texts):
            w.write(table + 24 * 50 * (i + 1) + 4, text + b"\0")
    return run


def profile(w, rnd):
    named(TEXTS, types)(w, rnd)


def ids(count):
    return {"Scr_GetConstString": lambda mu: S["rnd"].choice([0] + [50 * (i + 1) for i in range(count)] * 3)}


def message(mu):
    mu.mem_write(reg(mu, "R9"), S["rnd"].choice(TEXTS[:5]) + b"\0")


def menu(w, rnd):
    players(w, rnd)
    w.u64(CLIENTS, CLIENT_MEMORY)
    for n in range(4):
        w.write(POOL + 0x4000 + 0x800 * n + 0x5428, struct.pack("<I", rnd.choice((2, 2, 1))))
    dvar(w, rnd, "com_maxclients", POOL + 0x3500, (0, 1, 2, 4, 4))


def command(mu):
    S["m"].observed.append(("text", S["m"].read_cstr(reg(mu, "R8")), reg(mu, "RDX"), reg(mu, "R9") & 0xFF,
                            struct.unpack("<I", bytes(mu.mem_read(reg(mu, "RSP") + 0x28, 4)))[0]))
    mu.mem_write(reg(mu, "RCX"), b"N 12 1" + b"\0" if S["rnd"].random() < 0.5 else b"M" * 64)


# Scr_NotifyId doesn't read the client's number, its second argument, and the original leaves what was in the register
NOTIFY = {"Scr_NotifyId": "ixiii"}

# A weapon PlayerCmd_setSpawnWeapon has found held is found again: 140274193 can't be reached.
# Nor can 14027E489 and 14027E507 in PlayerCmd_SetClientUIVisibilityFlag: no name, and the flag's text at the address 0.
CASES = [
    bot_function("Bot_GetCurrentGoal", lambda i: [BOT(i)]),
    bot_function("Bot_GoalFailed", lambda i: [BOT(i), ("q", BOT(i)[1] + 8 + 0x28 * (i // 4 % 4))], observe=NOTIFY,
                 keep=("Bot_GetCurrentGoal",)),
    bot_function("Bot_FreePath", lambda i: [BOT(i)]),
    bot_function("Bot_InvalidatePaths", lambda i: []),
    bot_function("G_BotGoalAdd", lambda i: [("q", CLIENT_MEMORY + 0x4E380 * (i % 4)), ("q", POOL + 0x800),
                                            ("q", 0 if i % 3 else NODES + 0xB0), ("f", 12.5), i // 4 % 5, i // 20 % 5], observe=NOTIFY),
    auto("PlayerCmd_BotAddGoal", setup=world(goals), seeds=300, observe={
        "Scr_GetVector": "iix", "Scr_GetPathnode": "xi", "G_BotGoalAdd": "qxqx"}, fakes={
            **WORD, "Scr_GetVector": vector, "G_BotGoalAdd": contents("RDX", lambda mu: S["m"].observed.append((
                "rest", mu.reg_read(X.UC_X86_REG_XMM3) & 0xFFFFFFFF, struct.unpack("<IxxxxH", bytes(mu.mem_read(
                    reg(mu, "RSP") + 0x28, 10))))) or S["rnd"].randrange(2))}),
    auto("PlayerCmd_BotAtGoal", setup=world(goals), seeds=400, fakes=WORD, keep=("Bot_GetCurrentGoal",)),
    auto("PlayerCmd_BotPredictPosition", setup=world(predicted), seeds=300, calls={
        "Scr_AddVector": "v:ix", "BG_EvaluateTrajectory": "v:xxx"}, fakes={
            "Scr_AddVector": contents("RDX"), "BG_EvaluateTrajectory": trajectory,
            "Scr_GetEntityRef": lambda mu: S["rnd"].choice((0, 1, 2, 3, 0x10002))}),
    auto("PlayerCmd_BotThrowGrenade", setup=world(goals), seeds=400, calls={"BG_GetWeaponForFullName": "i:sx"},
         observe={"Scr_GetVector": "iix", "Bot_ProjectileTry": "qxix"}, fakes={
             **WORD, "Scr_GetVector": vector, "Bot_ProjectileTry": throw,
             "BG_GetWeaponForFullName": lambda mu: S["rnd"].choice((0, 0x100, 5, 6, 7)),
             "BG_WeaponAmmo": lambda mu: S["rnd"].choice((0, 1, 5))}),
    auto("PlayerCmd_CameraSetPosition", setup=world(types), seeds=300, observe={"Scr_GetVector": "iix", **VA["observe"]},
         fakes={"Scr_GetVector": vector, **VA["fakes"], "Scr_GetEntityRef": lambda mu: S["rnd"].choice((0, 1, 2, 3, 0x10002))}),
    auto("PlayerCmd_setSpawnWeapon", setup=world(spawn_weapon), seeds=400, observe={"G_SelectWeapon": "ii"}, fakes={
        "BG_GetWeaponForFullName": lambda mu: S["rnd"].choice((0, 0x100, 1, 2, 0x103, 5, 6)),
        "BG_GetAltWeapon": lambda mu: S["rnd"].choice((0, 0x100, 1, 2, 0x103, 5, 6))}),
    auto("PlayerCmd_SetClientProfileVar", setup=world(profile), seeds=300, keep=("chkstk",), observe={
        "Scr_ConstructMessageString": "iisxi", **VA["observe"]}, fakes={
            **ids(len(TEXTS)), **VA["fakes"], "Scr_ConstructMessageString": message}),
    auto("PlayerCmd_SetClientUIVisibilityFlag", setup=world(named([f.encode() for f in FLAGS])), seeds=300,
         fakes={**ids(len(FLAGS)), "Scr_GetInt": lambda mu: S["rnd"].choice((0, 0, 1, 7))}),
    auto("PlayerCmd_OpenMenuNoMouse", setup=world(menu), seeds=300, calls={"snprintf_legacy": "i:xqsi"},
         observe={"SV_SendServerCommand": "qiss"}, fakes={"snprintf_legacy": command}),
]
