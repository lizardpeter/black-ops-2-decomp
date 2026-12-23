"""Menus: items by name, the rest of the event scripts' commands and the menu console commands (ui_shared.cpp), and the
menus' variables (ui_localvars.cpp), Store build.

The menus are made up: some menus of items, every item with the data of any type, in a UiContext that is both the
argument and the exe's own. What the strings are parsed from is not: String_Parse gives words that fit the case.

The original's branches no input takes: a null string where one was made sure of before (Menu_ItemsMatchingGroup,
RemoveMenuFromBlurStack, UI_SetActiveMenu_f), a name's end at the end of what is before an asterisk
(Menu_ItemsMatchingGroup), and Script_ConditionalExecHandler's command that fills its buffer, which Command_Parse
doesn't give.
"""
import random
import struct

from unicorn import x86_const as X

from harness import OBJECTS, TLS_BLOCK
from test_fx_load_obj_store import atof, string
from test_ui_emblem_store import ARGTEXT, ARGV, CMDARGS, VALUES

BUILDS = ["t6mp_msstore"]
MENUS, ITEMS, TEXTS, FOCUS, DATA, LISTS, ANIMS, STATES = (OBJECTS + 0x10000 + 0x8000 * i for i in range(8))
WORDS_AT, DVARS, CONTEXT, PARSE, ENUMS, LINE, RECORDS = (OBJECTS + 0x60000 + 0x8000 * i for i in range(7))
VA_BUFFERS = OBJECTS + 0xA0000
UI_INFO, SHARED, CLIENT_UI, SPLIT, GAMETYPE_DVAR = 0x1421214C0, 0x142126570, 0x140E61790, 0x141EF91E0, 0x142155D00
CONFIG_OFFSETS, CONFIG_STRINGS, SERVER_ID, STRING_TABLE = 0x142D01494, 0x142D06C3C, 0x142CC0A28, 0x142275610
SESSION, GAME_MODES, SESSION_BACKUP, GAME_BACKUP = 0x143ED9A14, 0x143ED8224, 0x141EF8675, 0x141EF8674
ONCE_ITEM, ONCE_FOCUS, LAST_MENU, RECT, KEYS = 0x140D3AC58, 0x140D3AC59, 0x1444D7CF0, 0x1444D7718, 0x140E5D240
EDITING, EDIT_ITEM = 0x142155DE0, 0x142155DF0
WORDS = ("start", "Start", "quit", "opt_a", "opt_b", "opt_long", "BlurItem", "", "n" * 63, "n" * 64, "FadeIn", "FadeOut")
VALUE_WORDS = ("0", "1", "2", "3", "7", "-1", "12", "easy", "HARD", "normal", "", "0.5", "x")
TYPES = (1, 2, 3, 4, 4, 4, 5, 7, 8, 9, 10, 11, 11, 12, 13, 14, 15, 16, 17, 18, 20, 22, 30)
state = {}


def name_hash(text):
    h = 5381
    for c in text.lower().encode():
        h = (h * 33 + c) & 0xFFFFFFFF
    return h


def lower(m, mu):
    c = mu.reg_read(X.UC_X86_REG_RCX) & 0xFFFFFFFF
    mu.reg_write(X.UC_X86_REG_RAX, c + 32 if 65 <= c <= 90 else c)


def digit(m, mu):
    mu.reg_write(X.UC_X86_REG_RAX, int(48 <= mu.reg_read(X.UC_X86_REG_RCX) & 0xFFFFFFFF <= 57) * 4)


def strstr(m, mu):
    a = mu.reg_read(X.UC_X86_REG_RCX)
    i = string(mu, a).find(string(mu, mu.reg_read(X.UC_X86_REG_RDX)))
    mu.reg_write(X.UC_X86_REG_RAX, a + i if i >= 0 else 0)


def strcmp(m, mu):
    a, b = string(mu, mu.reg_read(X.UC_X86_REG_RCX), 0x800), string(mu, mu.reg_read(X.UC_X86_REG_RDX), 0x800)
    mu.reg_write(X.UC_X86_REG_RAX, ((a > b) - (a < b)) & 0xFFFFFFFF)


def strcpy(m, mu):
    m.program_write(mu.reg_read(X.UC_X86_REG_RCX), string(mu, mu.reg_read(X.UC_X86_REG_RDX), 0x800) + b"\0")
    mu.reg_write(X.UC_X86_REG_RAX, mu.reg_read(X.UC_X86_REG_RCX))


IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 0), "api-ms-win-crt-string-l1-1-0.dll!tolower": (lower, 0),
           "api-ms-win-crt-string-l1-1-0.dll!isdigit": (digit, 0), "vcruntime140.dll!strstr": (strstr, 0),
           "api-ms-win-crt-string-l1-1-0.dll!strcmp": (strcmp, 0), "api-ms-win-crt-string-l1-1-0.dll!strcpy": (strcpy, 0)}


def record(data):
    state["m"].program_write(RECORDS + 0x100 * state["n"], (data + b"\0" * 0x100)[:0x100])
    state["n"] += 1


def parse(mu):
    """String_Parse and Command_Parse: the next of the case's words."""
    rnd, i = state["calls"], state["word"]
    state["word"] += 1
    if rnd.random() < 0.06:
        return 0
    options = state["words"][min(i, len(state["words"]) - 1)]
    limit = mu.reg_read(X.UC_X86_REG_R8) & 0xFFFFFFFF if state["limited"] else 0x400
    text = rnd.choice(options).encode()[:max(limit, 1) - 1]
    state["m"].program_write(mu.reg_read(X.UC_X86_REG_RDX), text + b"\0")
    return 1


def command(mu):
    state["limited"] = False  # its length is compiled in
    out = parse(mu)
    state["limited"] = True
    return out


def token(mu):
    r = state["calls"].random()
    if r < 0.04:
        return 0
    state["m"].program_write(LINE, state["calls"].choice(("0.5", "1", "0", "-2.25", "word")).encode() + b"\0" if r > 0.08 else b"\0")
    return LINE


def find_dvar(mu):
    text = string(mu, mu.reg_read(X.UC_X86_REG_RCX))
    record(b"dvar " + text)
    return state["calls"].choice((0, *(DVARS + 0x100 * i for i in range(8))))


def value_to_string(mu):
    record(b"value " + bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 16)))
    return state["at"][state["calls"].choice(VALUE_WORDS) if state["calls"].random() < 0.6 else "1"]


def string_of_size(mu):
    record(b"string " + string(mu, mu.reg_read(X.UC_X86_REG_RCX)) + struct.pack("<II", *(mu.reg_read(r) & 0xFFFFFFFF for r in
           (X.UC_X86_REG_RDX, X.UC_X86_REG_R8))))
    return state["calls"].choice((0, 7, 8, 9))


chance = lambda p: lambda mu: int(state["calls"].random() < p)
FAKES = {"String_Parse": parse, "Command_Parse": command, "Com_GetParseThreadInfo": lambda mu: PARSE, "Com_ParseExt": token,
         "Dvar_FindMalleableVar": find_dvar, "Dvar_ValueToString": value_to_string, "SL_GetStringOfSize": string_of_size,
         "FreeString": lambda mu: None, "Com_Error": lambda mu: None, "Item_SetFocus": chance(0.4), "Item_IsVisible": chance(0.6),
         "Item_EnableShowViaDvar": chance(0.6), "Menu_HandleMouseMove": chance(0.25), "Item_AnimateToState": lambda mu: None,
         "Item_SetColor": lambda mu: record(bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_R9), 16))),
         "Item_ListBox_Viewmax": lambda mu: state["calls"].choice((0, 1, 5, 9)),
         "UI_FeederCount": lambda mu: state["calls"].choice((0, 1, 5, 12)), "Item_ListBox_SetCursorPos": lambda mu: None,
         "UI_FeederSelection": lambda mu: None, "Menus_Open": lambda mu: None, "Menus_Close": lambda mu: None,
         "Com_GametypeSettings_SetGametype": lambda mu: None, "Com_SessionMode_ResetModes": lambda mu: None,
         "sub_1404071C0": lambda mu: None, "Cbuf_AddText": lambda mu: None, "Script_AddTextWrapper": lambda mu: None}
OBSERVE = {"String_Parse": "qxi", "Command_Parse": "qx", "Com_ParseExt": "qi", "Dvar_ValueToString": "qx", "FreeString": "q",
           "Com_Error": "is", "Item_SetFocus": "iqqff", "Item_IsVisible": "iiq", "Item_EnableShowViaDvar": "qi",
           "Menu_HandleMouseMove": "iqq", "Item_AnimateToState": "iqqqib", "Item_SetColor": "iqsx",
           # neither reads its context index, which one caller or another leaves unset
           "Item_ListBox_Viewmax": "ixq", "UI_FeederSelection": "ixfi", "UI_FeederCount": "ixfq",
           "Item_ListBox_SetCursorPos": "iiqiii", "Menus_Open": "iqq", "Menus_Close": "iqq",
           "Com_GametypeSettings_SetGametype": "sbb", "Com_SessionMode_ResetModes": "", "sub_1404071C0": "ii",
           "Cbuf_AddText": "is", "Script_AddTextWrapper": "iiqs"}


def item(w, rnd, i, menu):
    at, text, focus, data, anim = ITEMS + 0x180 * i, TEXTS + 0x100 * i, FOCUS + 0x40 * i, DATA + 0x2C0 * i, ANIMS + 0x40 * i
    word = lambda none: 0 if rnd.random() < none else state["at"][rnd.choice(WORDS)]
    kind = rnd.choice(state["kinds"])
    w.write(at, rnd.randbytes(0x158))
    w.u64(at, word(0.15))
    w.write(at + 8, struct.pack("<8f", *(rnd.uniform(-50, 700) for _ in range(8))))
    w.u64(at + 0x38, word(0.4))
    w.u32(at + 0x58, rnd.choice((0, 0x100000, 0x1000000)))
    w.u32(at + 0x5C, rnd.choice((0, 2, 4, 6, 6, 0xFFFFFFFF)))
    w.write(at + 0xB0, struct.pack("<II", rnd.choice(TYPES), kind))
    for offset, none in ((0xC0, 0.2), (0xD0, 0.05), (0xD8, 0.2)):
        w.u64(at + offset, word(none))
    w.u32(at + 0xE0, rnd.choice((0, 0x10, 0x10, 0x10, 3)))
    w.u64(at + 0xE8, text if rnd.random() < 0.9 or state["typed"] else 0)
    w.u64(at + 0xF0, menu if rnd.random() < 0.9 else MENUS + 0x200 * rnd.randrange(5))
    w.u64(at + 0x150, anim if rnd.random() < 0.9 else 0)
    w.write(text, struct.pack("<4fII", *(rnd.choice((0.0, rnd.uniform(-9, 99))) for _ in range(4)), 1, 2))
    w.u64(text + 0x90, focus)
    w.u64(focus + 0x28, data if rnd.random() < 0.95 or kind != 4 else 0)
    w.write(data, struct.pack("<iiiii", rnd.randrange(9), rnd.choice((-1, 0, 1, 4, 5, 11, 12)), rnd.randrange(9), 1, 2) + rnd.randbytes(0x40))
    w.f32(data + 0x20, rnd.choice((2.0, 7.0, 30.0)))
    w.u32(data + 0x224, rnd.randrange(2))
    if kind == 11:
        w.u64(data, word(0.05))
    n = rnd.randrange(4)
    w.u32(anim, n)
    w.u64(anim + 8, anim + 0x10)
    for k in range(n):
        w.u64(anim + 0x10 + 8 * k, STATES + 0x80 * (3 * i + k))
        w.u64(STATES + 0x80 * (3 * i + k), word(0.1))


def context(w, rnd, menus):
    out = bytearray(rnd.randbytes(0x4130))
    put = lambda offset, fmt, *values: struct.pack_into("<" + fmt, out, offset, *values)
    put(0, "i", 0)
    put(0x10, "ff", 11.5, 22.25)
    for i in range(8):
        text = rnd.choice(WORDS[:9]).encode()
        put(0x30 + 0x40 * i, "64s", text)
    put(0x230, "i", rnd.choice((-1, 0, 1, 3, 6, 7)))
    named = sorted((name_hash(n), m) for n, m in menus)
    if rnd.random() < 0.1:
        named = []
    for i, (h, m) in enumerate(named):
        put(0x238 + 16 * i, "IIQ", h, 0, m)
    put(0x27B8, "i", len(named))
    n = rnd.choice((0, 1, 3, 5))
    for i in range(n):
        put(0x27C0 + 16 * i, "QQ", rnd.choice(menus)[1], 0)
    put(0x28C0, "i", n)
    put(0x28C4, "B", rnd.randrange(2))
    full = state["full"] and rnd.random() < 0.1
    for i in range(256):
        put(0x28C8 + 24 * i, "iiQQ", rnd.choice((0, 1, 2, 2)), 0,
            state["at"][rnd.choice(WORDS)] if full or rnd.random() < (0.9 if state["full"] else 0.5) else 0, STRINGS_FREED + i)
    put(0x40C8, "Q", rnd.choice((0, menus[0][1], menus[1][1])))
    for i in range(4):
        h, m = rnd.choice(named) if named and rnd.random() < 0.7 else (77 + i, 0)
        put(0x40E8 + 16 * i, "IIQ", h, 0, m)
    count = rnd.randrange(5)
    put(0x4128, "BB", rnd.randrange(4), count)
    w.write(CONTEXT, out)
    w.write(UI_INFO, out)


STRINGS_FREED = 0x5550000


def setup(w, seed, function, words, argv, typed, full, kinds):
    rnd = random.Random(f"{function} {seed}")
    state.update(m=w.m, n=0, calls=random.Random(f"{function} {seed} calls"), word=0, words=words, limited=True, typed=typed, full=full, kinds=kinds,
                 at={})
    texts = dict.fromkeys(WORDS + VALUE_WORDS + ("dm", "tdm", "sd") + STARS)
    for i, text in enumerate(texts):
        state["at"][text] = WORDS_AT + 0x100 * i
        w.write(WORDS_AT + 0x100 * i, text.encode() + b"\0")
    menus, k = [], 0
    for i in range(5):
        at = MENUS + 0x200 * i
        name = ("start", "quit", "opt_a", "BlurItem", "n" * 64)[i]
        w.write(at, rnd.randbytes(0x1C8))
        w.u64(at, state["at"][name] if rnd.random() < 0.9 else rnd.choice((0, state["at"][""])))
        w.u32(at + 0x58, rnd.choice((0, 0x1000000)))
        w.u32(at + 0x5C, rnd.choice((0, 2, 4, 6, 6)))
        w.u32(at + 0xB8, rnd.randrange(2))
        n = rnd.choice((0, 1, 4, 6))
        w.u32(at + 0xC0, n)
        w.u32(at + 0xC8, rnd.randrange(max(n, 1)))
        w.u64(at + 0x1C0, LISTS + 0x100 * i)
        w.u64(LISTS + 0x100 * i, ITEMS)
        for j in range(n):
            w.u64(LISTS + 0x100 * i + 8 * j, ITEMS + 0x180 * k)
            item(w, rnd, k, at)
            k += 1
        menus.append((name, at))
    if not k:
        item(w, rnd, 0, MENUS)
    context(w, rnd, menus)
    for i in range(8):
        at = DVARS + 0x100 * i
        w.write(at, rnd.randbytes(0x60))
        n = rnd.choice((0, 1, 3, 4))
        kind = 7 if i < 5 else 8 if i < 7 else 5
        w.u32(at + 0x18, kind)
        w.u64(at + 0x20, rnd.randrange(max(n, 1)) if kind == 7 else rnd.choice((0, *(state["at"][t] for t in ("dm", "tdm", "sd", "1", "")))))
        w.u32(at + 0x50, n)
        w.u64(at + 0x58, ENUMS + 0x40 * i)
        for j in range(4):
            w.u64(ENUMS + 0x40 * i + 8 * j, state["at"][rnd.choice(("easy", "HARD", "normal", "dm", "tdm", "sd", "3"))])
    w.u64(GAMETYPE_DVAR, rnd.choice((0, *(DVARS + 0x100 * i for i in range(7)))))
    n = rnd.choice((0, 1, 3))
    w.u32(SHARED + 0x3184, n)
    for i in range(4):
        w.write(SHARED + 0x3188 + 0x70 * i, struct.pack("<12s", rnd.choice((b"dm", b"tdm", b"sd", b""))))
    w.u64(SHARED + 0x2F738, rnd.getrandbits(64))
    w.write(CLIENT_UI, struct.pack("<III", rnd.getrandbits(4), rnd.getrandbits(32), rnd.choice((10, 9, 9, 0))))
    split = 0 if rnd.random() < 0.8 else 1
    w.write(SPLIT, struct.pack("<III", 0, split, rnd.randrange(3)))
    w.write(SPLIT + 0xC, struct.pack("<I", 0))
    for i in range(32):
        text = rnd.choice(("start", "QUIT", "opt_a", "blurItem", *WORDS)) if rnd.random() < 0.3 else ""
        w.u32(CONFIG_OFFSETS + 4 * (0x80A + i), 0x80 * (i + 1))
        w.write(CONFIG_STRINGS + 0x80 * (i + 1), text.encode() + b"\0")
    w.u32(SERVER_ID, 4321)
    w.u64(STRING_TABLE, OBJECTS + 0x1000)
    for address in (SESSION, GAME_MODES):
        w.u32(address, rnd.getrandbits(32))
    for address in (SESSION_BACKUP, GAME_BACKUP):
        w.u8(address, rnd.random() < 0.2)
    for address in (ONCE_ITEM, ONCE_FOCUS):
        w.u8(address, rnd.randrange(2))
    w.write(LAST_MENU, rnd.choice((b"none", b"other", b"start")) + b"\0")
    w.write(RECT, rnd.randbytes(24))
    w.u32(KEYS + 0x11C, 0)
    w.u32(EDITING, 0)
    w.u64(EDIT_ITEM, 5)
    w.write(PARSE, bytes(0x4818))
    w.u64(LINE - 0x40, LINE)
    w.write(LINE + 0x100, b"1.5")
    w.u64(PARSE + 0x430, LINE + 0x100)  # a token given back
    w.write(PARSE, b"0.75")
    w.write(PARSE + 0x408, bytes([rnd.random() < 0.2, rnd.randrange(2)]))
    # the command line
    line = [b"command"] + [rnd.choice(options).encode() for options in argv]
    w.write(TLS_BLOCK + 0xB0, struct.pack("<Q", VALUES))
    w.write(VALUES, struct.pack("<QQQQQ", *(VA_BUFFERS,) * 4, CMDARGS))
    nesting = rnd.randrange(3)
    w.u32(CMDARGS, nesting)
    w.u64(CMDARGS + 0x48 + 8 * nesting, ITEMS if rnd.random() < 0.9 else 0)
    w.u32(CMDARGS + 0xA8 + 4 * nesting, rnd.choice((len(line),) * 6 + tuple(range(len(line) + 2))))
    w.u64(CMDARGS + 0xC8 + 8 * nesting, ARGV)
    for i, word in enumerate(line + [b"1"]):
        w.write(ARGTEXT + 0x100 * i, word + b"\0")
        w.u64(ARGV + 8 * i, ARGTEXT + 0x100 * i)


def case(function, args, ret="void", words=(WORDS,), argv=(), seeds=200, typed=False, full=False, kinds=TYPES):
    def make(seed):
        return {"args": args(random.Random(f"{function} {seed} args")),
                "setup": lambda w: setup(w, seed, function, words, argv, typed, full, kinds)}
    return {"name": function, "ret": ret, "builds": BUILDS, "imports": IMPORTS, "fakes": FAKES, "observe": OBSERVE,
            "inputs": [make(s) for s in range(seeds)]}


ADD_TEXT = 0x14041D1E0  # Script_AddTextWrapper
STARS = ("*", "opt_*", "st*", "o*x", "none", "Menu_X")
NAMES = WORDS + STARS
menu = lambda rnd: ("q", MENUS + 0x200 * rnd.randrange(5))
menu_or_none = lambda rnd: ("q", 0) if rnd.random() < 0.06 else menu(rnd)
item_at = lambda rnd: ("q", ITEMS + 0x180 * rnd.choice((0, 0, 1, 2, 3)))
text = lambda rnd: rnd.choice(NAMES).encode() + b"\0"
text_or_none = lambda rnd: 0 if rnd.random() < 0.06 else text(rnd)
DC, ARGS = ("q", CONTEXT), ("q", LINE - 0x40)
script = lambda rnd: [0, DC, item_at(rnd), ARGS]
no_args = lambda rnd: []
NUMBER = ("0", "1", "2", "7", "8", "9", "63", "64", "65", "-1", "abc", "30")

CASES = [
    case("Menu_ItemsMatchingGroup", lambda rnd: [menu(rnd), text(rnd)], "int", seeds=400),
    case("Menu_FindItemByName", lambda rnd: [menu_or_none(rnd), text_or_none(rnd)], "uint64", seeds=300),
    case("Menu_FindFirstFocusableItemByName", lambda rnd: [0, DC, menu_or_none(rnd), text_or_none(rnd)], "uint64", seeds=500),
    case("Item_FindStateByName", lambda rnd: [("q", 0) if rnd.random() < 0.05 else item_at(rnd), text_or_none(rnd)], "uint64", seeds=300),
    case("UI_AnimateItemInternal", lambda rnd: [0, DC, menu_or_none(rnd), text(rnd), text(rnd), rnd.randrange(500), rnd.randrange(2)], seeds=300),
    case("Menus_FindIndexByHash", lambda rnd: [DC, rnd.choice([name_hash(n) for n in ("start", "quit", "opt_a", "BlurItem", "n" * 64, "x", "zz")])],
         "int", seeds=200),
    case("Menus_FindByName", lambda rnd: [DC, text_or_none(rnd)], "uint64", seeds=300),
    case("Menus_OpenByName", lambda rnd: [0, DC, rnd.choice((b"none\0", b"other\0", b"otherwise\0", text(rnd), text(rnd)))], "int", seeds=300),
    case("RemoveMenuFromBlurStack", lambda rnd: [0, DC, text_or_none(rnd)], "bool", seeds=400),
    case("Menu_FocusFirstSelectableItem", lambda rnd: [0, DC, menu(rnd)], "uint64", seeds=300),
    case("Display_MouseMove", lambda rnd: [0, DC], "int", seeds=400),
    case("Item_CorrectedTextRect", lambda rnd: [0, item_at(rnd)], "uint64", seeds=400, typed=True),
    case("Item_DvarEnum_EnumIndex", lambda rnd: [item_at(rnd)], "int", seeds=600, typed=True, kinds=(11,) * 12 + (4,)),
    case("Item_TextField_BeginEdit", lambda rnd: [0, 0, item_at(rnd)], seeds=400, typed=True, kinds=(5, 7, 8, 9, 12, 13, 14, 16, 30, 4)),
    case("Script_ExecIfStringsEqual", lambda rnd: [text(rnd), text(rnd)], "bool"),
    case("Script_ExecIfIntsEqual", lambda rnd: [rnd.choice(NUMBER[:4]).encode() + b"\0", rnd.choice(NUMBER[:4]).encode() + b"\0"], "bool"),
    case("Script_ExecIfFloatsEqual", lambda rnd: [rnd.choice((b"0.5\0", b"0.500005\0", b"0.50001\0", b"0.50002\0", b"x\0")) for _ in "ab"], "bool"),
    case("Script_SetItemColor", script, words=(NAMES, ("forecolor", "backcolor")), seeds=400),
    case("Script_ActivateBlur", script, seeds=400),
    case("Script_SetFocus", script, seeds=400),
    case("Script_SetFocusByDvar", script, seeds=800),
    case("Script_ChangeState", lambda rnd: [0, DC, ("q", 0) if rnd.random() < 0.05 else item_at(rnd), ARGS], words=(WORDS, NUMBER), seeds=300),
    # each compares with the exe's Script_ExecIfStringsEqual
    case("Script_ConditionalExecHandler", lambda rnd: [*script(rnd), ("q", 0x14041D5A0), ("q", ADD_TEXT)],
         words=(("ui_a", "ui_b", ""), ("1", "0"), ("play", "", "c" * 1022)), seeds=600),
    case("Script_ConditionalResponseHandler", lambda rnd: [*script(rnd), ("q", 0x14041D5A0)],
         words=(("ui_a", "ui_b", ""), ("1", "0"), ("play", "")), seeds=600),
    case("Script_FeederBottom", script, seeds=400, typed=True),
    case("Script_SessionMode_ResetModes", script, seeds=20), case("Script_GameMode_ResetModes", script, seeds=40),
    case("Script_GameMode_SetMode", script, words=(NUMBER,), seeds=200),
    case("Script_SetUIVisibilityBit", script, words=(NUMBER,), seeds=300),
]
CASES += [case("Script_SessionMode_Set" + n, script, words=(NUMBER,), seeds=80) for n in ("OnlineGame", "SystemLink", "Private")]
CASES += [case("Script_SetLocalVar" + n, script, words=(WORDS, VALUE_WORDS), seeds=200) for n in ("Bool", "Int", "Float", "String")]
CASES += [case("Script_ParseLocalVar", lambda rnd: [DC, ARGS], "uint64"),
          case("UILocalVar_FindLocation", lambda rnd: [("q", CONTEXT + 0x28C8), text(rnd), b"\xee" * 4], "bool", seeds=300, full=True),
          case("UILocalVar_FindOrCreate", lambda rnd: [("q", CONTEXT + 0x28C8), text(rnd)], "uint64", seeds=200, full=True),
          case("UILocalVar_SetString", lambda rnd: [("q", CONTEXT + 0x28C8 + 24 * rnd.randrange(9)), text(rnd)])]
CASES += [case("UI_SetLocalVar" + n + "_f", no_args, argv=(WORDS, VALUE_WORDS)) for n in ("Bool", "Int", "Float", "String")]
CASES += [case("UI_" + n + "_f", no_args, argv=(WORDS,), seeds=300) for n in ("ShowMenu", "HideMenu", "CloseMenuImmediate", "FocusItem")]
CASES += [case("UI_RefreshFeederSelection_f", no_args, argv=(WORDS,), seeds=900, typed=True),
          case("UI_ValidatePrivateMatchGametype_f", no_args, seeds=300),
          case("UI_SetActiveMenu_f", no_args, argv=(("theater", "Theater", "private", "PRIVATE", "privat", "privates", ""),), seeds=150)]
