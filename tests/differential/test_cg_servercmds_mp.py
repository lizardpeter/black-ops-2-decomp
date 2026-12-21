"""cgame_mp/cg_servercmds_mp.cpp CG_DeployServerCommand (Store MP 140155C50, ZM 140158DB0).

The server command dispatcher against the Store's own code, on both builds: every letter it handles, with the
arguments a host sends (and too few of them, empty ones and out-of-range numbers where the original copes). The
command line is a CmdArgs in OBJECTS that the thread's value table (TLS block +0xB0, [4]) points to; va's buffer is
value [1]. Every function the handlers call is faked and observed; what they get through the caller's stack (the
axis, the hit position and direction, a stats message) the fakes copy to a log in OBJECTS, which is compared. The
inlined pieces run on the exe's own globals (the script VM's stack, the blur, burn and electrified records, the
cached stats, the team scores, the fog bank, the water drops) or on test objects the globals point to (cgArray, the
snapshot, the dynent lists, the weapon variants, the dvars). Inputs that index past what the host may name (a dynent
id or draw type past the lists, a team past 10, a system index past the config strings, an unloaded weapon:
records/bugs.tsv B0174-B0177) are in tests/enhanced/test_cg_servercmds_mp.py.
"""
import random
import re
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, TLS_BLOCK

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
# the globals the inlined code reads or writes, per build (records/names.tsv)
A = {
    "t6mp_msstore": dict(cg=0x140E53A20, cm=0x141EF8680, offsets=0x142D01494, data=0x142D06C3C, ui=0x1421214C0,
                         waiting=0x143C08D50, con=0x143C133F0, statscaching=0x142581708, cache=0x144274810,
                         games=0x141EF91E0, users=0x143051578, snd=0x1424A3584, vm=0x142483EF0,
                         varpub=0x142483E00, mp_data=0x140E5A2B0, data_cb=0x140E550E0, fov=0x140E4F8E8,
                         mode=0x143ED8224, active=0x140E61790, variants=0x14265D3B0, blur=0x143BFD278,
                         burn=0x143BFD258, elec=0x143BFD268),
    "t6zm_msstore": dict(cg=0x140E51AA0, cm=0x141EF6700, offsets=0x142CFF514, data=0x142D04CBC, ui=0x14211F540,
                         waiting=0x143C06DD0, con=0x143C11470, statscaching=0x14257F788, cache=0x144272890,
                         games=0x141EF7260, users=0x14304F5F8, snd=0x1424A1604, vm=0x142481F70,
                         varpub=0x142481E80, mp_data=0x140E58330, data_cb=0x140E53160, fov=0x140E4D968,
                         mode=0x143ED62A4, active=0x140E5F810, variants=0x14265B430, blur=0x143BFB2F8,
                         burn=0x143BFB2D8, elec=0x143BFB2E8),
}
VALUES = OBJECTS                  # the thread's value table: [1] va's buffer, [4] the command line
VA_INFO = OBJECTS + 0x100
CMDARGS = OBJECTS + 0x2000        # a CmdArgs (0x3130 bytes): nesting 0, argc[0] at +0xA8, argv[0] at +0xC8
ARGV = OBJECTS + 0x6000
STRINGS = OBJECTS + 0x6400
SNAP = OBJECTS + 0x10000          # cg->nextSnap: ps at +0x10, heldWeapons at ps +0x248, clientNum at ps +0x1A0
LOCALIZED = OBJECTS + 0x14000
DEFS, CLIENTS, POSES = OBJECTS + 0x20000, OBJECTS + 0x30000, OBJECTS + 0x34000
PIECES = OBJECTS + 0x38000
VARIANTS = OBJECTS + 0x3C000
DVARS = OBJECTS + 0x40000         # live_statscaching, cg_fov
COMMAND = OBJECTS + 0x44000       # SND_GetNewCommand's command
LOG = OBJECTS + 0x50000           # what the fakes saw through the caller's stack
CG = OBJECTS + 0x100000           # cgArray (to 0x6B670)
DYN_COUNT = 8                     # dynents per list in the tests
F = {}


def rd(mu, a, n):
    return bytes(mu.mem_read(a, n))


def reg(mu, r):
    return mu.reg_read(r)


def stack_arg(mu, i):
    return struct.unpack("<Q", rd(mu, reg(mu, x86.UC_X86_REG_RSP) + 8 + 8 * i, 8))[0]


def log(mu, data):
    mu.mem_write(LOG + F["log"], data)
    F["log"] += (len(data) + 15) & ~15


# ---- fakes -----------------------------------------------------------------------------------------------------
def localize(mu):
    s = bytes(mu.mem_read(reg(mu, x86.UC_X86_REG_RCX), 400)).split(b"\0")[0]
    if s == b"null":
        return 0
    out = b"<" + s + b">"
    mu.mem_write(LOCALIZED, out + b"\0")
    return LOCALIZED


def replace_directive(mu):
    pos_at, len_at, buf = reg(mu, x86.UC_X86_REG_RDX), reg(mu, x86.UC_X86_REG_R8), reg(mu, x86.UC_X86_REG_R9)
    pos, length = struct.unpack("<I", rd(mu, pos_at, 4))[0], struct.unpack("<I", rd(mu, len_at, 4))[0]
    log(mu, struct.pack("<II", pos, length))
    text = rd(mu, buf, 0x100).split(b"\0")[0]
    i = text.find(b"[", pos)
    if i < 0:
        return 0
    mu.mem_write(buf + i, b"#")
    mu.mem_write(pos_at, struct.pack("<I", i + 1))
    return 1


def log_vec(n):
    """a fake that copies n floats from each listed argument (register or stack index) to the log"""
    def fake(*where):
        def run(mu):
            for i in where:
                a = (reg(mu, (x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])
                     if i < 4 else stack_arg(mu, i))
                log(mu, rd(mu, a, 4 * n))
        return run
    return fake


def stats_internal(mu):
    n = reg(mu, x86.UC_X86_REG_R8) & 0xFFFFFFFF
    log(mu, rd(mu, reg(mu, x86.UC_X86_REG_RDX), 64)[:min(n, 64)] + bytes([n & 0xFF]))


def close_focused(mu):
    log(mu, rd(mu, F["ui"] + 0x4150, 1))


def unlink(mu):
    log(mu, struct.pack("<H", reg(mu, x86.UC_X86_REG_RCX) & 0xFFFF))


FAKES = {
    "SEH_LocalizeTextMessage": localize,
    "ReplaceDirective": replace_directive,
    "Con_OneTimeInit": lambda mu: None,
    "store_CL_ConsolePrint_AddLine": lambda mu: 1,
    "CG_ConfigStringModified": lambda mu: None,
    "CG_AddToTeamChat": lambda mu: None,
    "CG_MapRestart": lambda mu: None,
    "CG_MenuShowNotify": lambda mu: None,
    "CG_SetClientDvarFromServer": lambda mu: None,
    "CG_ScrCamera": lambda mu: None,
    "store_UI_OpenInGameMenu": lambda mu: None,
    "CG_SndEntHandle": lambda mu: 0x5000 + (reg(mu, x86.UC_X86_REG_RDX) & 0xFFF),
    "CG_PlaySound": lambda mu: None,
    "SND_GetNewCommand": lambda mu: F["command"],
    "SND_CommandPush": lambda mu: None,
    "CG_Blur": lambda mu: None,
    "CG_ClearBurn": lambda mu: None,
    "CG_ClearElectrified": lambda mu: None,
    "CG_SetupFlameFX": lambda mu: None,
    "CG_SetupElectrifiedFX": lambda mu: None,
    "CG_GetDefaultFovForView": lambda mu: F["fov"],
    "Dvar_SetFloatFromSource": lambda mu: None,
    "CG_VisionSetStartLerp_To": lambda mu: 1,
    "CG_SelectWeaponIndex": lambda mu: None,
    "CG_SetEquippedOffHand": lambda mu: None,
    "UI_CloseFocusedMenu": close_focused,
    "UI_CloseInGameMenu": lambda mu: None,
    "store_LUI_OpenScriptMenu": lambda mu: None,
    "DynEntCl_EventNeedsProcessed": lambda mu: F["needed"],
    "DynEntCl_Unlink": unlink,
    "DynEntCl_TurnOffLight": lambda mu: None,
    "DynEntPieces_SpawnPiece": lambda mu: (log_vec(9)(4)(mu), log_vec(3)(5, 6)(mu)) and None,  # axis, hit
    "FX_PlayOrientedEffect": log_vec(9)(4),
    "store_Live_GiveAchievement": lambda mu: None,
    "League_ApplyOutcome": lambda mu: 1,
    "LiveStats_SetCheckSumFromServer": lambda mu: None,
    "LiveStats_CompareStatsVsStableBuffer": lambda mu: 1,
    "LiveStats_SetStatChangedInternal": stats_internal,
    "LiveStorage_StatsReadyToWrite": lambda mu: F["ready"],
    "LiveStorage_WritePlayerStats": lambda mu: None,
    "LiveTracker_WriteForAllLocalUsers": lambda mu: 1,
    "dwGetTwitchService": lambda mu: OBJECTS + 0x48000,
    "bdLobbyService_getStatus": lambda mu: F["lobby"],
    "Scr_ClearOutParams": lambda mu: None,
    "Scr_AddString": lambda mu: None,
    "Scr_ExecThread": lambda mu: 0x1234,
    "Scr_FreeThread": lambda mu: None,
    "SL_GetStringOfSize": lambda mu: 0x77,
    "Cbuf_AddText": lambda mu: None,
    "Com_Error": lambda mu: None,
}
# one letter per argument (x: not passed by the Store, or a pointer into the caller's stack)
OBSERVE = {
    "SEH_LocalizeTextMessage": "ssi",
    "ReplaceDirective": "ixxs",
    "Con_OneTimeInit": "",
    "store_CL_ConsolePrint_AddLine": "iisii",
    "CG_ConfigStringModified": "i",
    "CG_AddToTeamChat": "xs",
    "CG_MapRestart": "ii",
    "CG_MenuShowNotify": "ii",
    "CG_SetClientDvarFromServer": "qis",
    "CG_ScrCamera": "xi",
    "store_UI_OpenInGameMenu": "i",
    "CG_SndEntHandle": "ii",
    "CG_PlaySound": "iiqibfi",
    "SND_GetNewCommand": "",
    "SND_CommandPush": "q",
    "CG_Blur": "iifii",
    "CG_ClearBurn": "i",
    "CG_ClearElectrified": "i",
    "CG_SetupFlameFX": "xi",
    "CG_SetupElectrifiedFX": "xi",
    "CG_GetDefaultFovForView": "x",
    "Dvar_SetFloatFromSource": "qfi",
    "CG_VisionSetStartLerp_To": "xiisi",
    "CG_SelectWeaponIndex": "iqi",
    "CG_SetEquippedOffHand": "ii",
    "UI_CloseFocusedMenu": "i",
    "UI_CloseInGameMenu": "i",
    "store_LUI_OpenScriptMenu": "isb",
    "DynEntCl_EventNeedsProcessed": "ii",
    "DynEntCl_Unlink": "xi",
    "DynEntCl_TurnOffLight": "q",
    "DynEntPieces_SpawnPiece": "xqqqxxx",
    "FX_PlayOrientedEffect": "xqiqx",
    "store_Live_GiveAchievement": "s",
    "League_ApplyOutcome": "iii",
    "LiveStats_SetCheckSumFromServer": "s",
    "LiveStats_CompareStatsVsStableBuffer": "ib",
    "LiveStats_SetStatChangedInternal": "ixii",
    "LiveStorage_StatsReadyToWrite": "i",
    "LiveStorage_WritePlayerStats": "i",
    "LiveTracker_WriteForAllLocalUsers": "ix",
    "dwGetTwitchService": "i",
    "bdLobbyService_getStatus": "q",
    "Scr_ClearOutParams": "i",
    "Scr_AddString": "is",
    "Scr_ExecThread": "iqi",
    "Scr_FreeThread": "ii",
    "SL_GetStringOfSize": "sii",
    "Cbuf_AddText": "is",
    "Com_Error": "is",
}


def atof_model(m, mu):
    """UCRT atof on the decimal forms the tests send (a sign, digits, a point, an exponent)"""
    s = bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RCX), 64)).split(b"\0")[0].decode("latin-1").lstrip(" \t\n")
    hit = re.match(r"[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?", s)
    value = float(hit.group(0)) if hit else 0.0
    mu.reg_write(x86.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", value))[0])


def crit(m, mu):
    m.observed.append(("critsect", mu.reg_read(x86.UC_X86_REG_RCX)))


IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (atof_model, 1),
           "kernel32.dll!GetCurrentThreadId": (lambda m, mu: mu.reg_write(x86.UC_X86_REG_RAX, 0x1F00), 0),
           "kernel32.dll!EnterCriticalSection": (crit, 1), "kernel32.dll!LeaveCriticalSection": (crit, 1)}


# ---- the state a command runs on --------------------------------------------------------------------------------
def setup_for(build, args, cfg):
    a = A[build]

    def setup(m):
        F.update(log=0, ui=a["ui"], needed=cfg.get("needed", 1), command=cfg.get("command", COMMAND),
                 fov=cfg.get("fov", 65.0), ready=cfg.get("ready", 1), lobby=cfg.get("lobby", 2))
        r = random.Random(cfg["seed"])
        m.write(TLS_BLOCK + 0xB0, struct.pack("<Q", VALUES))
        m.write(VALUES, struct.pack("<QQQQQ", 0, VA_INFO, 0, 0, CMDARGS))
        # the command line
        at, ptrs = STRINGS, []
        for s in args:
            if s is None:
                ptrs.append(0)
                continue
            m.write(at, s.encode("latin-1") + b"\0")
            ptrs.append(at)
            at += len(s) + 1
        m.write(ARGV, struct.pack(f"<{len(ptrs)}Q", *ptrs) if ptrs else b"")
        m.u32(CMDARGS, 0)
        m.u32(CMDARGS + 0xA8, cfg.get("argc", len(args)))
        m.write(CMDARGS + 0xC8, struct.pack("<Q", ARGV))
        # cgArray, its snapshot and the fields the inlined handlers read
        m.write(a["cg"], struct.pack("<Q", CG))
        m.write(CG + 0x30, struct.pack("<Q", SNAP))
        m.u32(CG + 0x4808C, cfg.get("time", 51000))
        m.u32(SNAP + 0x10 + 0x1A0, cfg.get("clientNum", 3))
        for i, w in enumerate(cfg.get("held", [])):
            m.u32(SNAP + 0x10 + 0x248 + 0x1C * i, w)
        m.write(a["blur"], struct.pack("<ii", cfg.get("blur_priority", r.choice([0, 1, 2])), 1) + bytes(0x14))
        # the console, the UI and the local client's controller
        m.u32(a["con"], cfg.get("con", 1))
        m.u32(a["ui"] + 0x414C, cfg.get("menu_type", 7))
        m.write(a["ui"] + 0x4150, bytes([cfg.get("allow", 0)]))
        m.write(a["waiting"], b"waitmenu\0")
        m.write(a["games"], struct.pack("<iii", 0, cfg.get("game_lc", 0), cfg.get("controller", 2)))
        m.u32(a["active"], cfg.get("active", 1))
        m.u32(a["mode"], cfg.get("mode", 1))
        for c in range(4):
            m.write(a["users"] + c * 0x1170 - 8, struct.pack("<iii", cfg.get("dw", 6), 0, cfg.get("signin", 2)))
        m.u32(a["snd"], cfg.get("snd", 1))
        # the script VM's client instance: a stack with room, or full
        vm = a["vm"] + 0x4440
        stack = OBJECTS + 0x60000
        m.write(vm, struct.pack("<QQ", 0, stack + 0x400 if not cfg.get("full") else stack))
        m.write(vm + 0x20, struct.pack("<Q", stack))
        m.write(vm + 0x2C, struct.pack("<II", 0, cfg.get("outparams", 0)))
        m.u32(a["varpub"] + 0x78 + 0x20, cfg.get("time_array", 1))
        m.write(a["mp_data"], struct.pack("<7Q", cfg.get("airsupport", 0xA1), 0, 0, 0, 0, cfg.get("activate", 0xE1),
                                          cfg.get("deactivate", 0xE2)))
        m.write(a["data_cb"] + 0x28, struct.pack("<Q", cfg.get("statechange", 0x5C)))
        # dvars: live_statscaching (bool or string), cg_fov (float, int or string)
        m.write(a["statscaching"], struct.pack("<Q", DVARS))
        caching = cfg.get("caching", 1)
        if caching == "s1":
            m.u32(DVARS + 0x18, 8)  # DVAR_TYPE_STRING
            m.write(DVARS + 0x20, struct.pack("<Q", DVARS + 0x200))
            m.write(DVARS + 0x200, b"1\0")
        else:
            m.u32(DVARS + 0x18, 1)  # DVAR_TYPE_BOOL
            m.write(DVARS + 0x20, bytes([caching]))
        fov = cfg.get("fov_dvar", ("f", 65.0))
        if fov is None:
            m.write(a["fov"], struct.pack("<Q", 0))
        else:
            m.write(a["fov"], struct.pack("<Q", DVARS + 0x100))
            kind, v = fov
            if kind == "f":
                m.u32(DVARS + 0x118, 2)
                m.write(DVARS + 0x120, struct.pack("<f", v))
            elif kind == "i":
                m.u32(DVARS + 0x118, 6)
                m.u32(DVARS + 0x120, v)
            else:
                m.u32(DVARS + 0x118, 8)
                m.write(DVARS + 0x120, struct.pack("<Q", DVARS + 0x300))
                m.write(DVARS + 0x300, v.encode() + b"\0")
        # the cached stats of the controller
        m.u32(a["cache"] + cfg.get("controller", 2) * 0x1104 + 0x1100, cfg.get("cached", 0))
        for i in range(cfg.get("cached", 0)):
            e = a["cache"] + cfg.get("controller", 2) * 0x1104 + 0x44 * i
            m.write(e, bytes([(i * 13 + k) & 0xFF for k in range(8)]))
            m.u32(e + 0x40, 8)
        # the config strings the menus and client systems name
        data = 0
        for index, s in cfg.get("configs", {}).items():
            m.u32(a["offsets"] + 4 * index, data)
            m.write(a["data"] + data, s.encode() + b"\0")
            data += len(s) + 1
        # dynents: DYN_COUNT per draw type (dynEntCount at cm+0x1B2 bounds the enhanced build's '7')
        for t in range(2):
            m.write(a["cm"] + 0x1B2 + 2 * t, struct.pack("<H", cfg.get("dyn_count", DYN_COUNT)))
            m.write(a["cm"] + 0x1C0 + 8 * t, struct.pack("<Q", DEFS + 0x4000 * t))
            m.write(a["cm"] + 0x1D0 + 8 * t, struct.pack("<Q", POSES + 0x1000 * t))
            m.write(a["cm"] + 0x1E0 + 8 * t, struct.pack("<Q", CLIENTS + 0x1000 * t))
            for i in range(DYN_COUNT):
                d = DEFS + 0x4000 * t + 0x70 * i
                fx, pieces, sound = cfg.get("dyn", (0xF0, 1, 0x50))
                m.write(d + 0x38, struct.pack("<QIIQ", fx and (OBJECTS + 0x4A000 + fx), sound, 0,
                                              (PIECES + 0x100 * pieces) if pieces else 0))
                m.write(CLIENTS + 0x1000 * t + 0x18 * i, struct.pack("<QH", 0x99, 0x7 + i))
                q = r.random()
                m.write(POSES + 0x1000 * t + 0x20 * i,
                        struct.pack("<8f", q, 0.5, (1 - q * q - 0.25) ** 0.5 if q * q < 0.75 else 0.0, 0.0,
                                    10.0 + i, -4.0, 2.5 * t, 1.0))
        for p in range(1, 4):  # piece lists 1..3, of p pieces
            m.write(PIECES + 0x100 * p, struct.pack("<QiiQ", 0, p, 0, PIECES + 0x100 * p + 0x20))
            for k in range(p):
                m.write(PIECES + 0x100 * p + 0x20 + 0x18 * k, struct.pack("<Q3f", OBJECTS + 0x4B000 + k, k, 1.0, -k))
        # weapon variants: index 5 an offhand, 6 not, 7 none loaded
        m.write(a["variants"] + 8 * 5, struct.pack("<QQ", VARIANTS, VARIANTS + 0x100))
        m.write(VARIANTS + 0x10, struct.pack("<Q", VARIANTS + 0x1000))
        m.write(VARIANTS + 0x110, struct.pack("<Q", VARIANTS + 0x2000))
        m.u32(VARIANTS + 0x1000 + 0x7C, 2)
        m.u32(VARIANTS + 0x2000 + 0x7C, 0)
    return setup


def inputs(build):
    rng = random.Random(0xC0DE)
    out = []

    def case(*args, **cfg):
        cfg.setdefault("seed", len(out))
        out.append({"args": [cfg.pop("lc", 0)], "setup": setup_for(build, list(args), cfg)})

    case()                                        # no command at all
    case("")
    case("Z", "1")                                # letters the switch doesn't handle
    case("~", "1")
    case("!", "1")
    case("#", "MP_ACHIEVEMENT_1")
    case("#")
    # blur: cleared, set, negative times
    case("(", "0", "0", "0", "0")
    case("(", "0", "-1.5", "0", "0")
    case("(", "0", "0", "1", "0")
    case("(", "0", "0", "0", "2")
    case("(", "250", "3.5", "1", "1")
    case("(", "-5", "2", "0", "1")
    case("(")
    # hud messages: localized, directives, too long, durations
    for letter in ")<;":
        case(letter, "hello [{+attack}] there")
        case(letter, "plain", con=0)
        case(letter, "x" * 300)
        case(letter, "a[{b}]c[{d}]e", "1500")
        case(letter)
    case(")", "msg", "2500")
    case(")", "msg", "-1")
    # chat
    for letter in "+j":
        case(letter, "hi \x19there\x19")
        case(letter, "y" * 200)
        case(letter, "null")
        case(letter, "\x19\x19")
        case(letter)
    # client system state
    case("0", "3", "s\\on!off!x\\n\\name", configs={1003: "n\\clientsys\\x\\1"})
    case("0", "0", "s\\a!b", configs={1000: "x\\1"})
    case("0", "5", "n\\nostate", configs={1005: "n\\five"})
    case("0", "3", "s\\x", configs={1003: "n\\y"}, statechange=0)
    case("0", "3", "s\\x", configs={1003: "n\\y"}, time_array=0)
    case("0", "3", "s\\x", configs={1003: "n\\y"}, outparams=2)
    case("2")
    # dynent destroyed: with and without fx, pieces and sound, local client active or not
    for dyn in ((0xF0, 1, 0x50), (0, 0, 0), (0xF0, 0, 0), (0, 2, 0), (0, 0, 0x77), (0xF0, 3, 0x51)):
        for active in (0, 1):
            case("7", str(rng.randrange(DYN_COUNT)), str(rng.randrange(2)), "1.5", "-2", "3e1", "0.25", "-.5", "8",
                 dyn=dyn, active=active)
    case("7", "65538", "1", "0", "0", "0", "0", "0", "0")   # an id over 16 bits: its low 16 (2)
    case("7", "3", "0", "1", "2", "3", needed=0)
    case("7", "1", "1")                                     # the floats missing: 0
    # exploders
    for n in ("4", "-4", "0"):
        case(":", n)
    case(":", "4", lc=1)
    case(":", "4", activate=0)
    case(":", "4", deactivate=0)
    case("?", "3")
    case("?", "12")
    case("@")
    # sounds
    case("B", "77")
    case("B", "77", "extra")
    case("B")
    case("C", "88")
    case("C", "0")
    case("C", "88", snd=0)
    case("C", "88", command=0)
    case("C")
    case("D")
    case("J")
    case("U")
    # the script menus
    for menu_type in (7, 8):
        for allow in (0, 1):
            case("M", menu_type=menu_type, allow=allow)
    case("N", "3", configs={0x80A + 3: "class_menu"})
    case("N", "3", "1", configs={0x80A + 3: "class_menu"})
    case("N", "3", "", configs={0x80A + 3: "class_menu"})
    case("N", "3", None, argc=3, configs={0x80A + 3: "class_menu"})
    case("N", "31", configs={0x80A + 31: "last"})
    case("N", "4", configs={0x80A + 4: ""})
    case("N", "32")
    case("N", "-1")
    # the timeout message, in each game mode
    for mode in (0, 1, 0x40, 0x41, 2):
        case("O", "MP_TIMEOUT", "TO", mode=mode)
        case("O", "MP_TIMEOUT", "to", mode=mode)
    case("O", "MP_TIMEOUT", "TOO", mode=1)
    case("O", "MP_TIMEOUT", None, argc=3, mode=1)
    case("O", "MP_TIMEOUT")
    # airsupport
    case("V", "10.5", "-20", "300", "90", "napalm", "allies", "axis", "7", "left", "42000", "800")
    case("V", "1", "2", "3", "4", "", "", "", "5", "", "6", "7")
    case("V", "1", "2", "3", "4", "a", "b", "c", "5", "d", "6", "7", airsupport=0)
    case("V", "1", "2")
    case("V", "1", "2", "3", "4", None, None, None, "8", None, "10", "11")
    # burn, electrified, the script camera
    for letter in "WY":
        case(letter, "1500")
        case(letter, "0")
        case(letter, "-200")
        case(letter)
    for mode in ("0", "2", "4", "33"):
        case("X", mode)
    # offhands: none, an offhand, not an offhand, attachments over none
    case("\\", "0")
    case("\\", "5")
    case("\\", str(5 | (3 << 8)))
    case("\\", "6")
    case("\\", "256")
    # a dvar from the server
    case("^", "5", "70")
    case("^", "x" * 200, "1")
    case("^", "12")
    case("_", "1", "3", controller=0)
    case("_", "2", "-1", controller=3, game_lc=1)
    case("c", "1", "2", "3", "4", "5", "6")
    case("d", "300", "2.5", blur_priority=0)
    case("d", "300", "2.5", blur_priority=1)
    case("d", "300", "2.5", blur_priority=2)
    case("d")
    # stats: cached (flushed when isMoreComing is 0) and not, decoded with '=' escapes, overflowing 64
    for caching in (1, 0, "s1"):
        case("e", "1", "yJKL=}MN", caching=caching)
        case("e", "0", "yJKL", caching=caching, cached=3)
        case("e", "0", "y" + "Z" * 70, caching=caching)
        case("e", "0", "y" + "Z" * 64, caching=caching)
        case("e", "0", "", caching=caching)
        case("e", "1", "y==A", caching=caching)
    case("e", "1", "yQ", cached=64)
    case("f", "abcdef0123")
    # held weapons
    case("h", "5", held=[3, 5, 9])
    case("h", "5", held=[3, 9])
    case("h", "0", held=[0])
    case("h", str(5 | (1 << 8)), held=[5 | (1 << 8)])
    case("h", "256", held=[256])
    for team in ("0", "3", "9"):
        case("i", team, "75")
    case("i", "2")
    # stats upload
    for letter in "mn":
        case(letter)
        case(letter, signin=1)
        case(letter, signin=0)
        case(letter, dw=5)
        case(letter, lobby=1)
        case(letter, ready=0)
    case("o", "mp_vision", "1500")
    case("o")
    for count in ("0", "-3", "4"):
        case("p", count)
    case("r", "65537")
    case("r", "6")
    for fov_dvar, value in ((("f", 65.0), 65.0), (("f", 65.0), 80.0), (("i", 80), 80.0), (("s", "72.5"), 72.5),
                            (("s", "x"), 72.5), (None, 0.0), (None, 65.0)):
        case("s", fov_dvar=fov_dvar, fov=value)
    # too few arguments for each handler that parses its own
    for letter in "7^_c0V":
        case(letter)
    for caching in (1, 0):
        case("e", caching=caching)
    case("0", "3", configs={1003: "n\\y"})
    case("^", None, "1")
    case(")", "msg", "2500", con=0)
    for letter in "emn":        # the local client's record names another client: no controller
        case(letter, "1", "yJK", caching=0, game_lc=1)
    return out


CASES = [{"name": "CG_DeployServerCommand", "ret": "void", "builds": BUILDS, "inputs": [], "imports": IMPORTS,
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
