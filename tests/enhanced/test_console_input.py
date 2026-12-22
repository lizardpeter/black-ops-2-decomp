"""P0117: the console's line and the text fields (Store MP and ZM).

- B0070: Field_KeyDownEvent reports a modification when Delete takes a character; every other key, and the field after
  Delete, is the Store's own.
- B0072: Console_Key runs a line that starts with rcon while connected; other lines are said, as before.
- B0080: after a dvar command (set, seta, reset), Con_DrawInput's second count leaves the commands out too.
"""
from store_globals import at  # Store MP globals at the build under test
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS
from test_mouse import _map

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0117"
FIELD, PLACE, TEXT = OBJECTS + 0x1000, OBJECTS + 0x2000, OBJECTS + 0x3000
PLAYER_KEYS, CONSOLE_FIELD, GLOB = at(0x140E5D240), at(0x140E60670), at(0x143C13360)
UI_FLAGS = at(0x140E61790)
K_CTRL, K_SHIFT, K_DEL = 0x9F, 0xA0, 0xA2
KEYS = [K_DEL, 0x9C, 0x9D, 0xA1, 0xA5, 0xA6, 0xC0, 13, 0x9E] + [ord(c) for c in "aAeEz"]


def field(text, cursor, scroll=0):
    return struct.pack("<iiiifi", cursor, scroll, 5, 300, 16.0, 1) + text.encode().ljust(256, b"\0")


CRT = "api-ms-win-crt-string-l1-1-0.dll!"
IMPORTS = {CRT + "tolower": (lambda m, mu: mu.reg_write(x86.UC_X86_REG_RAX, low(m._arg(mu, 0, "i"))), 1),
           CRT + "isalnum": (lambda m, mu: mu.reg_write(x86.UC_X86_REG_RAX,
                                                        int(chr(m._arg(mu, 0, "i") & 0xFF).isalnum())), 1)}


def low(c):
    return c + 32 if 65 <= c <= 90 else c


def key_down(ctx, fn, text, cursor, scroll, key, ctrl, shift, over):
    was = field(text, cursor, scroll)

    def setup(w):
        w.write(FIELD, was)
        w.write(PLAYER_KEYS + 0x11C, struct.pack("<i", over))
        w.write(PLAYER_KEYS + 0x124 + 0x10 * K_CTRL, struct.pack("<i", ctrl))
        w.write(PLAYER_KEYS + 0x124 + 0x10 * K_SHIFT, struct.pack("<i", shift))
    got = ctx.m.call(fn, [0, PLACE, FIELD, key], "bool", setup, ctx.hooks({"Field_Paste": lambda mu: 1}),
                     ctx.hooks({"Field_Paste": "ipp"}))
    assert not isinstance(got[0], str), got[0]
    after = b"".join(got[2].get(FIELD + i, was[i:i + 1]) for i in range(len(was)))
    return got[0], after, got[2].get(PLAYER_KEYS + 0x11C), len(got[3])


def check_field_keys(ctx):
    original, enhanced = ctx.original("Field_KeyDownEvent"), ctx.enhanced("Field_KeyDownEvent")
    ctx.imports(IMPORTS)
    r = random.Random(70)
    deleted = 0
    for _ in range(400):
        text = "".join(r.choice("ab cd_E9.;") for _ in range(r.choice([0, 1, 5, 40, 255])))
        cursor = r.randint(0, len(text))
        args = (text, cursor, r.randint(0, cursor), r.choice(KEYS), r.choice([0, 0, 1]), r.choice([0, 0, 1]),
                r.choice([0, 1]))
        want, got = key_down(ctx, original, *args), key_down(ctx, enhanced, *args)
        assert got[1:] == want[1:], (args, got, want)
        if args[3] == K_DEL and cursor < len(text):
            assert not want[0] and got[0], args
            deleted += 1
        else:
            assert bool(got[0]) == bool(want[0]), args
    assert deleted >= 10, deleted


def find(ctx, name, args=""):
    return next(a for n, a in _map(ctx).items() if n.startswith("?" + name + "@@" + args))


def check_console_lines(ctx):
    for line, want in (("rcon status", ["rcon status", "\n"]), ("hi", ["cmd say ", "hi", "\n"]),
                       ("/map_restart", ["map_restart", "\n"]), ("quit", ["cmd say ", "quit", "\n"]), ("", [])):
        said = []
        fakes = ctx.hooks({"Cbuf_AddText": lambda mu: said.append(ctx.m.read_cstr(ctx.m._arg(mu, 1, "q")))
                           or None,
                           find(ctx, "Con_CommitToAutoComplete"): lambda mu: 0,
                           find(ctx, "CL_AllLocalClientsDisconnected"): lambda mu: 0,
                           find(ctx, "Com_Printf"): lambda mu: None})
        got = ctx.m.call(find(ctx, "Console_Key"), [0, 13], "void",
                         lambda w: w.write(CONSOLE_FIELD, field(line, len(line))), fakes, {})
        assert not isinstance(got[0], str), got[0]
        said = [s.decode() if isinstance(s, bytes) else s for s in said]
        assert said == want, (line, said)
        cleared = got[2].get(CONSOLE_FIELD + 0x18)
        assert (cleared == b"\0") == bool(line), (line, cleared)


def count_calls(ctx, line, first, second):
    """Con_DrawInput with con_matchPrefixOnly set: how many times the commands were counted."""
    counts, commands = [first, second], []

    def names(mu):
        mu.mem_write(GLOB + 0x44, struct.pack("<i", counts.pop(0) if counts else 0))
    words = line.split(" ")

    def argv(mu):
        i = ctx.m._arg(mu, 0, "i")
        return TEXT + 0x100 + 0x40 * i

    def setup(w):
        for i, word in enumerate(words):
            w.write(TEXT + 0x100 + 0x40 * i, word.encode() + b"\0")
        w.write(TEXT, b"t6\0")
        w.write(UI_FLAGS, struct.pack("<ii", 1, 1))
        w.write(CONSOLE_FIELD, field(line, len(line)))
    nothing = lambda mu: None
    fakes = {find(ctx, "Con_TokenizeInput"): lambda mu: TEXT + 0x100,
             find(ctx, "ConDrawInput_Box"): nothing, find(ctx, "ConDrawInput_TextAndOver"): nothing,
             find(ctx, "ConDrawInput_Text"): nothing, find(ctx, "Con_DrawInputPrompt"): nothing,
             find(ctx, "Con_IsDvarCommand"): lambda mu: int(words[0] in ("set", "seta", "reset")),
             find(ctx, "R_TextHeight"): lambda mu: 16,
             find(ctx, "Dvar_ForEachName", "YAXP6AXPEBD@Z@Z"): names,
             find(ctx, "Dvar_ForEachName", "YAXW4"): nothing,
             find(ctx, "Cmd_ForEach", "YAXP6AXPEBD@Z@Z"): lambda mu: commands.append(1) and None,
             find(ctx, "Cmd_ForEach", "YAXW4"): nothing,
             "Dvar_GetBool": lambda mu: 1, "Dvar_GetVec4": nothing, "Com_GetBuildName": lambda mu: TEXT,
             "Com_GetBuildNumber": lambda mu: 1, "va": lambda mu: TEXT, "Cmd_Argc": lambda mu: len(words), "Cmd_Argv": argv,
             "Cmd_EndTokenizedString": nothing}
    for name in [n for n in fakes if isinstance(n, str)]:
        try:
            fakes[find(ctx, name)] = fakes[name]
        except StopIteration:
            pass
        try:
            ctx.hooks({name: nothing})
        except Exception:
            del fakes[name]
    got = ctx.m.call(ctx.enhanced("Con_DrawInput"), [0], "void", setup, ctx.hooks(fakes), {})
    assert not isinstance(got[0], str), got[0]
    assert len(counts) == 0, (line, counts)
    return len(commands)


def check_commands_left_out(ctx):
    # few enough to list after the second count, so the last pass lists them
    for line in ("set na", "seta cg_", "reset g_g"):
        assert count_calls(ctx, line, 100, 3) == 0, line
    assert count_calls(ctx, "na", 100, 3) >= 2


CHECKS = [check_field_keys, check_console_lines, check_commands_left_out]
