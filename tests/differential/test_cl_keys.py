"""client/cl_keys.cpp (server; the Store build inlines Key_IsCatcherActive, covered by CL_CreateCmd's Store test,
and was linked without the console's input field, which the enhanced build's console uses).

The input field: Field_AdjustScroll, Field_Paste, Field_KeyDownEvent and Field_CharEvent over fields of every
state (cursor and scroll anywhere, full lines, fixed-size or UI fonts, widths that fit or don't; positive
widths only, as a width of 0 or less never returns, B0071), with the text
measured by a fake R_TextWidth whose width depends on each character (observed, so the same measurements are made in
the same order), the clipboard faked, and the key states (Ctrl, Shift, overstrike) set.

The console's keys: Console_IsScrollUpKey/DownKey over every key with Shift and Ctrl; Console_Key over every key it
handles with the history in any state (empty, full, wrapped, walked back), the line starting with / or \\, rcon,
quit, kill or empty, connected or not, a completion shown or not, Tab pressed once or twice, with the console's
own functions (paging, completion, the command buffer) observed; CL_CharEvent and CL_ConsoleCharEvent for each
catcher.
"""
import random
import struct

from harness import OBJECTS, SCRATCH

SERVER = ["CoDMPServer_PC"]
CLIENT_UI = 0x01237050  # clientUIActives[0]: keyCatchers at +4
PLAYER_KEYS, CLS, HUD_SCALE = 0x0122E328, 0x01237598, 0x0132FF54
FIELD, SCR_PLACE, CLIPBOARD = OBJECTS + 0x1000, OBJECTS + 0x2000, OBJECTS + 0x3000
CONSOLE_FONT, UI_FONT = 0x00C0F000, 0x00C0E000
VA_INFO = SCRATCH + 0x80000  # what Sys_GetValue(1) returns: this thread's va_info_t, for va
K_CTRL, K_SHIFT, K_ALT = 0x9F, 0xA0, 0x9E
CONSOLE_FIELD, HISTORY, HISTORY_LINE, NEXT_HISTORY = 0x0122E208, 0x0122FC50, 0x0122DDF0, 0x0122E200
SHOULD_COMPLETE, FIELD_WIDTH, CHAR_HEIGHT = 0x0122DDFC, 0x00D97038, 0x00D9703C
SCR_PLACE_FULL = 0x0132FF58  # the console's field is placed in scrPlaceFull
F = {}


def catchers(v):
    return lambda w: w.write(CLIENT_UI + 4, struct.pack("<i", v))


def u32(mu, va):
    return struct.unpack("<I", bytes(mu.mem_read(va, 4)))[0]


def arg(mu, i):
    from unicorn import x86_const as x86
    return u32(mu, mu.reg_read(x86.UC_X86_REG_ESP) + 4 + 4 * i)


def text_width(mu):
    text, max_chars = arg(mu, 1), arg(mu, 2)
    width, n = 0, 0
    while True:
        c = mu.mem_read(text + n, 1)[0]
        if not c or (max_chars and n >= max_chars):
            break
        width += 6 + c % 7
        n += 1
    return width


def clipboard(mu):
    return CLIPBOARD if F["clip"] is not None else 0


FAKES = {"R_TextWidth": text_width, "UI_GetFontHandle": lambda mu: UI_FONT,
         "R_NormalizedTextScale": lambda mu: F["norm"], "ScrPlace_HiResGetScaleX": lambda mu: F["hires"],
         "Sys_GetClipboardData": clipboard, "Sys_FreeClipboardData": lambda mu: None,
         "Sys_GetValue": lambda mu: VA_INFO}
SEEN = {"R_TextWidth": "isii", "UI_GetFontHandle": "if", "Sys_FreeClipboardData": "x"}


def field_state(r):
    text = "".join(r.choice("ab cd_E9.;/*\"x") for _ in range(r.choice([0, 1, 5, 20, 60, 120, 254, 255])))
    cursor = r.randint(0, len(text))
    return {"text": text, "cursor": cursor, "scroll": r.randint(0, cursor), "drawWidth": r.randint(0, 50),
            "width": r.choice([1, 40, 120, 300, 640, 5000]), "charHeight": r.choice([16.0, 10.5, 48.0, 0.0]),
            "fixed": r.choice([0, 1]), "norm": r.choice([0.5, 1.0, 0.3333]), "hires": r.choice([1.0, 1.5]),
            "hud": r.choice([1.0, 0.75]), "ctrl": r.choice([0, 0, 1]), "shift": r.choice([0, 1]),
            "overstrike": r.choice([0, 0, 1]), "ui": r.choice([0, 1, 1]),
            "clip": r.choice([None, "", "hello", "a\x01b", "x" * 300, "/*"])}


def setup(p):
    def run(w):
        F.clear()
        F.update(p, clip=p["clip"], norm=p["norm"], hires=p["hires"])
        w.write(FIELD, struct.pack("<iiiifi", p["cursor"], p["scroll"], p["drawWidth"], p["width"], p["charHeight"],
                                   p["fixed"]) + p["text"].encode().ljust(256, b"\0"))
        w.write(SCR_PLACE, struct.pack("<31f", *[0.5 + 0.25 * i for i in range(31)]))
        if p["clip"] is not None:
            w.write(CLIPBOARD, p["clip"].encode() + b"\0")
        w.write(HUD_SCALE, struct.pack("<f", p["hud"]))
        w.write(CLS + 0x14C, struct.pack("<i", p["ui"]))
        w.write(CLS + 0x89B0, struct.pack("<I", CONSOLE_FONT))
        w.write(PLAYER_KEYS + 0x11C, struct.pack("<i", p["overstrike"]))
        w.write(PLAYER_KEYS + 0x124 + 0x14 * K_CTRL, struct.pack("<i", p["ctrl"]))
        w.write(PLAYER_KEYS + 0x124 + 0x14 * K_SHIFT, struct.pack("<i", p["shift"]))
    return run


def field_bytes(text, cursor=None):
    cursor = len(text) if cursor is None else cursor
    return struct.pack("<iiiifi", cursor, 0, 0, 300, 16.0, 1) + text.encode().ljust(256, b"\0")


def pix_end(m, mu):
    m.observed.append(("D3DPERF_EndEvent",))
    mu.reg_write(__import__("unicorn").x86_const.UC_X86_REG_EAX, 0)


CONSOLE_FAKES = dict(FAKES, **{
    "Con_CommitToAutoComplete": lambda mu: F["commit"], "Con_CancelAutoComplete": lambda mu: F["cancel"],
    "Con_CycleAutoComplete": lambda mu: F["cycle"], "CL_AllLocalClientsDisconnected": lambda mu: F["disc"],
    "Con_AllowAutoCompleteCycling": lambda mu: None, "Con_PageUp": lambda mu: None, "Con_PageDown": lambda mu: None,
    "Con_Top": lambda mu: None, "Con_Bottom": lambda mu: None, "CompleteCommand": lambda mu: None,
    "SCR_UpdateScreen": lambda mu: None, "Cbuf_AddText": lambda mu: None, "Com_Printf": lambda mu: None,
    "DevGui_IsActive": lambda mu: F["devgui"], "UI_KeyEvent": lambda mu: None,
    "PIXBeginNamedEvent": lambda mu: None, "Sys_IsRenderThread": lambda mu: F["render"],
    "ScrPlace_GetView": lambda mu: SCR_PLACE})
CONSOLE_SEEN = dict(SEEN, **{
    "Con_CommitToAutoComplete": "", "Con_CancelAutoComplete": "", "Con_CycleAutoComplete": "i",
    "Con_AllowAutoCompleteCycling": "b", "Con_PageUp": "", "Con_PageDown": "", "Con_Top": "", "Con_Bottom": "",
    "CompleteCommand": "i", "SCR_UpdateScreen": "", "Cbuf_AddText": "is", "Com_Printf": "iss",
    "UI_KeyEvent": "iii", "PIXBeginNamedEvent": "is", "CL_AllLocalClientsDisconnected": ""})
CONSOLE_IMPORTS = {"d3d9.dll!D3DPERF_EndEvent": (pix_end, 0)}
LINES = ["", "map_restart", "/map mp_raid", "\\quit", "quit", "kill", "killserver", "rcon status", "rconx",
         "say hi", "x" * 255]


def console_setup(p):
    def run(w):
        F.clear()
        F.update(p, norm=1.0, hires=1.0)
        w.write(CONSOLE_FIELD, field_bytes(p["line"], p["cursor"]))
        if p["clip"] is not None:
            w.write(CLIPBOARD, p["clip"].encode() + b"\0")
        for i in range(32):
            w.write(HISTORY + 0x118 * i, field_bytes(f"hist{i}" if i < p["filled"] else ""))
        w.write(HISTORY_LINE, struct.pack("<i", p["hline"]))
        w.write(NEXT_HISTORY, struct.pack("<i", p["next"]))
        w.write(SHOULD_COMPLETE, bytes([p["should"]]))
        w.write(FIELD_WIDTH, struct.pack("<i", 612))
        w.write(CHAR_HEIGHT, struct.pack("<f", 12.0))
        for place in (SCR_PLACE, SCR_PLACE_FULL):
            w.write(place, struct.pack("<31f", *[0.5 + 0.25 * i for i in range(31)]))
        w.write(HUD_SCALE, struct.pack("<f", 1.0))
        w.write(CLS + 0x14C, struct.pack("<i", 1))
        w.write(CLS + 0x89B0, struct.pack("<I", CONSOLE_FONT))
        w.write(PLAYER_KEYS + 0x11C, struct.pack("<i", 0))
        for k, v in ((K_CTRL, p["ctrl"]), (K_SHIFT, p["shift"]), (K_ALT, p["alt"])):
            w.write(PLAYER_KEYS + 0x124 + 0x14 * k, struct.pack("<i", v))
        w.write(CLIENT_UI + 4, struct.pack("<i", p["catchers"]))
        w.write(CLIENT_UI + 8, struct.pack("<i", p["conn"]))
        w.write(PLAYER_KEYS, field_bytes(p["line"][:40]))
    return run


def console_state(r):
    # not negative: a count past 2^31 commands takes its slot by signed modulo, before the array (the original's
    # three branches for that aren't reached)
    nxt = r.choice([0, 1, 5, 31, 32, 33, 70])
    line = r.choice(LINES)
    return {"line": line, "cursor": r.randint(0, len(line)), "filled": min(max(nxt, 0), 32), "next": nxt,
            "hline": r.choice([nxt, max(nxt - 1, 0), max(nxt - 31, 0), max(nxt - 32, 0), 0]),
            "should": r.choice([0, 1]), "ctrl": r.choice([0, 0, 1]), "shift": r.choice([0, 0, 1]),
            "alt": r.choice([0, 0, 1]), "commit": r.choice([0, 0, 1]), "cancel": r.choice([0, 1]),
            "cycle": r.choice([0, 1]), "disc": r.choice([0, 1]), "devgui": r.choice([0, 0, 0, 1]),
            "render": r.choice([0, 1]), "catchers": r.choice([0, 1, 8, 0x20, 0x21, 0x28, 0x10]),
            "conn": r.choice([0, 0, 1, 9]), "clip": r.choice([None, "abc"])}


CONSOLE_KEYS = [9, 13, 0xBF, 27, 127, ord("l"), ord("L"), ord("p"), ord("n"), ord("a"), ord("e"), ord("x"), 0x9A,
                0x9B, 0x9C, 0x9D, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xB7, 0xB9, 0xBB, 0xBD, 0xC0, 0xCD, 0xCE]
TYPED = [8, 22, 3, 1, 5, ord("`"), ord("~"), ord("a"), ord("/"), ord("*"), 32, 127, 200]


def console_inputs(n, keys, seed, lc_first=True):
    r = random.Random(seed)
    return [{"args": [0, r.choice(keys)], "setup": console_setup(console_state(r))} for _ in range(n)]


def paste_inputs():
    """Shift+Insert with clipboard text: the paste is reported, so the completions may cycle again."""
    r = random.Random(1197)
    out = []
    for key in (0xA1, 0xC0):
        for line in ("", "map", "x" * 250):
            p = dict(console_state(r), line=line, cursor=len(line), shift=1, ctrl=0, alt=0, clip="abc", commit=0)
            out.append({"args": [0, key], "setup": console_setup(p)})
    return out


def inputs(n, extra, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        p = field_state(r)
        args = [0, SCR_PLACE, FIELD] + ([extra(r)] if extra else [])
        out.append({"args": args, "setup": setup(p)})
    return out


KEYS = [0x9C, 0x9D, 0xA1, 0xA2, 0xA5, 0xA6, 0xC0, ord("a"), ord("A"), ord("e"), ord("E"), ord("z"), 13, 0x9E]
CHARS = list(range(0, 8)) + [22, 3, 8, 1, 5, 31, 32, 33, ord("*"), ord("/"), ord("a"), 126, 127, 128, 200, -1, 0x7FFF]

CASES = [
    {"name": "Key_IsCatcherActive", "ret": "bool", "builds": SERVER,
     "inputs": [{"args": [lc, mask], "setup": catchers(kc)}
                for lc in (0, -1) for mask in (1, 4, 0x10, 0x48, -1) for kc in (0, 4, 0x10, 0x40, 0x7FFFFFFF)]},
    {"name": "Field_AdjustScroll", "ret": "void", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": inputs(250, None, 550)},
    {"name": "Field_Paste", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": inputs(200, None, 627)},
    {"name": "Field_KeyDownEvent", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN, "inputs": inputs(300, lambda r: r.choice(KEYS), 661)},
    {"name": "Field_CharEvent", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": inputs(350, lambda r: r.choice(CHARS), 740)},
 
    {"name": "Console_IsScrollUpKey", "ret": "bool", "builds": SERVER,
     "inputs": [{"args": [k, sh, c]} for k in CONSOLE_KEYS + [ord("P"), ord("N")] for sh in (0, 1) for c in (0, 5)]},
    {"name": "Console_IsScrollDownKey", "ret": "bool", "builds": SERVER,
     "inputs": [{"args": [k, sh, c]} for k in CONSOLE_KEYS + [ord("P"), ord("N")] for sh in (0, 1) for c in (0, 5)]},
    {"name": "Console_Key", "ret": "void", "builds": SERVER, "fakes": CONSOLE_FAKES, "observe": CONSOLE_SEEN,
     "imports": CONSOLE_IMPORTS, "inputs": console_inputs(500, CONSOLE_KEYS, 1196) + paste_inputs()},
    {"name": "CL_ConsoleCharEvent", "ret": "void", "builds": SERVER, "fakes": CONSOLE_FAKES,
     "observe": CONSOLE_SEEN, "imports": CONSOLE_IMPORTS, "inputs": console_inputs(150, TYPED, 3584)},
    {"name": "CL_CharEvent", "ret": "void", "builds": SERVER, "fakes": CONSOLE_FAKES, "observe": CONSOLE_SEEN,
     "imports": CONSOLE_IMPORTS, "inputs": console_inputs(300, TYPED, 3592)},
]


# --- completion: FindMatches, PrintMatches, keyConcatArgs, ReplaceConsoleInputArgument, CompleteCmdArgument,
# CompleteDvarArgument, UpdateMatches and CompleteCommand. The original Cmd_ForEach and Dvar_ForEachName walk a
# command list and a sorted dvar array laid out here (Dvar_Sort faked); the line is tokenized by fakes of
# Con_TokenizeInput/Cmd_Argc/Cmd_Argv; con_matchPrefixOnly's value, the dvar's type and enum domain, a command's file
# list and what Con_AutoCompleteFromList completes to come from the case.
CMD_FUNCTIONS, SORTED_DVARS, DVAR_COUNT = 0x01D4F494, 0x07987690, 0x079EF020
IGNORE_PREFIX_ONLY, MAX_SHOWN, PREFIX_ONLY_DVAR = 0x012186A4, 0x00D97034, 0x079874A8
S_COMPLETION, S_SHORTEST, S_MATCHES, S_PREFIX_MATCHES, S_EXACT = 0x0122DDF4, 0x0122DE00, 0x0122E320, 0x0122DDF8, 0x0122DDFD
STRINGS, CMD_NODES, DVARS, FILES, OUT = OBJECTS + 0x4000, OBJECTS + 0x6000, OBJECTS + 0x7000, OBJECTS + 0x8000, OBJECTS + 0x9000
COMMANDS = ["map", "map_restart", "map_rotate", "fast_restart", "quit", "kick", "MapTest", "say", "vstr"]
DVAR_NAMES = ["mapname", "g_gametype", "cg_fov", "cg_fovScale", "con_matchPrefixOnly", "sv_hostname", "name", "fov",
              "map_spawn"]
C = {}


def strings_writer(w, texts):
    """Lays out C strings from STRINGS; returns their addresses."""
    addrs, at = [], STRINGS
    for t in texts:
        w.write(at, t.encode() + b"\0")
        addrs.append(at)
        at += len(t.encode()) + 1
    return addrs


def cstr_arg(mu, i):
    out = bytearray()
    a = arg(mu, i)
    while True:
        b = mu.mem_read(a + len(out), 1)[0]
        if not b:
            return out.decode()
        out.append(b)


def complete_list(mu):
    completed, size = arg(mu, 3), arg(mu, 4)
    text = C["completed"].encode()[:size - 1] + b"\0"
    mu.mem_write(completed, text)


def file_list(mu):
    mu.mem_write(arg(mu, 1), struct.pack("<i", C["files"]))
    return FILES


COMPLETE_FAKES = dict(CONSOLE_FAKES, **{
    "Dvar_GetBool": lambda mu: C["prefixOnly"], "Dvar_Sort": lambda mu: None,
    "Con_TokenizeInput": lambda mu: C["argv"][0] if C["argv"] else C["empty"],
    "Cmd_Argc": lambda mu: len(C["argv"]),
    "Cmd_Argv": lambda mu: C["argv"][arg(mu, 0)] if 0 <= arg(mu, 0) < len(C["argv"]) else C["empty"],
    "Cmd_EndTokenizedString": lambda mu: None, "Con_IsDvarCommand": lambda mu: C["isDvarCmd"],
    "Con_AnySpaceAfterCommand": lambda mu: C["space"], "Con_HasTooManyMatchesToShow": lambda mu: C["tooMany"],
    "Con_AutoCompleteFromList": complete_list, "Dvar_FindVar": lambda mu: DVARS + 0x800,
    "Dvar_GetType": lambda mu: C["type"], "Dvar_GetDomainEnumStringCount": lambda mu: 3,
    "Dvar_GetDomainEnumStrings": lambda mu: FILES + 0x100, "Cmd_GetAutoCompleteFileList": file_list,
    "Sys_FreeFileList": lambda mu: None,
    "Assert_MyHandler": lambda mu: 1})  # an assert that is ignored: the code carries on, as in the original
del COMPLETE_FAKES["CompleteCommand"]  # Console_Key's cases fake it; here it is under test
COMPLETE_SEEN = dict(CONSOLE_SEEN, **{
    "Cmd_EndTokenizedString": "", "Con_AnySpaceAfterCommand": "", "Con_HasTooManyMatchesToShow": "",
    "Con_AutoCompleteFromList": "iisxi", "Cmd_GetAutoCompleteFileList": "sxi", "Sys_FreeFileList": "i",
    "Dvar_FindVar": "s", "Con_IsDvarCommand": "s", "Cmd_ForEach": "q", "Dvar_ForEachName": "q",
    "Assert_MyHandler": "siiss"})


def complete_state(r):
    line = r.choice(["", "ma", "map", "map ", "map mp_r", "MAP", "fov", "cg_f", "cg_fov 9", "g_gametype d",
                     "\\map_r", "/qu", "say hello there", "zzz", "map \"a b\" c", "fast", "vs", "x" * 200,
                     "set cg_f", "seta na", "reset map", "set g_gametype d", "map_restart " + "y" * 120])
    return {"line": line, "prefixOnly": r.choice([0, 1]), "isDvarCmd": r.choice([0, 0, 1]),
            "space": r.choice([0, 1]), "tooMany": r.choice([0, 1]), "type": r.choice([7, 7, 0, 5]),
            "files": r.choice([0, 1, 3]), "completed": r.choice(["", "mp_raid.ff", "dm", "mp_raid"]),
            "maxShown": r.choice([0, 2, 24]), "cmds": r.sample(COMMANDS, r.randint(0, len(COMMANDS))),
            "dvars": sorted(r.sample(DVAR_NAMES, r.randint(0, len(DVAR_NAMES))), key=str.lower),
            "ignore": r.choice([0, 1]), "shortest": r.choice(["", "map", "map_r", "cg_fov", "MAP"]),
            "exact": r.choice([0, 1]), "matches": r.choice([0, 1, 2, 5]), "prefixMatches": r.choice([0, 1, 3]),
            "completion": r.choice(["map", "ma", "fov", "M", "cg_fov"]), "render": 0,
            # the console line's width and font (narrow: the completed line scrolls), and whether the tokens are
            # the line's own words (otherwise the completed string isn't found in it and the arguments are re-joined)
            "width": r.choice([300, 300, 40, 8]), "fixed": r.choice([1, 1, 0]), "ownTokens": r.choice([1, 1, 0])}


def complete_setup(p, extra=None):
    def run(w):
        console_setup(dict(console_state(random.Random(0)), line=p["line"], cursor=len(p["line"]), clip=None,
                           ctrl=0, shift=0, alt=0, render=0))(w)
        C.clear()
        C.update(p)
        tokens = p["line"].lstrip("\\/").split()
        if not p["ownTokens"]:
            tokens = [t.upper() for t in tokens]
        texts = tokens + [""] + p["cmds"] + p["dvars"] + [p["completion"]] + (extra or [])
        addrs = strings_writer(w, texts)
        C["argv"], C["empty"] = addrs[:len(tokens)], addrs[len(tokens)]
        names = addrs[len(tokens) + 1:]
        cmd_addrs, dvar_addrs = names[:len(p["cmds"])], names[len(p["cmds"]):len(p["cmds"]) + len(p["dvars"])]
        C["completionAddr"] = names[len(p["cmds"]) + len(p["dvars"])]
        C["extra"] = names[len(p["cmds"]) + len(p["dvars"]) + 1:]
        head = 0
        for i, a in reversed(list(enumerate(cmd_addrs))):
            node = CMD_NODES + 0x20 * i
            w.write(node, struct.pack("<II", head, a))
            head = node
        w.write(CMD_FUNCTIONS, struct.pack("<I", head))
        for i, a in enumerate(dvar_addrs):
            w.write(DVARS + 0x20 * i, struct.pack("<I", a))
            w.write(SORTED_DVARS + 4 * i, struct.pack("<I", DVARS + 0x20 * i))
        w.write(DVAR_COUNT, struct.pack("<i", len(dvar_addrs)))
        w.write(IGNORE_PREFIX_ONLY, bytes([p["ignore"]]))
        w.write(MAX_SHOWN, struct.pack("<i", p["maxShown"]))
        w.write(PREFIX_ONLY_DVAR, struct.pack("<I", DVARS + 0x900))
        w.write(S_COMPLETION, struct.pack("<I", C["completionAddr"]))
        w.write(S_SHORTEST, p["shortest"].encode().ljust(1024, b"\0"))
        w.write(S_MATCHES, struct.pack("<i", p["matches"]))
        w.write(S_PREFIX_MATCHES, struct.pack("<i", p["prefixMatches"]))
        w.write(S_EXACT, bytes([p["exact"]]))
        w.write(OUT, b"\0" * 8)
        w.write(CONSOLE_FIELD + 0xC, struct.pack("<i", p["width"]))
        w.write(CONSOLE_FIELD + 0x14, struct.pack("<i", p["fixed"]))
    return run


def complete_inputs(n, seed, args=lambda p: [], extra=lambda p: None):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        p = complete_state(r)
        out.append({"args": args(p), "setup": complete_setup(p, extra(p))})
    return out


NAME_SLOT = OBJECTS + 0xA000  # FindMatches' and PrintMatches' name, written by the setup


def named_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        p = complete_state(r)
        name = r.choice(COMMANDS + DVAR_NAMES + ["", "m", "MAP_RESTART", "cg_fovscale", "xmap"])
        base = complete_setup(p)

        def setup(w, base=base, name=name):
            base(w)
            w.write(NAME_SLOT, name.encode() + b"\0")
        out.append({"args": [NAME_SLOT], "setup": setup})
    return out


def replace_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        p = complete_state(r)
        p["line"] = r.choice(["map mp_r", "map mp_r   ", "cg_fov 9", "g_gametype d ", "ab", "x" * 254 + " q"])
        text = r.choice(["", "mp_raid", "dm", "z" * 300])
        base = complete_setup(p)

        def setup(w, base=base, text=text):
            base(w)
            w.write(NAME_SLOT, text.encode() + b"\0")
        out.append({"args": [r.choice([0, 1, 2, 4]), NAME_SLOT], "setup": setup})
    return out


CASES += [
    {"name": "FindMatches", "ret": "void", "builds": SERVER, "fakes": COMPLETE_FAKES, "observe": COMPLETE_SEEN,
     "inputs": named_inputs(400, 827)},
    {"name": "PrintMatches", "ret": "void", "builds": SERVER, "fakes": COMPLETE_FAKES, "observe": COMPLETE_SEEN,
     "inputs": named_inputs(200, 876)},
    {"name": "keyConcatArgs", "ret": "void", "builds": SERVER, "fakes": COMPLETE_FAKES, "observe": COMPLETE_SEEN,
     "inputs": complete_inputs(150, 888)},
    {"name": "ReplaceConsoleInputArgument", "ret": "void", "builds": SERVER, "fakes": COMPLETE_FAKES,
     "observe": COMPLETE_SEEN, "inputs": replace_inputs(200, 931)},
    {"name": "CompleteCmdArgument", "ret": "void", "builds": SERVER, "fakes": COMPLETE_FAKES,
     "observe": COMPLETE_SEEN, "inputs": complete_inputs(150, 950)},
    {"name": "CompleteDvarArgument", "ret": "void", "builds": SERVER, "fakes": COMPLETE_FAKES,
     "observe": COMPLETE_SEEN, "inputs": complete_inputs(150, 980)},
    {"name": "UpdateMatches", "ret": "void", "builds": SERVER, "fakes": COMPLETE_FAKES, "observe": COMPLETE_SEEN,
     "inputs": complete_inputs(200, 1006, args=lambda p: [p["isDvarCmd"], OUT, OUT + 4])},
    {"name": "CompleteCommand", "ret": "void", "builds": SERVER, "fakes": COMPLETE_FAKES, "observe": COMPLETE_SEEN,
     "inputs": complete_inputs(500, 1025, args=lambda p: [0])},
]


# --- Field_DrawTextOverride (server 004FEDE0) and Field_Draw (004FEFA0): a scratch field of each kind (fixed size
# with the console font, or a UI font at its height), both alignments, overstrike on and off, full-unsafe or the
# view; the font and scale lookups faked, the draw with the cursor observed. Field_Draw with its override faked.
import struct as _struct
from harness import OBJECTS as _OBJECTS

_FIELD = _OBJECTS + 0x5000
_TEXT = _OBJECTS + 0x5400
_OVERSTRIKE = 0x0122E444        # playerKeys[0].overstrikeMode
_SPLITSCREEN_SCALE = 0x0132FF54  # cg_hudSplitscreenScale
_CONSOLE_FONT = 0x0123FF48      # cls.consoleFont
_VIEW = _OBJECTS + 0x5800       # ScrPlace_GetView's placement


def _field_setup(fixed, height, overstrike, split, cursor=3, scroll=0, draw_width=0, text=b"map mp_raid"):
    def run(w):
        w.write(_FIELD, _struct.pack("<iiiifi", cursor, scroll, draw_width, 0, height, fixed) + text + b"\\0")
        w.write(_TEXT, b"say hello\\0")
        w.u32(_OVERSTRIKE, overstrike)
        w.write(_SPLITSCREEN_SCALE, _struct.pack("<f", split))
        w.u32(_CONSOLE_FONT, 0x00C00000)
        w.write(_VIEW, _struct.pack("<8f", 1.5, 1.25, 1, 1, 0.75, 0.8, 0, 0))
    return run


_DRAW_FAKES = {"ScrPlace_GetView": lambda mu: _VIEW, "UI_GetFontHandle": lambda mu: 0x00C00100,
               "R_NormalizedTextScale": lambda mu: 0.625, "ScrPlace_HiResGetScaleX": lambda mu: 1.125,
               "R_TextHeight": lambda mu: 18, "CL_DrawTextWithCursor": lambda mu: None,
               "Assert_MyHandler": lambda mu: 1}
_DRAW_SEEN = {"ScrPlace_GetView": "i", "UI_GetFontHandle": "qif", "R_NormalizedTextScale": "qf",
              "R_TextHeight": "q", "CL_DrawTextWithCursor": "qsiqffiiffqiib"}
CASES += [
    {"name": "Field_DrawTextOverride", "ret": "void", "builds": SERVER, "fakes": _DRAW_FAKES, "observe": _DRAW_SEEN,
     "inputs": [{"args": [0, _FIELD, x, y, 5, va, _TEXT, 9, cursor, unsafe],
                 "setup": _field_setup(fixed, h, over, split)}
                for fixed in (0, 1) for h in (16.0, 24.5) for over in (0, 1) for split in (1.0, 0.75)
                for x, y in ((8, 470),) for va in (5, 1) for cursor in (0, 4) for unsafe in (0, 1)]},
    {"name": "Field_Draw", "ret": "void", "builds": SERVER,
     "fakes": {"Field_DrawTextOverride": lambda mu: None, "Assert_MyHandler": lambda mu: 1},
     "observe": {"Field_DrawTextOverride": "iqiiiisiib"},
     "inputs": [{"args": [0, _FIELD, 8, 470, 5, 5, unsafe],
                 "setup": _field_setup(1, 16.0, 0, 1.0, cursor, scroll, width)}
                for cursor, scroll in ((3, 0), (11, 4), (0, 0)) for width in (0, 40) for unsafe in (0, 1)]},
]
