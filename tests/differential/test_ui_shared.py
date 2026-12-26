"""Menus: the .menu parser's keyword handlers (ui_shared_obj.cpp) and the event scripts' commands (ui_shared.cpp), Store
build.

A parser reads a made-up run of tokens: numbers, a minus sign or a parenthesis in front, words, and the end of the file.
The token and the strings a parser or a script command keeps on its stack are compared by contents.
"""
import random
import struct

from auto import POOL, auto
from harness import OBJECTS
from unicorn import x86_const as X
from store_globals import at

WORDS = ("", "self", "Background_MP", "0", "1", "3", "-7", "64", "65", "onOpen", "x" * 70)
# itemDef_s::dataType and type
TYPES = tuple(range(24)) + (30, 31)
CONTEXT = POOL + 0x10000  # the scripts' UiContext
state = {}


def returns(fn):
    """An import's model that leaves fn's result in RAX"""
    return lambda m, mu: mu.reg_write(X.UC_X86_REG_RAX, fn(m, mu) & 0xFFFFFFFFFFFFFFFF)


def string(mu, address):
    out = bytearray()
    while address and (c := bytes(mu.mem_read(address, 1))) != b"\0" and len(out) < 0x200:
        out += c
        address += 1
    return bytes(out)


def record(data):
    """Something a call was given that its arguments don't show: in made-up memory, which is compared."""
    state["w"].m.program_write(POOL + 0x18000 + 0x100 * state["n"], (data + b"\0" * 0x100)[:0x100])
    state["n"] += 1


def setup(w, rnd):
    state.update(w=w, n=0, tokens=random.Random(rnd.random()))
    for address in range(POOL, POOL + 0x10000, 0x400):  # the items: type and dataType
        types = [rnd.choice((4, 4, 4, 5, 7, 13, 14, 10, 21, 22, 6, 18, 30))] * 2 if rnd.random() < 0.7 else rnd.choices(TYPES, k=2)
        w.write(address + 0xB0, struct.pack("<II", *types))
    w.write(CONTEXT, struct.pack("<I", rnd.choice((0, 0, 1))))
    w.write(at(0x140E61798), struct.pack("<I", rnd.choice((10, 10, 0))))


def read_token(mu):
    rnd = state["tokens"]
    if rnd.random() < 0.08:
        return 0
    word = rnd.choice(("(", "-", "12", "12", "12", "12", "12", "12", "Word", "", "[Z", "@", "\xe9".encode("cp1252"), "y" * 80))
    word = word if isinstance(word, bytes) else word.encode()
    n = rnd.choice((0, 1, 2, 3, 4, 7, 15, 16, 255, 256, -1, 1 << 20))
    token = struct.pack("<Iiif", 3 if rnd.random() < 0.85 else rnd.choice((1, 2, 4, 5)), 0, n, rnd.choice((0.0, 0.5, -3.25, 640.0)))
    state["w"].m.program_write(mu.reg_read(X.UC_X86_REG_RDX), token + word + b"\0")
    return 1


def expression(kind):
    def run(mu):
        rnd = state["tokens"]
        if rnd.random() < 0.2:
            return 0
        state["w"].m.program_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack(kind, rnd.choice((0, 1, 3, 5, 300, -2))))
        return 1
    return run


def error(mu):
    text = string(mu, mu.reg_read(X.UC_X86_REG_RDX))
    value = mu.reg_read(X.UC_X86_REG_R8)
    record(text + b"|" + (string(mu, value) if b"%s" in text else struct.pack("<Q", value) if b"%g" in text
                          else struct.pack("<I", value & 0xFFFFFFFF) if b"%" in text else b""))


def alloc_string(mu):
    text = string(mu, mu.reg_read(X.UC_X86_REG_RCX))
    record(b"string " + text)
    out = POOL + 0x14000 + 0x100 * state["n"]
    if state["tokens"].random() < 0.05 and state.get("null"):
        return 0
    state["w"].m.program_write(out, text + b"\0")
    return out


def register_material(mu):
    record(b"material " + string(mu, mu.reg_read(X.UC_X86_REG_RCX)))
    return POOL + 0x80


def parse_string(mu):
    rnd = state["tokens"]
    if rnd.random() < 0.1:
        return 0
    state["w"].m.program_write(mu.reg_read(X.UC_X86_REG_RDX), rnd.choice(WORDS).encode() + b"\0")
    return 1


def named(register, result):
    """A callee given a string from the caller's stack."""
    def run(mu):
        record(string(mu, mu.reg_read(register)))
        return result(mu)
    return run


pool_or_null = lambda mu: 0 if state["tokens"].random() < 0.25 else POOL + 0x400 * state["tokens"].randrange(8)
FAKES = {"PC_ReadTokenHandle": read_token, "PC_SourceError": error, "String_Alloc": alloc_string,
         "PC_Float_Expression_Parse": expression("<f"), "PC_Int_Expression_Parse": expression("<i"),
         "Material_RegisterHandle": register_material, "String_Parse": parse_string,
         "Menus_FindByName": named(X.UC_X86_REG_RDX, pool_or_null),
         "Menu_ItemsMatchingGroup": named(X.UC_X86_REG_RDX, lambda mu: state["tokens"].randrange(4)),
         "Menu_GetMatchingItemByNumber": named(X.UC_X86_REG_R8, pool_or_null),
         "Menus_OpenByName": named(X.UC_X86_REG_R8, lambda mu: 1)}
OBSERVE = {"PC_ReadTokenHandle": "ix", "PC_SourceError": "ixx", "String_Alloc": "x", "PC_Float_Expression_Parse": "ix",
           "PC_Int_Expression_Parse": "ix", "Material_RegisterHandle": "xibi", "String_Parse": "qxi",
           "Menus_FindByName": "qx", "Menu_ItemsMatchingGroup": "qx", "Menu_GetMatchingItemByNumber": "qix",
           "Menus_OpenByName": "iqx"}
UNREAD = {"UI_FeederSelection": "ixfi"}  # the Store's doesn't read its context index, and one caller leaves it unset

PARSERS = """
MenuParse_name MenuParse_fullscreen MenuParse_rect MenuParse_style MenuParse_onFocus MenuParse_leaveFocus
MenuParse_onOpen MenuParse_onClose MenuParse_onESC MenuParse_border MenuParse_borderSize MenuParse_backcolor
MenuParse_forecolor MenuParse_bordercolor MenuParse_focuscolor MenuParse_disablecolor MenuParse_outlinecolor
MenuParse_background MenuParse_ownerdraw MenuParse_ownerdrawFlag MenuParse_popup MenuParse_outOfBoundsClick
MenuParse_soundLoop MenuParse_fadeClamp MenuParse_fadeAmount MenuParse_fadeInAmount MenuParse_fadeCycle
MenuParse_execKey MenuParse_execKeyInt MenuParse_blurWorld MenuParse_legacySplitScreenScale
MenuParse_hiddenDuringScope MenuParse_hiddenDuringFlashbang MenuParse_hiddenDuringUI MenuParse_allowedBinding
MenuParse_allowSignIn MenuParse_ui3dWindowId MenuParse_priority MenuParse_openSlideSpeed MenuParse_closeSlideSpeed
MenuParse_openSlideDirection MenuParse_closeSlideDirection MenuParse_openFadingTime MenuParse_closeFadingTime
MenuParse_control MenuParse_frame ItemParse_name ItemParse_text ItemParse_textsavegame
ItemParse_textcinematicsubtitle ItemParse_group ItemParse_rect ItemParse_origin ItemParse_decoration
ItemParse_notselectable ItemParse_noScrollBars ItemParse_noBlinkingHighlight ItemParse_usePaging
ItemParse_autowrapped ItemParse_horizontalscroll ItemParse_type ItemParse_elementwidth ItemParse_elementheight
ItemParse_feeder ItemParse_bordersize ItemParse_ownerdraw ItemParse_align ItemParse_textalign ItemParse_textalignx
ItemParse_textaligny ItemParse_textscale ItemParse_textpadding ItemParse_fontColor ItemParse_glowColor
ItemParse_shadowColor ItemParse_fontBlur ItemParse_glowSize ItemParse_shadowSize ItemParse_shadowOffset
ItemParse_textstyle ItemParse_textfont ItemParse_backcolor ItemParse_forecolor ItemParse_bordercolor ItemParse_modal
ItemParse_outlinecolor ItemParse_rotation ItemParse_background ItemParse_onFocus ItemParse_leaveFocus
ItemParse_action ItemParse_accept ItemParse_focusSound ItemParse_doubleClick ItemParse_rightClick ItemParse_onEnter
ItemParse_mouseEnter ItemParse_mouseExit ItemParse_mouseEnterText ItemParse_mouseExitText ItemParse_dvarTest
ItemParse_maxChars Item_Parse_maxCharsGotoNext ItemParse_maxPaintChars ItemParse_dvarFloat ItemParse_profileFloat
ItemParse_actionOnEnterPressOnly ItemParse_enableDvar ItemParse_disableDvar ItemParse_showDvar ItemParse_hideDvar
ItemParse_focusDvar ItemParse_onEvent ItemParse_execKey ItemParse_execKeyInt ItemParse_gameMsgWindowIndex
ItemParse_gameMsgWindowMode ItemParse_selectBorder ItemParse_elementHighlightColor ItemParse_elementBackgroundColor
ItemParse_disableColor ItemParse_focusColor ItemParse_selectIcon ItemParse_backgroundItemListbox
ItemParse_highlightTexture ItemParse_onListboxSelectionChange ItemParse_ui3dWindowId
""".split()
VALUES = "PC_Float_Parse PC_Color_Parse PC_Int_Parse PC_UChar_Parse".split()
COMMANDS = """
Script_SetBackground Script_Show Script_Hide Script_FadeIn Script_FadeOut Script_ShowMenu Script_HideMenu
Script_Close Script_CloseImmediate Script_InGameOpen Script_InGameClose Script_FocusFirstInMenu Script_ResetDvar
Script_ExecKeyHandler Script_ExecKeyPress Script_ExecOnDvarStringValue Script_ExecOnDvarIntValue
Script_ExecOnDvarFloatValue Script_ExecNowOnDvarStringValue Script_ExecNowOnDvarIntValue
Script_ExecNowOnDvarFloatValue Script_RespondOnDvarStringValue Script_RespondOnDvarIntValue
Script_RespondOnDvarFloatValue Script_FeederTop
""".split()


def values(w, rnd):
    setup(w, rnd)
    state["null"] = True


def item(case, argument):
    """The case with that argument one of the items setup makes, and a script's context in front of it."""
    for i, inp in enumerate(case["inputs"]):
        if argument:
            inp["args"][argument - 1] = ("q", CONTEXT)
        inp["args"][argument] = ("q", POOL + 0x400 * (i % 8))
    return case


# a handler's own copy of PC_Int_Parse and the like is inline: the reconstruction's calls it, and reads the same tokens
CASES = [item(auto(name, setup=values, seeds=400, pointers=0.95, fakes=FAKES, observe=OBSERVE, keep=VALUES), 0) for name in PARSERS]
CASES += [auto(name, setup=values, seeds=400, pointers=0.95, fakes=FAKES, observe=OBSERVE) for name in VALUES]
CASES += [item(auto(name, setup=setup, seeds=400, pointers=0.95, fakes=FAKES, observe=OBSERVE), 2) for name in COMMANDS if name not in ("Script_ResetDvar", "Script_FeederTop", "Script_FocusFirstInMenu")]
CASES += [item(auto("Script_FocusFirstInMenu", setup=setup, seeds=400, pointers=0.95,
                    fakes={"Menu_FocusFirstSelectableItem": pool_or_null}), 2)]
CASES += [item(auto("Script_FeederTop", setup=setup, seeds=200, pointers=0.95, observe=UNREAD), 2)]
CASES += [auto("Script_ResetDvar", setup=setup, seeds=200, calls={"Dvar_FindMalleableVar": "q:x", "Dvar_SetVariant": "v:qxi"},
               fakes={**FAKES, "Dvar_FindMalleableVar": named(X.UC_X86_REG_RCX, pool_or_null),
                      # the value is passed by address
                      "Dvar_SetVariant": lambda mu: record(bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 16)))},
               observe=OBSERVE)]
CASES += [auto("Item_RunEventScript", setup=setup, seeds=200, pointers=0.95)]


def auto_mp(*args, **kw):
    """The rest is identified in Multiplayer only so far"""
    return auto(*args, builds=["t6mp_msstore"], **kw)


# Lists, rectangles and whole items. The handles here are 1 to 63, with a file or without one.
SOURCES, FILES, BUFFER, ITEMS = 0x140D5B550, POOL + 0x12000, OBJECTS + 0x2000, OBJECTS + 0x38000
KEYWORDS, HANDLERS = (b"rect", b"Text", b"name"), (0x140436460, 0x140433300, 0x1404336E0)
BLOCK = (b"{", b"}", b",", b";", b"rect", b"TEXT", b"name", b"other", b"", b"a b", b"\xe9t")


def files(w, rnd):
    values(w, rnd)
    state["null"], state["first"], state["count"] = False, True, 0
    for handle in range(66):
        w.u64(SOURCES + 8 * handle, 0 if rnd.random() < 0.3 else FILES + 0x40 * rnd.randrange(8))
    for i in range(4):  # an item's lists are in the pool too: a name that is given already
        w.u64(POOL + 0x2F00 + 8 * i, rnd.choice((0, 5)))


def word_reader(words, end, first=b"{"):
    """PC_ReadTokenHandle: `first` most times, then any of `words`, and the block's end one time in `end`"""
    def read(mu):
        rnd = state["tokens"]
        if rnd.random() < 0.02:
            return 0
        word = first if state["first"] and rnd.random() < 0.9 else b"}" if rnd.randrange(end) == 0 else rnd.choice(words)
        state["first"] = False
        kind, subtype = rnd.choice((1, 2, 3, 4, 5, 5, 6)), rnd.choice((0, 0x1E, 0x1F))
        token = struct.pack("<Iiif", kind, subtype, rnd.choice((0, 1, 7)), rnd.choice((0.0, 0.5, -3.25)))
        state["w"].m.program_write(mu.reg_read(X.UC_X86_REG_RDX), token + word + b"\0")
        return 1
    return read


def keywords(w, rnd):
    files(w, rnd)
    for i, (word, handler) in enumerate(zip(KEYWORDS, HANDLERS)):
        n = sum(c * (0x17A + j) for j, c in enumerate(word.lower()))
        row = POOL + 0x13000 + 0x20 * i
        w.write(row, struct.pack("<QQ", row + 0x10, handler) + word + b"\0")
        w.u64(0x1441167F0 + 8 * ((n >> 8) + n & 0x3FF), row)


def lower(m, mu):
    c = mu.reg_read(X.UC_X86_REG_ECX)
    return c + 32 if 65 <= c <= 90 else c


def allocated(mu):
    """Hunk_AllocAlign: cleared memory, one piece after another"""
    rnd, at_ = state["tokens"], BUFFER + 0x400 * state["count"]
    state["count"] += 1
    state["w"].m.program_write(at_, bytes(0x400))
    return at_


def menus(w, rnd):
    files(w, rnd)
    for address in range(POOL, POOL + 0x2000, 0x400):
        w.u32(address + 0xC0, rnd.choice((0, 1, 7, 511, 512, 600)))
        w.u64(address + 0x1C0, ITEMS + 0x2000)
    w.write(0x144124428, struct.pack("<8Q", *(rnd.getrandbits(40) for _ in range(8))))


def new_items(w, rnd):
    """Items of any type, most without their data yet"""
    files(w, rnd)
    for address in range(POOL, POOL + 0x2000, 0x400):
        w.u32(address + 0xB0, rnd.choice(TYPES))
        w.u64(address + 0xE8, rnd.choice((0, 0, 0, POOL + 0x10000)))


def states(w, rnd):
    """Items without animation states, or with some already"""
    files(w, rnd)
    for i, address in enumerate(range(POOL, POOL + 0x2000, 0x400)):
        w.u64(address + 0xE8, POOL + 0x10000)
        w.u64(address + 0x150, rnd.choice((0, ITEMS + 0x1000)))
    w.write(ITEMS + 0x1000, struct.pack("<IIQ", rnd.randrange(8), 0, ITEMS + 0x2000))


def validated(mu):
    """Item_ValidateTypeData, for a new item: a type whose data is all made"""
    item_, data = mu.reg_read(X.UC_X86_REG_RCX), ITEMS
    kind = state["tokens"].choice((4, 4, 4, 1))
    state["w"].m.program_write(data, bytes(0x100))
    state["w"].m.program_write(data + 0x90, struct.pack("<Q", data + 0x100))
    state["w"].m.program_write(data + 0x128, struct.pack("<Q", data + 0x200))
    state["w"].m.program_write(data + 0x200, b"\7" * 0x20)
    state["w"].m.program_write(item_ + 0xB0, struct.pack("<II", kind, kind))
    state["w"].m.program_write(item_ + 0xE8, struct.pack("<Q", data))


def some_item(mu):
    """Item_Parse(handle, item): now and then the item has animation states"""
    rnd, item_ = state["tokens"], mu.reg_read(X.UC_X86_REG_RDX)
    if rnd.random() < 0.5:
        state["w"].m.program_write(item_ + 0x150, struct.pack("<Q", ITEMS + 0x1000))
        state["w"].m.program_write(ITEMS + 0x1000, struct.pack("<IIQ", rnd.randrange(1, 8), 0, 0x144124428))
    return rnd.random() < 0.8


def handled(case, argument=0):
    for i, inp in enumerate(case["inputs"]):
        inp["args"][argument] = (i * 7) % 66 if i % 5 else 1
    return case


SIZED = {"Hunk_AllocAlign": allocated}
LINES = {**FAKES, "PC_ReadLineHandle": read_token, "PC_CopyToken": lambda mu: POOL + 0x11000}
SEEN = {**OBSERVE, "PC_ReadLineHandle": "ix"}
MORE = [*VALUES, "PC_Int_ParseLine", "PC_Flag_ParseOptional"]


def lists(name, reader, **kw):
    kw = {"setup": files, "seeds": 400, "pointers": 0.95, "keep": MORE, **kw}
    return handled(item(auto_mp(name, fakes={**LINES, "PC_ReadTokenHandle": reader, **kw.pop("fakes", {})}, observe=SEEN, **kw), 0), 1)


def typed(*types):
    """files(), with items of these types mostly"""
    def run(w, rnd):
        files(w, rnd)
        for address in range(POOL, POOL + 0x10000, 0x400):
            if rnd.random() < 0.8:
                w.write(address + 0xB0, struct.pack("<II", *[rnd.choice(types)] * 2))
    return run


LIST_WORDS = word_reader(BLOCK[2:], 30)
LONG = word_reader((b"x" * 600, b"yy", b"'", b"z" * 900), 25)
CASES += [handled(auto_mp(name, setup=files, seeds=400, pointers=0.95, fakes=LINES, observe=SEEN, keep=MORE))
          for name in ("PC_Int_ParseLine", "PC_Flag_ParseOptional", "PC_Rect_Parse")]
CASES += [handled(auto_mp("PC_Script_Parse", setup=files, seeds=600, pointers=1.0, observe=SEEN, keep=("chkstk", "I_stricmp", "I_strncat", "I_strncpyz"),
                       fakes={**LINES, "PC_ReadTokenHandle": reader})) for reader in (word_reader(BLOCK[2:], 12),)]
CASES += [handled(auto_mp("Item_Parse", setup=keywords, seeds=600, pointers=1.0, keep=("I_stricmp",),
                       fakes={**LINES, "PC_ReadTokenHandle": word_reader(BLOCK[3:], 12), **{h: (lambda mu: 0 if state["tokens"].random() < 0.2 else 1) for h in HANDLERS}},
                       observe={**SEEN, **{h: "qi" for h in HANDLERS}},
                       imports={"api-ms-win-crt-string-l1-1-0.dll!tolower": (returns(lower), 0)}))]
CASES += [lists("WindowParse_frame", read_token)]
CASES += [lists("ItemParse_ownerdrawFlag", read_token)]
CASES += [lists(name, read_token, fakes=SIZED, setup=typed(4)) for name in ("ItemParse_elementtype", "ItemParse_columns", "ItemParse_menuarea")]
CASES += [lists(name, LIST_WORDS, setup=typed(10)) for name in ("ItemParse_dvarStrList", "ItemParse_dvarFloatList")]
CASES += [lists(name, LIST_WORDS, setup=typed(22)) for name in ("ItemParse_profileStrList", "ItemParse_profileFloatList")]
CASES += [lists("ItemParse_dvarEnumList", LIST_WORDS, setup=typed(11))]
CASES += [lists("Item_ValidateTypeData", read_token, fakes=SIZED, setup=new_items, seeds=600)]
CASES += [lists("ItemParse_state", read_token, setup=states, fakes={**SIZED, "Item_Parse": lambda mu: state["tokens"].random() < 0.8})]
CASES += [lists("MenuParse_itemDef", read_token, setup=menus, fakes={**SIZED, "Com_Error": lambda mu: None, "Item_ValidateTypeData": validated,
                "Item_Parse": some_item})]

# Lists' cursors and rows, colours, and items found by name
def listbox(w, rnd):
    files(w, rnd)
    at_ = POOL
    for i in range(8):
        a = at_ + 0x400 * i
        kind = 4
        w.write(a + 0x58, struct.pack("<II", rnd.choice((0, 0x200000, 0xFFDFFFFF)), 0))
        w.write(a + 8, struct.pack("<4f", *(rnd.choice((0.0, 1.5, 100.0, 200.0, 333.0)) for _ in range(4))))
        w.write(a + 0xB0, struct.pack("<II", kind, kind))
        w.u64(a + 0xE8, ITEMS)
        w.u64(a + 0xF0, ITEMS + 0x800)
        w.u64(a + 0xF8, rnd.choice((0, ITEMS + 0xA00)))
        w.u64(a + 0x150, rnd.choice((0, ITEMS + 0xB00, ITEMS + 0xB00)))
    w.u64(ITEMS + 0x90, ITEMS + 0x100)
    w.u64(ITEMS + 0x128, ITEMS + 0x200)
    w.write(ITEMS + 0x200, struct.pack("<iiiiiffif", 0, rnd.choice((0, 3, 5, 9, 10)), rnd.choice((0, 1, 3, 8)), 0, 0, rnd.choice((10.0, 16.0)), rnd.choice((12.0, 20.0)), 3, rnd.choice((54.0, 54.0, 4.0, 7.0, 0.0))))
    w.u64(ITEMS + 0x200 + 0x2A0, ITEMS + 0x600)
    for i in range(12):
        w.u64(ITEMS + 0x600 + 0x28 * i + 0x10, ITEMS + 0xC00 + 8 * rnd.randrange(2))
    w.write(ITEMS + 0xC00, b"onRow\0\0\0\0\0\0")
    w.u64(ITEMS + 0x800, rnd.choice((0, ITEMS + 0xC00)))
    w.write(ITEMS + 0xA48, struct.pack("<QiiQ", rnd.choice((0, 5)), 0, 0, 0))
    w.write(ITEMS + 0xB00, struct.pack("<iiQ", rnd.randrange(11), 0, ITEMS + 0xD00))
    for i in range(11):
        w.u64(ITEMS + 0xD00 + 8 * i, ITEMS + 0xE00 + 0x80 * i)
        w.f32(ITEMS + 0xE00 + 0x80 * i + 0x14, rnd.choice((0.0, 50.0, 90.0, 250.0, 400.0)))


def evaluated(mu):
    rnd = state["tokens"]
    kind = rnd.choice((0, 1, 1, 2))
    state["w"].m.program_write(ITEMS + 0xC20, b"260.5\0")
    state["w"].m.program_write(mu.reg_read(X.UC_X86_REG_R9), struct.pack("<iI", kind, 0) + (struct.pack("<iI", rnd.choice((0, 300, -5)), 0) if kind == 0 else
                               struct.pack("<fI", rnd.choice((0.0, 120.25, 500.0)), 0) if kind == 1 else struct.pack("<Q", ITEMS + 0xC20)))
    return 1 if rnd.random() < 0.8 else 0


def named_items(w, rnd):
    names = (b"list", b"LIST", b"list_a", b"list_b", b"other", b"")
    files(w, rnd)
    w.u32(POOL + 0xC0, rnd.choice((0, 1, 5, 8)))
    w.u64(POOL + 0x1C0, ITEMS + 0x100)
    for i, name in enumerate(names):
        w.write(ITEMS + 0x10 * i, name + b"\0")
    for i in range(8):
        w.u64(ITEMS + 0x100 + 8 * i, POOL + 0x400 * (i + 1))
        w.u64(POOL + 0x400 * (i + 1), rnd.choice((0,) + tuple(ITEMS + 0x10 * k for k in range(6))))
        w.u64(POOL + 0x400 * (i + 1) + 0x38, rnd.choice((0,) + tuple(ITEMS + 0x10 * k for k in range(6))))


def with_args(case, *makers):
    """make(rnd) for each argument that is given one"""
    for i, inp in enumerate(case["inputs"]):
        rnd = random.Random(f"{case['name']} {i}")
        for k, make in enumerate(makers):
            if make:
                inp["args"][k] = make(rnd)
    return case


ITEM = lambda rnd: ("q", POOL + 0x400 * rnd.randrange(8))


def strstr(m, mu):
    text = string(mu, mu.reg_read(X.UC_X86_REG_RCX))
    at_ = text.find(string(mu, mu.reg_read(X.UC_X86_REG_RDX)))
    return mu.reg_read(X.UC_X86_REG_RCX) + at_ if at_ >= 0 else 0


STRSTR = {"vcruntime140.dll!strstr": (returns(strstr), 0)}
ZERO = lambda rnd: 0
IN_CRT = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (lambda m, mu: mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", 260.5))[0]), 0)}
CASES += [with_args(auto_mp("Item_SetColor", setup=files, seeds=100, pointers=0.95, keep=("I_stricmp",),
                         strings=("backcolor", "ForeColor", "bordercolor", "other")), ZERO, ITEM, None, ITEM)]
CASES += [with_args(auto_mp("Menu_GetMatchingItemByNumber", setup=named_items, seeds=500, keep=("I_stricmp", "I_strncmp"),
                         strings=("list", "list*", "*", "li*st", "none"), imports=STRSTR), lambda rnd: ("q", POOL), lambda rnd: rnd.randrange(4))]
CASES += [with_args(auto_mp("Item_ListBox_Viewmax", setup=listbox, seeds=400, fakes={**LINES, "EvaluateExpression": evaluated}, calls={"EvaluateExpression": "b:iqqx"}, imports=IN_CRT),
                    ZERO, ZERO, ITEM)]
CASES += [with_args(auto_mp("Item_ListBox_SetCursorPos", setup=listbox, seeds=900, fakes=LINES, observe=UNREAD), ZERO, ZERO, ITEM,
                    lambda rnd: rnd.choice((9, 10, 11)), lambda rnd: rnd.choice((4, 5, 6, 20)), lambda rnd: rnd.randrange(12))]


def item_expressions(w, rnd):
    """Nullable type data, text, rect and expression allocations. Every free has a distinct address."""
    for offset, target in ((0xE8, 0x400), (0x488, 0x600), (0xF8, 0x500)):
        w.u64(POOL + offset, rnd.choice((0, POOL + target, POOL + target)))
    for offset in (0x100, 0x400, 0x600, 0x500, 0x518, 0x530, 0x548):
        for field in (0, 16):
            w.u64(POOL + offset + field, rnd.choice((0, POOL + 0x1000 + offset + field)))


def free_expression(m, mu):
    m.observed.append(("free", mu.reg_read(X.UC_X86_REG_RCX)))


def animation(w, rnd):
    state.update(w=w, tokens=random.Random(rnd.random()))
    w.u32(POOL + 0xB4, rnd.choice(TYPES))
    w.u64(POOL + 0xE8, POOL + 0x400)
    w.u64(POOL + 0xF8, rnd.choice((0, POOL + 0x500, POOL + 0x500)))
    w.u64(POOL + 0x150, POOL + 0x200 if rnd.randrange(10) else 0)
    for j in range(4):
        w.u64(POOL + 0x500 + j * 24, rnd.choice((0, 1 << 32, 5, 7)))
    for offset in range(0x210, 0x300, 4):
        w.f32(POOL + offset, rnd.uniform(-2, 2))


def colors(w, rnd):
    for offset in range(0, 32, 4):
        w.f32(POOL + offset, rnd.choice((0.0, 1.0, float("nan"), rnd.uniform(-2, 2))))


FIRST = lambda rnd: ("q", POOL)
FRACTION = lambda rnd: ("f", rnd.choice((0.0, 1.0, 0.5, rnd.uniform(-0.5, 1.5))))
CASES += [with_args(auto("Menu_FreeItemMemory", args="p", setup=item_expressions, seeds=128,
                         imports={"api-ms-win-crt-heap-l1-1-0.dll!free": (free_expression, 1)}), FIRST)]
CASES += [with_args(auto_mp("LerpColor", args="pppf", setup=colors, seeds=256), FIRST, lambda rnd: ("q", POOL + 16),
                    lambda rnd: ("q", POOL + rnd.choice((0, 4, 16, 32))), FRACTION)]


def animation_input(seed):
    def setup_animation(w):
        animation(w, random.Random(seed))
    return {"args": [0, 0, POOL, FRACTION(random.Random(f"fraction {seed}"))], "setup": setup_animation}


CASES.append({
    "name": "Item_LerpAnimationParameters", "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
    "ret": "void", "inputs": [animation_input(i) for i in range(512)],
    "fakes": {"EvaluateExpression": evaluated}, "observe": {"EvaluateExpression": "iqqx"}, "imports": IN_CRT,
})


def animation_clock(w, rnd):
    w.u32(0x14449E974, rnd.choice((0, 1, 1, 1)))
    w.u32(0x1421E448C, 10000)
    state["tick"] = 10000 + rnd.choice((0, 799, 800, 801, 999, 1000, 1850))


def start_animation(w, rnd):
    animation(w, rnd)
    animation_clock(w, rnd)
    w.u64(POOL + 0xF0, POOL + 0x700)
    w.u32(POOL + 0x300, rnd.choice((0, 0, 1, 2)))
    for offset in (8, 12, 16, 20, 0x708, 0x70C):
        w.f32(POOL + offset, rnd.uniform(-500, 500))
    w.u64(0x142121490, 0 if rnd.randrange(12) == 0 else POOL + 0x800)
    kind = rnd.choice((2, 2, 2, 6, 8))
    w.u32(POOL + 0x818, kind)
    if kind == 2:
        w.f32(POOL + 0x820, rnd.choice((0, 0.5, 1, 1.5, 100)))
    elif kind == 6:
        w.u32(POOL + 0x820, 3)
    else:
        w.u64(POOL + 0x820, POOL + 0x880)
        w.write(POOL + 0x880, b"260.5\0")


def button_text(w, rnd):
    animation_clock(w, rnd)
    w.u64(0x142121178, 0 if rnd.randrange(5) == 0 else POOL + 0x800)
    w.u32(POOL + 0x818, rnd.choice((6, 7)))
    w.u32(POOL + 0x820, rnd.choice((0, 1, 10)))
    w.write(POOL, b"\x10Go\x11\x10\xbc\xbd\x11!\0\x10")


ANIM_CLOCK = {"winmm.dll!timeGetTime": (returns(lambda m, mu: state["tick"]), 0)}
CASES += [with_args(auto_mp("Item_AnimateToState", args="ipppib", setup=start_animation, seeds=400,
                            fakes={"EvaluateExpression": evaluated}, calls={"EvaluateExpression": "b:iqqx"},
                            imports={**IN_CRT, **ANIM_CLOCK}), ZERO, lambda rnd: ("q", CONTEXT), FIRST,
                    lambda rnd: ("q", POOL + 0xA00), lambda rnd: rnd.choice((-1, 0, 100, 333, 2000)))]
CASES += [with_args(auto_mp("UI_FilterStringForButtonAnimation", args="pi", setup=button_text, seeds=200,
                            imports=ANIM_CLOCK), FIRST, lambda rnd: rnd.randrange(14))]
