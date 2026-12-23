"""Menus: how the scripts of events and keys run, the strings and commands they are read from, and the commands that
show, hide, open and close (ui_shared.cpp), Store build. The made-up menus are test_ui_shared_store.py's.

The original's branches no input takes: Script_ExecCommand's command that fills its buffer, which Command_Parse doesn't
give, and the missing third argument of the slide direction commands, whose number was tested before.
"""
import random
import struct

from unicorn import x86_const as X

import test_ui_shared_store as ui
from harness import OBJECTS
from test_fx_load_obj_store import string
from test_ui_shared_store import ADD_TEXT, ARGS, CONTEXT, DC, FAKES, LINE, NUMBER, OBSERVE, WORDS, item_at, menu, no_args, script

HANDLERS, SCRIPTS, CONDITIONS, TEXT = (OBJECTS + 0xB0000 + 0x4000 * i for i in range(4))
LOC_WARNINGS, LOC_ERRORS, LAST_MENU = 0x142121160, 0x142121158, 0x1444D7870
state = ui.state


def handlers(w, rnd):
    """Scripts for keys: runs of handlers, for the menus and for the items by either way to their focus data."""
    for i in range(12):
        w.write(HANDLERS + 0x18 * i, struct.pack("<IIQQ", rnd.randrange(4), 0, SCRIPTS + 0x40 * i,
                                                HANDLERS + 0x18 * (i + 1) if i % 4 != 3 else 0))
    start = lambda none: 0 if rnd.random() < none else HANDLERS + 0x18 * rnd.randrange(12)
    for i in range(5):
        w.u64(ui.MENUS + 0x200 * i + 0x128, start(0.6))
    for i in range(30):
        w.u64(ui.FOCUS + 0x40 * i + 0x20, start(0.3))
        w.u64(ui.TEXTS + 0x100 * i + 0x20, start(0.3))
        if rnd.random() < 0.05:
            w.u64(ui.TEXTS + 0x100 * i + 0x90, 0)


def scripts(w, rnd):
    n = rnd.choice((1, 3, 5, 9)) if rnd.random() < 0.95 else 70
    ids = rnd.choice((1, 2, 3)) if n < 70 else 9
    for i in range(n):
        at, k = SCRIPTS + 0x40 * i, rnd.choice((0, 0, 0, 1, 1, 2))
        w.write(at, struct.pack("<QIIQQiiQiiQ", CONDITIONS + 0x40 * i if k else 0, rnd.choice((0, 1, 1, 1)), rnd.getrandbits(32),
                                rnd.getrandbits(48), 0x77, rnd.choice((0, 1, 2, 3)), rnd.randrange(2), 0x9000 + i,
                                rnd.randrange(ids), rnd.randrange(ids), SCRIPTS + 0x40 * (i + 1) if i < n - 1 else 0))
        for j in range(k):
            w.write(CONDITIONS + 0x40 * i + 0x18 * j, struct.pack("<IiiiQ", rnd.randrange(2), rnd.randrange(ids), rnd.randrange(ids),
                                                                0, CONDITIONS + 0x40 * i + 0x18 * (j + 1) if j < k - 1 else 0))


def evaluate(mu):
    rnd = state["calls"]
    kind, value = rnd.choice(((0, struct.pack("<iI", rnd.randrange(2), 9)), (1, struct.pack("<fI", rnd.choice((0.0, 0.5, 1.0, -2.0)), 9)),
                              (2, struct.pack("<Q", state["at"][rnd.choice(("0", "1", "x", "7"))]))))
    state["m"].program_write(mu.reg_read(X.UC_X86_REG_R9), struct.pack("<II", kind, 5) + value)
    return int(rnd.random() < 0.85)


def key_script(mu):
    """The item it is given has only its parent set."""
    ui.record(bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_R8) + 0xF0, 8)))


def parse_token(mu):
    rnd = state["calls"]
    if rnd.random() < 0.06:
        state["m"].program_write(LINE - 0x40, bytes(8))
    text = rnd.choice(("word", "", "@MENU_OK", "@MENU_OK", "@MENU_OK", "@a", "@", "@^1", "@^", "n" * 90, "@" + "m" * 90))
    state["m"].program_write(LINE + 0x200, text.encode() + b"\0")
    return LINE + 0x200


def translated(mu):
    return state["at"][state["calls"].choice(("start", "", "n" * 64))] if state["calls"].random() < 0.5 else 0


def localized(w, rnd):
    dvars = [(1, 0), (1, 1), (1, 1), (8, state["at"]["0"]), (8, state["at"]["1"]), None]
    for i, address in enumerate((LOC_WARNINGS, LOC_ERRORS)):
        at, made = TEXT + 0x2000 + 0x100 * i, rnd.choice(dvars)
        w.u64(address, at if made else 0)
        if made:
            w.u32(at + 0x18, made[0])
            w.u64(at + 0x20, made[1])
    w.write(LINE + 0x100, rnd.choice((b"@given", b"given")) + b"\0")


def command_text(w, rnd):
    kind = rnd.random()
    if kind < 0.1:
        text = "x" * rnd.choice((1021, 1022, 1023, 1024)) + rnd.choice((";", "", " "))
    elif kind < 0.45:
        text = rnd.choice(("", " ", "\t ", "a")) + '"' + rnd.choice(("", "open x", 'a \\" b', "a;b")) + '"' + rnd.choice(("", " ", ";", "\t;", " b", ' ""'))
    else:
        text = "".join(rnd.choice(("open", " ", "\t", '"', '"', '\\"', ";", "x y", "")) for _ in range(rnd.randrange(9)))
    w.write(TEXT, rnd.choice((b"\\", b" ")) + text.encode() + b"\0")
    w.u64(LINE - 0x40, TEXT + 1)


def last_menu(w, rnd):
    w.write(LAST_MENU, rnd.choice((b"none", b"other", b"start")) + b"\0")


def case(function, args, ret="void", more=None, fakes=None, observe=None, drop=(), **options):
    out = ui.case(function, args, ret, **options)
    for i, inp in enumerate(out["inputs"]):
        def setup(w, base=inp["setup"], i=i):
            base(w)
            if more:
                more(w, random.Random(f"{function} {i} more"))
        inp["setup"] = setup
    out["fakes"] = {k: v for k, v in {**FAKES, **(fakes or {})}.items() if k not in drop}
    out["observe"] = {**OBSERVE, "Cbuf_ExecuteBufferUI": "iiqs", **(observe or {})}
    return out


NOTHING = lambda mu: None
FOCUSED = (3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 16, 19, 20, 21, 21, 21, 22, 30, 1, 2, 31)
CASES = [
    case("String_Parse", lambda rnd: [ARGS, b"\xee" * 0x80, rnd.choice((0x80, 0x80, 64, 5, 1))], "int", localized, seeds=600, drop=("String_Parse",),
         fakes={"Com_ParseExt": parse_token, "SE_GetString_FastFile": translated}, observe={"SE_GetString_FastFile": "s", "Com_Error": "iss"}),
    case("Command_Parse", lambda rnd: [ARGS, b"\xee" * 0x420, 1023], "int", command_text, seeds=900, drop=("Command_Parse",)),
    case("Item_RunSingleEventScript", lambda rnd: [0, DC, item_at(rnd), ("q", SCRIPTS if rnd.random() < 0.97 else 0)], "void", scripts, seeds=900,
         fakes={"EvaluateExpression": evaluate, "Item_RunScript": NOTHING}, observe={"EvaluateExpression": "iqqx", "Item_RunScript": "iqqq"}),
    case("Menu_CheckOnKey", lambda rnd: [0, DC, menu(rnd), rnd.randrange(5)], "int", handlers, seeds=900, kinds=FOCUSED,
         fakes={"Item_RunSingleEventScript": key_script}, observe={"Item_RunSingleEventScript": "iqxq"}),
    case("Menus_OpenImmediateByName", lambda rnd: [0, DC, rnd.choice((b"none\0", b"other\0", b"otherwise\0", b"start\0", b"quit\0"))], "int",
         last_menu, seeds=200),
    case("Script_SetColor", script, words=(("backcolor", "foreColor", "BORDERCOLOR", "color", ""),), seeds=300),
    case("Script_DeactivateBlur", script, seeds=300),
    case("Script_ExecCommand", lambda rnd: [0, rnd.randrange(4), item_at(rnd), ARGS, ("q", ADD_TEXT)], words=(("play", "", "c" * 1022),), seeds=60),
    case("Script_Exec", script, words=(("play", "quit now", ""),), seeds=60),
    case("Script_ExecNow", script, words=(("play", "quit now", ""),), seeds=60, fakes={"Cbuf_ExecuteBufferUI": NOTHING}),
]
CASES += [case("UI_" + n + "_f", no_args, more=last_menu, argv=(WORDS,), seeds=300) for n in ("ShowItem", "HideItem", "OpenMenu", "OpenMenuImmediate", "CloseMenu")]
CASES += [case(f"UI_ChangeMenu{n}SlideDirection_f", no_args, argv=(WORDS[:4], ("0", "1", "2", "3", "4", "-1", "x")), seeds=300) for n in ("Open", "Close")]
