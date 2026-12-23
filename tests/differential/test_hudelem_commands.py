"""Hud elements' script commands (game/g_hudelem.cpp) and the numbers the server gives names (game_mp/g_utils_mp.cpp),
Store build.

Inputs come from the original functions (auto.py): made-up hud elements and config strings, and made-up results from the
script argument functions they call.
"""
import functools
import struct

from auto import POOL, auto
from store_globals import at
from unicorn import x86_const as X

auto = functools.partial(auto, builds=["t6mp_msstore"])

SERVER_VM = 0x142483EF0  # gScrVmPub[SCRIPTINSTANCE_SERVER]
CONFIGSTRINGS = 0x14210A6C0 + 0x1024  # sv.configstrings
LEVEL_INITIALIZING = 0x141D05980 + 0x78
LOC_WARNINGS, LOC_WARNINGS_AS_ERRORS = 0x142121160, 0x142121158
UNDERSCORE = 0x141EF6A00  # scr_const._
HUD = POOL + 0x2000


def strings(w, rnd):
    w.u64(at(0x142275610), POOL)  # the string table: ids up to a few thousand stay in made-up memory


def stack(w, rnd):
    w.write(SERVER_VM + 0x30, struct.pack("<I", rnd.randrange(5)))
    top = POOL + 0x3000
    w.u64(SERVER_VM + 0x20, top)
    w.u64(SERVER_VM + 0x08, top if rnd.random() < 0.1 else top + 0x100)


def floats(rnd, n):
    return struct.pack(f"<{n}f", *(rnd.uniform(-200, 200) for _ in range(n)))


def hud(w, rnd):
    strings(w, rnd)
    stack(w, rnd)
    w.write(HUD, floats(rnd, 6))
    w.write(HUD + 0x64, struct.pack("<h", rnd.choice((0, 1, 5, 0x1FD, 0x1FE, 0x1FF, 0x200))))
    w.write(HUD + 0x70, bytes([rnd.choice((1, 1, 2))]))
    w.write(HUD + 0x7C, struct.pack("<I", rnd.choice((0, 1, 2, 0x3FF))))
    clients = POOL + 0x6000 - 0x5C0
    w.u64(0x141D05980, clients)
    state["n"] = 0
    state["w"] = w


state = {}


def number(*values):
    """Results for each call in turn, the same in both runs."""
    def give(mu):
        state["n"] += 1
        return values[(state["n"] * 7 + state["seed"]) % len(values)]
    return give


def seeded(setup):
    def run(w, rnd):
        setup(w, rnd)
        state["seed"] = rnd.randrange(1000)
    return run


ELEMENT = {"HECmd_GetHudElem": lambda mu: HUD}
SECONDS = {**ELEMENT, "Scr_GetFloat": number(0.0, -1.0, 0.0004, 0.25, 1.0, 59.9996, 60.0, 60.5, 1e9, float("nan"))}

CASES = [auto(name, setup=hud, seeds=160, fakes=ELEMENT) for name in
         ("HECmd_ClearAllTextAfterHudElem", "HECmd_SetGameTypeString", "HECmd_SetWaypoint", "HECmd_SetMaterial")]
CASES += [auto(name, setup=seeded(hud), seeds=160, fakes=SECONDS) for name in ("HECmd_FadeOverTime", "HECmd_MoveOverTime")]


def pulse(w, rnd):
    hud(w, rnd)
    for n in range(3):
        w.write(POOL + 0x6000 + 0x57F8 * n, struct.pack("<i", rnd.choice((0, 1, 30, 31, 32, 63, -1, -2, -33, 5))))


CASES.append(auto("HECmd_SetPulseFX", setup=seeded(pulse), seeds=240,
                  fakes={**ELEMENT, "Scr_GetInt": number(5, 0, 70000, -1, 12, 300, -40000)}))


def text_command():
    """The text goes into the caller's buffer: compared where it is handed on."""
    def message(mu):
        mu.mem_write(mu.reg_read(X.UC_X86_REG_R9), b"some text\0")
    return auto("HECmd_SetText", setup=hud, seeds=80, fakes={**ELEMENT, "Scr_ConstructMessageString": message},
                observe={"Scr_ConstructMessageString": "iisxi"})


def width_command():
    def setup(w, rnd):
        hud(w, rnd)
        state["seed"] = rnd.randrange(1000)
        state["result"] = rnd.choice((0, 1))
        for i in range(0x202):  # some of them empty, some longer than the 127 characters that fit
            w.write(CONFIGSTRINGS + 2 * (0x1E8 + i), struct.pack("<H", rnd.choice((0, 0x100, 0x110))))
        w.write(POOL + 24 * 0x100 + 4, b"MENU_TEXT\0")
        w.write(POOL + 24 * 0x110 + 4, b"long" * 40 + b"\0")
        w.write(HUD + 0x64, struct.pack("<h", rnd.choice((0, 1, 5, 0x1FF, -0x1E9, -0x7000, 0x7000))))
        w.write(POOL + 0x3800 + 8, struct.pack("<I", rnd.choice((8, 16, 24, 30))))

    return auto("HECmd_GetTextWidth", setup=setup, seeds=240, calls={"UI_GetFontHandleDefault": "q:f", "R_TextWidth": "i:isiq"}, fakes={
        **ELEMENT, "UI_GetFontHandleDefault": lambda mu: POOL + 0x3800,
        "SEH_LocalizeTextMessage": lambda mu: state["result"] and POOL + 24 * 0x100 + 4,
        "R_TextWidth": number(0, 1, 77, -5, 100, 3, 12345678, 0x7FFFFFFF)},
        # R_TextWidth doesn't read the client's number, and the original doesn't pass one
        observe={"SEH_LocalizeTextMessage": "ssi", "R_TextWidth": "xsiq"})


def enum_command():
    names = POOL + 0x4000
    field = POOL + 0x4100

    def setup(w, rnd):
        hud(w, rnd)
        for i, text in enumerate(("left", "center", "right", "fullscreen")):
            w.u64(names + 8 * i, w.cstr(text))
        w.u64(field, w.cstr("alignx"))
        size = rnd.choice((1, 1, 2, 4, 3))
        w.write(field + 0xC, struct.pack("<IIIII", 0x70, size, 0, rnd.choice((3, 7, 0xF)), rnd.choice((0, 2, 4, 33))))
        w.write(HUD + 0x70, struct.pack("<I", rnd.randrange(1 << 32)))
        state["match"] = rnd.randrange(6)

    def compare(mu):
        state["n"] += 1
        return 0 if state["n"] == state["match"] else 1

    def append(m, mu):  # strncat
        into, text = mu.reg_read(X.UC_X86_REG_RCX), m.read_cstr(mu.reg_read(X.UC_X86_REG_RDX))
        assert mu.reg_read(X.UC_X86_REG_R8) & 0xFFFFFFFF == 0x800
        mu.mem_write(into + len(m.read_cstr(into, 0x800)), text + b"\0")
        return into

    def write(mu):  # sprintf
        mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), b"not valid:\0")
        return 10

    case = auto("HudElem_SetEnumString", setup=setup, seeds=240,
                fakes={"I_stricmp": compare, "sprintf": write, "va": lambda mu: POOL + 24 * 0x100 + 4},
                observe={"I_stricmp": "ss", "sprintf": "xsss", "va": "ss", "Scr_SetErrorMessage": "is"},
                calls={"sprintf": "i:xsss"},
                imports={"api-ms-win-crt-string-l1-1-0.dll!strncat": (append, 3)})
    for i, made in enumerate(case["inputs"]):
        made["args"] = [("q", HUD), ("q", field), ("q", names), 4 if i % 8 else 0]
    return case


CASES += [text_command(), width_command(), enum_command()]


def configstring(start, count):
    """The first few of a kind of config string taken, or all; the name searched for is one of them or a new one."""
    def setup(w, rnd):
        strings(w, rnd)
        stack(w, rnd)
        w.write(UNDERSCORE, struct.pack("<H", 0x77))
        taken = rnd.choice((0, 1, 5, count - 2, count - 1))
        w.write(CONFIGSTRINGS + 2 * (start + 1),
                b"".join(struct.pack("<H", 0x100 + i if i < taken else 0x77) for i in range(count - 1)))
        w.write(LEVEL_INITIALIZING, struct.pack("<I", rnd.choice((0, 1))))
        for n, va in enumerate((LOC_WARNINGS, LOC_WARNINGS_AS_ERRORS)):
            dvar = POOL + 0x3400 + 0x40 * n
            w.u64(va, 0 if rnd.random() < 0.1 else dvar)
            w.write(dvar + 0x18, struct.pack("<I", 1 if (kind := rnd.random() < 0.8) else 7))
            if kind:
                w.write(dvar + 0x20, bytes([rnd.randrange(2)]))
            else:
                w.u64(dvar + 0x20, w.cstr(rnd.choice(("0", "1"))))
        state["w"], state["index"] = w, rnd.choice((0, 0, 3))
        state["string"] = rnd.choice((0x100, 0x104, 0x100 + count - 2, 0x99, 0, 0x77))
    return setup


def error(mu):
    """Com_Error doesn't return: both runs end there, and what the function would have returned isn't compared."""
    mu.reg_write(X.UC_X86_REG_RAX, 0)
    state["w"].m.end_call()


FIND = {"Com_Error": error,
        "SL_FindLowercaseString": lambda mu: state["string"], "SL_FindStringOfSize": lambda mu: state["string"]}
NAMES = ("", "Hud_Icon", "models/thing", "RUMBLE")


def find_configstring():
    def setup(w, rnd):
        configstring(state["start"], state["max"])(w, rnd)
    made = auto("G_FindConfigstringIndex", "siiis", setup=setup, seeds=240, fakes=FIND, strings=(None,) + NAMES)
    for i, one in enumerate(made["inputs"]):
        start, top = ((0x1E8, 0x200), (0x3F2, 0x30), (0x3F0, 1), (0x3F1, 0x30), (0x82A, 0x100))[i % 5]
        one["args"][1:4] = [start, top, i // 5 % 2]

        def place(w, run=one["setup"], start=start, top=top):
            state["start"], state["max"] = start, max(top, 3)
            run(w)
        one["setup"] = place
    return made


CASES += [
    find_configstring(),
    # its second look for an empty string (140307C18) can't find one: the first returned
    auto("G_LocalizedStringIndex", setup=configstring(0x1E8, 0x200), seeds=600,
         fakes={**FIND, "G_FindConfigstringIndex": lambda mu: state["index"]}, strings=NAMES),
    auto("G_MaterialIndex", setup=configstring(0x82A, 0x100), seeds=240, fakes=FIND, strings=NAMES),
    auto("G_ModelIndex", setup=configstring(0x436, 0x200), seeds=240, fakes=FIND, strings=NAMES,
         calls={"SV_XModelGet": "q:s"}),
    auto("G_RumbleIndex", setup=configstring(0x3F2, 0x30), seeds=240, fakes=FIND, strings=NAMES + (None,)),
]


def new_entity(w, rnd):
    strings(w, rnd)
    dvar = POOL + 0x3400
    w.u64(0x141DE14B0, 0 if rnd.random() < 0.1 else dvar)
    text = rnd.random() < 0.2
    w.write(dvar + 0x18, struct.pack("<I", 7 if text else 1))
    if text:
        w.u64(dvar + 0x20, w.cstr(rnd.choice(("0", "1"))))
    else:
        w.write(dvar + 0x20, bytes([rnd.randrange(2)]))


def init_entity():
    made = auto("G_InitGentity", setup=new_entity, seeds=80)
    for i, one in enumerate(made["inputs"]):
        one["args"] = [("q", 0x141DEB320 + 0x368 * (i * 37 % 1024))]
    return made


CASES.append(init_entity())
