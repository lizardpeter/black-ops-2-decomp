"""P0025 (B0053): the offline player's name, from the `name` setting (Store MP and ZM).

- The enhanced Com_ExecStartupConfigs registers `name` (a string, "Player", DVAR_ARCHIVE) before t6_enhanced.cfg's text
  is added, so the file can set it, and copies it into controller 0's live user record (143052692) once the buffer
  has run, unless controller 0 is signed in (Com_Init copies the gamertag into an empty field next).
- OfflinePlayerName_Update (each frame): the record's name becomes the setting, cut to 31 characters, or "Player"
  when it's empty, when controller 0 isn't signed in (state not 2), or when it is but the field is empty (first byte
  0: the offline player, whose gamertag Com_Init copied empty, as the Zombies lobby showed it) or still holds what
  P0025 last wrote; a signed-in player's gamertag otherwise stays, and a name that already matches isn't rewritten.
"""
from store_globals import at  # Store MP globals at the build under test
import struct

import test_com_startup as cs
import test_enhanced_config as ec
from test_mouse import _map, read

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0025"
STATE, RECORD_NAME = at(0x143051578), at(0x143052692)
DVAR, TEXT = 0x31000000 + 0x1EC000, 0x31000000 + 0x1ED000


def dvar_with(w, value):
    w.write(TEXT, value.encode() + b"\0")
    w.write(DVAR, bytes(0x20) + struct.pack("<Q", TEXT) + bytes(0x40))  # current.string at 0x20


def update(ctx, value, state, current="", written=""):
    dll = _map(ctx)
    s_name = next(k for k in dll if "s_name@" in k)
    s_written = next(k for k in dll if "s_writtenName@" in k)
    current = current.encode() if isinstance(current, str) else current

    def setup(w):
        dvar_with(w, value)
        w.write(dll[s_name], struct.pack("<Q", DVAR))
        w.write(dll[s_written], written.encode().ljust(32, b"\0"))
        w.write(STATE, struct.pack("<i", state))
        w.write(RECORD_NAME, current.ljust(32, b"\0"))
    got = ctx.m.call(ctx.enhanced("OfflinePlayerName_Update"), [], "void", setup)
    assert not isinstance(got[0], str), got[0]
    if not any(RECORD_NAME <= a < RECORD_NAME + 32 for a in got[2]):
        return None
    return read(got[2], RECORD_NAME, 32, current.ljust(32, b"\0"))


def check_record_follows_the_setting(ctx):
    cases = [("Peter", 0, "", "", b"Peter"), ("Peter", 1, "Old", "", b"Peter"), ("", 0, "", "", b"Player"),
             ("x" * 40, 0, "", "", b"x" * 31), ("Peter", 2, "Gamertag", "", None), ("Peter", 0, "Peter", "", None),
             ("Peter", -1, "", "", b"Peter"),
             # signed in with no gamertag: the field empty, or its first byte cleared over an earlier name
             ("Peter", 2, "", "", b"Peter"), ("Peter", 2, b"\0layer", "Player", b"Peter"),
             # signed in with what P0025 wrote: it follows the setting; a gamertag that reads the same as the
             # setting's default ("Player") but wasn't written here stays
             ("Lizard", 2, "Player", "Player", b"Lizard"), ("Lizard", 2, "Player", "", None),
             ("Lizard", 2, "Gamertag", "Player", None)]
    for value, state, current, written, want in cases:
        got = update(ctx, value, state, current, written)
        if want is None:
            assert got is None, (value, state, current, written, got)
        else:
            assert got is not None and got.split(b"\0")[0] == want, (value, state, current, written, got)


def check_startup_registers_then_copies(ctx):
    ctx.imports(ec.IMPORTS)
    registered = []

    def register(mu):
        registered.append((cs.cstr(mu, cs.arg(mu, 0)), cs.cstr(mu, cs.arg(mu, 1)), cs.arg(mu, 2) & 0xFFFFFFFF,
                           len(ec.S["calls"])))
        return DVAR
    inp = cs.inputs(1)[0]

    def setup(w):
        inp["setup"](w)
        ec.S.update(calls=[], file='seta name "Lizard"')
        dvar_with(w, "Lizard")
        w.write(STATE, struct.pack("<i", 0))
        w.write(RECORD_NAME, bytes(32))
    fakes = dict(cs.FAKES, _Dvar_RegisterBool=lambda mu: ec.RATE_DVAR,
                 _Dvar_RegisterString=register, _Dvar_RegisterInt=lambda mu: ec.RATE_DVAR,
                 SV_GameTick_Install=lambda mu: 0, CL_KeepMoreSnapshots=lambda mu: 0, Renderer_RegisterChoice=lambda mu: 0)
    got = ctx.m.call(ctx.enhanced("Com_ExecStartupConfigs"), inp["args"], "void", setup, ctx.hooks(fakes),
                     ctx.hooks(cs.SEEN))
    assert not isinstance(got[0], str), got[0]
    others = ("t6_videosFolder", "online_server", "online_friends")  # P0139's, P0167's and P0182's
    registered = [r for r in registered if r[0] not in others]
    assert [r[:3] for r in registered] == [("name", "Player", 1)], registered
    # registered before the file is opened, so its seta finds the dvar
    assert registered[0][3] == 0 and any(c[0] == "CreateFileW" for c in ec.S["calls"]), (registered, ec.S["calls"])
    assert read(got[2], RECORD_NAME, 32, bytes(32)).split(b"\0")[0] == b"Lizard"




def check_startup_leaves_a_signed_in_player(ctx):
    """Signed in at startup: the field stays empty for the gamertag Com_Init copies after the startup configs."""
    ctx.imports(ec.IMPORTS)
    inp = cs.inputs(1)[0]

    def setup(w):
        inp["setup"](w)
        ec.S.update(calls=[], file='seta name "Lizard"')
        dvar_with(w, "Lizard")
        w.write(STATE, struct.pack("<i", 2))
        w.write(RECORD_NAME, bytes(32))
    fakes = dict(cs.FAKES, _Dvar_RegisterBool=lambda mu: ec.RATE_DVAR,
                 _Dvar_RegisterString=lambda mu: DVAR, _Dvar_RegisterInt=lambda mu: ec.RATE_DVAR,
                 SV_GameTick_Install=lambda mu: 0, CL_KeepMoreSnapshots=lambda mu: 0, Renderer_RegisterChoice=lambda mu: 0)
    got = ctx.m.call(ctx.enhanced("Com_ExecStartupConfigs"), inp["args"], "void", setup, ctx.hooks(fakes),
                     ctx.hooks(cs.SEEN))
    assert not isinstance(got[0], str), got[0]
    assert not any(RECORD_NAME <= a < RECORD_NAME + 32 for a in got[2]), "wrote the field before the gamertag copy"


CHECKS = [check_record_follows_the_setting, check_startup_registers_then_copies, check_startup_leaves_a_signed_in_player]
