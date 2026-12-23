"""Menus: the .menu parser's keyword handlers (ui_shared_obj.cpp) and the event scripts' commands (ui_shared.cpp), Store
build.

A parser reads a made-up run of tokens: numbers, a minus sign or a parenthesis in front, words, and the end of the file.
The token and the strings a parser or a script command keeps on its stack are compared by contents.
"""
import random
import struct

from auto import POOL, auto
from unicorn import x86_const as X
from store_globals import at

WORDS = ("", "self", "Background_MP", "0", "1", "3", "-7", "64", "65", "onOpen", "x" * 70)
# itemDef_s::dataType and type
TYPES = tuple(range(24)) + (30, 31)
CONTEXT = POOL + 0x10000  # the scripts' UiContext
state = {}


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
