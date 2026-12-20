"""client/cl_parse.cpp: CL_ParseGamestate (Store MP 1401BA390).

The whole gamestate parser is compared on messages built by `gamestate_message`: the checksum section, the command
loop (config strings, baseline, visibility, unknown), the 0x0e tail (client number, dynent, destructible list, rope
constraints, glass read, System Link challenge response, gametype settings, Lua checksum, migration restore,
faction colors, cl_paused).  Every helper the body calls is faked (and mostly observed), so a wrong argument, call
order, read count, skipped byte or inlined check shows as a difference.  `MSG_ReadLong`/`MSG_ReadShort`/`MSG_ReadBit`/
`MSG_ReadBits`/`MSG_ReadInt64`/`MSG_ReadString` are the exe's own, as are atoi/memset/memcpy; sscanf is observed (its
UCRT formatter is not modelled, so it returns 0 and writes nothing).

All valid lists stay inside the arrays: the destructible entry count is <= 32 with at most 32 health values,
and at most 32 bytes of input; the attacks are in tests/enhanced/test_cl_parse_gamestate.py.
"""
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH, INT_REGS64
from store_globals import at, store_build
from test_partyhost import common_setup

BUILD = store_build()
BUILDS = [BUILD]

CLIENTS = OBJECTS
CG = OBJECTS + 0x90000
CONN = OBJECTS + 0x100000
DVARS = OBJECTS + 0x130000
DVAR_STRINGS = OBJECTS + 0x150000
GLASSES = OBJECTS + 0x140000
CONSTRAINTS = OBJECTS + 0x160000
FACTION_NAMES = SCRATCH + 0x50000
MSG = OBJECTS + 0x8B000  # clear of clientActive_t (the 0x8a3a8-byte clear ends at +0x8a400)
DATA = SCRATCH + 0x40000
BSP_LOCAL = 0x13572468

DVAR_ADDR = {
    "splitscreen": at(0x140E62688),
    "bspmismatch": at(0x140E62680),
    "paused": at(0x141F04888),
    "sv_running": at(0x141F048F0),
    "lui": at(0x141F037A8),
    "lan": at(0x142581728),
}
DVAR_SLOTS = {name: i for i, name in enumerate(DVAR_ADDR)}

STATE = {}


def _a64(mu, i):
    if i < 4:
        return mu.reg_read(INT_REGS64[i])
    sp = mu.reg_read(x86.UC_X86_REG_RSP)
    return struct.unpack("<Q", bytes(mu.mem_read(sp + 8 + 8 * i, 8)))[0]


def _cstr(mu, va):
    out = bytearray()
    for k in range(256):
        b = bytes(mu.mem_read(va + k, 1))[0]
        if b == 0:
            break
        out.append(b)
    return out.decode("latin1")


# Fakes. They observe their arguments through OBSERVE below; the two that return values are configured by STATE/setup.

def fake_faction_for_team(mu):
    team = _a64(mu, 0) & 0xFFFFFFFF
    return FACTION_NAMES + team * 8


def fake_faction_color(mu):
    name = _a64(mu, 0)
    color = _a64(mu, 1)
    if FACTION_NAMES <= name < FACTION_NAMES + 10 * 8:
        idx = (name - FACTION_NAMES) // 8
    else:
        idx = 0
    mu.mem_write(color, struct.pack("<ffff", idx * 0.25, idx * 0.5, idx * 0.75, 1.0))
    return 0 if idx in (3, 7) else 1


def fake_ccs_get_checksum(mu):
    return BSP_LOCAL


def fake_gametype_read(mu):
    return 1 if STATE.get("gametype_ok", True) else 0


def fake_none(mu):
    return None


def fake_zero(mu):
    return 0


def fast_memset(m, mu):
    """The 0x8a3a8-byte clear of clients is too big for the harness's per-byte journal loop; both sides go through
    the same import model, so clearing without journaling the zeros does not hide any nonzero write."""
    dst = _a64(mu, 0)
    c = _a64(mu, 1) & 0xFF
    n = _a64(mu, 2) & 0xFFFFFFFF
    data = bytes([c]) * n
    if n <= 0x2000:
        m._emulated_write(dst, data)
    else:
        mu.mem_write(dst, data)
    mu.reg_write(x86.UC_X86_REG_RAX, dst)


def noop_vsscanf(m, mu):
    # The UCRT scanf formatter is not modelled: return 0 without writing the three floats. The sscanf arguments
    # (string, format and the mapCenter target pointers) are observed above, so the call itself is still checked.
    mu.reg_write(x86.UC_X86_REG_RAX, 0)


IMPORTS = {
    "vcruntime140.dll!memset": (fast_memset, 3),
    "api-ms-win-crt-stdio-l1-1-0.dll!__stdio_common_vsscanf": (noop_vsscanf, 0),
}

FAKES = {
    "Con_Close": fake_none,
    "CL_ParseConfigStrings_Internal": fake_none,
    "R_BeginRemoteScreenUpdate": fake_none,
    "R_EndRemoteScreenUpdate": fake_none,
    "Sys_SyncDatabase": fake_none,
    "Sys_GumpLoaded": fake_none,
    "CL_SystemInfoChanged": fake_none,
    "CL_DownloadsComplete": fake_none,
    "DynEnt_ReadGameState": fake_none,
    "MSG_ReadDeltaEntity": fake_zero,
    "CreateRopes": fake_none,
    "GlassesClient_ParseSnapshot": fake_none,
    "Com_GametypeSettings_Read": fake_gametype_read,
    "CL_AddReliableCommand": fake_none,
    "CL_WritePacket": fake_none,
    "Com_Error": fake_none,
    "Dvar_SetIntFromSource": fake_none,
    "CCS_GetChecksum": fake_ccs_get_checksum,
    "CCS_LoadConstantConfigStrings": fake_none,
    "BG_GetFactionForTeam": fake_faction_for_team,
    "BG_GetFactionColor": fake_faction_color,
}

OBSERVE = {
    "Con_Close": "i",
    "CL_ParseConfigStrings_Internal": "iqx",
    "sscanf": "ssqqq",
    "R_BeginRemoteScreenUpdate": "",
    "R_EndRemoteScreenUpdate": "",
    "Sys_SyncDatabase": "",
    "Sys_GumpLoaded": "",
    "CL_SystemInfoChanged": "",
    "CL_DownloadsComplete": "i",
    "DynEnt_ReadGameState": "qi",
    "MSG_ReadDeltaEntity": "qixqi",
    "CreateRopes": "i",
    "GlassesClient_ParseSnapshot": "iiqb",
    "Com_GametypeSettings_Read": "q",
    "CL_AddReliableCommand": "is",
    "CL_WritePacket": "i",
    "Com_Error": "is",
    "Dvar_SetIntFromSource": "qii",
    "CCS_GetChecksum": "",
    "CCS_LoadConstantConfigStrings": "s",
    "BG_GetFactionForTeam": "is",
    "BG_GetFactionColor": "sx",
    "MSG_ReadString": "qxi",
}


def write_dvar(w, name, spec):
    global_addr = DVAR_ADDR[name]
    slot = DVAR_SLOTS[name]
    if spec is None:
        w.ptr(global_addr, 0)
        return
    kind, value = spec
    ptr = DVARS + slot * 0x80
    w.write(ptr, bytes(0x60))
    if kind == "bool":
        w.u32(ptr + 0x18, 1)
        w.u8(ptr + 0x20, 1 if value else 0)
    else:
        w.u32(ptr + 0x18, 6)
        s = DVAR_STRINGS + slot * 0x20
        w.write(s, value.encode("latin1") + b"\0")
        w.ptr(ptr + 0x20, s)
    w.ptr(global_addr, ptr)


def write_msg(w, data):
    """msg_t at T.MSG over data at T.DATA (the Store's 0x38-byte layout: data and splitData widen)."""
    w.write(DATA, data)
    w.write(MSG, struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, len(data), len(data), 0, 0, 0, 0, 0, 0))


def _cstr_bytes(s):
    return s if isinstance(s, bytes) else s.encode("latin1")


def bits_lsb(bits):
    out = bytearray((len(bits) + 7) // 8)
    for i, b in enumerate(bits):
        out[i // 8] |= (b & 1) << (i & 7)
    return bytes(out)


def command_bytes(commands):
    out = bytearray()
    for c in commands:
        kind = c["kind"]
        if kind == "config":
            out += b"\x02"
        elif kind == "visibility":
            out += b"\x03" + struct.pack("<i", c.get("value", 0))
        elif kind == "baseline":
            mode = c["mode"]
            if mode == "increment":
                out += b"\x04" + bits_lsb([1])
            elif mode == "delta":
                out += b"\x04" + bits_lsb([0, 0] + [(c["value"] >> i) & 1 for i in range(4)])
            elif mode == "absolute":
                out += b"\x04" + bits_lsb([0, 1] + [(c["value"] >> i) & 1 for i in range(10)])
        elif kind == "raw":
            out += bytes([c["byte"]])
        else:
            raise ValueError(kind)
    return bytes(out)


def destructible_bytes(entries):
    out = bytearray()
    for entity_id, health in entries:
        out += struct.pack("<hB", entity_id, len(health))
        for h in health:
            out += struct.pack("<h", h)
    out += struct.pack("<H", 0x3FF)
    return bytes(out)


def rope_bytes(constraints):
    out = bytearray()
    for typ, a1, a2, i1, n1, i2, n2 in constraints:
        if typ == 8:
            if a1 == 2:
                out += struct.pack("<i", n1)
            if a2 == 2:
                out += struct.pack("<i", n2)
    return bytes(out)


def gamestate_message(p):
    out = bytearray()
    out += struct.pack("<i", p.get("server_cmd_seq", 0x11223344))
    out += _cstr_bytes(p.get("mapname", "mp_test")) + b"\0"
    out += _cstr_bytes(p.get("gametype", "tdm")) + b"\0"
    out += struct.pack("<iii", p.get("c0", 1), p.get("c1", 2), p.get("c2", 3))
    if not (p.get("demo_state", 0) == 2 and p.get("demo_version", 0) < 8):
        out += struct.pack("<i", p.get("server_bsp", BSP_LOCAL))
    out += struct.pack("<ii", p.get("clientfield_hash", 0x44), p.get("highest_clientfield", 0x55))
    out += struct.pack("<i", p.get("server_config_checksum", 0))
    out += command_bytes(p.get("commands", []))
    if p.get("stop_after_commands"):
        return bytes(out)
    out += b"\x0e"
    out += struct.pack("<i", p.get("client_num", 0))
    if p.get("stop_after_client_num"):
        return bytes(out)
    out += struct.pack("<i", p.get("checksum_feed", 0x66778899))
    out += bytes([p.get("dynent_marker", 0xA1)])
    out += bytes([p.get("destruct_marker", 0xB2)])
    out += destructible_bytes(p.get("destructibles", []))
    out += bytes([p.get("rope_marker", 0xC3)])
    out += rope_bytes(p.get("constraints", []))
    out += bytes([p.get("glass_marker", 0xD4)])
    out += struct.pack("<Q", p.get("lan_response", 0x1122334455667788))
    out += struct.pack("<I", p.get("lua_checksum", 0x30A5F3) & 0xFFFFFFFF)
    return bytes(out)


def setup_for(p):
    def run(w):
        common_setup(w)
        write_msg(w, gamestate_message(p))

        w.ptr(at(0x140E5CB18), CONN)
        w.ptr(at(0x140E61BF8), CLIENTS)
        w.u32(at(0x140E5CA9C), 1)

        ui = at(0x140E61790)
        w.write(ui, bytes(0x458))
        w.u32(ui + 8, p.get("conn_state", 10))
        w.u32(ui + 0x10, p.get("migration", 0))
        mp = p.get("mp", {})
        if mp:
            off = ui + 0x14
            w.u32(off + 0x00, mp.get("time", 0))
            w.u8(off + 0x04, 1 if mp.get("stanceHeld", 0) else 0)
            w.u32(off + 0x08, mp.get("stance", 0))
            w.u32(off + 0x0C, mp.get("stancePosition", 0))
            w.u32(off + 0x10, mp.get("stanceTime", 0))
            w.u32(off + 0x14, mp.get("weapon", 0))
            w.u32(off + 0x18, mp.get("offhand", 0))
            w.u32(off + 0x1C, mp.get("weaponSelect", 0))
            w.u32(off + 0x20, mp.get("weaponSelectTime", 0))
            w.u32(off + 0x28, mp.get("weaponLatestPrimary", 0))
            w.u32(off + 0x42C, mp.get("holdBreathTime", 0))
            w.u32(off + 0x430, mp.get("holdBreathInTime", 0))
            w.u32(off + 0x434, mp.get("holdBreathDelay", 0))
            w.f32(off + 0x438, float(mp.get("holdBreathFrac", 0)))

        w.u32(at(0x140A53D88), p.get("primary", 0))
        w.u32(at(0x143ED9A14), p.get("session", 0x11))
        w.u32(at(0x143ED8224), p.get("flags_word", 0))

        cgs = at(0x141EF91E0)
        w.write(cgs, bytes(0x18))
        w.u32(cgs + 4, p.get("cgs_local", 0))
        w.u32(cgs + 8, p.get("cgs_controller", 0))

        users = at(0x143051578)
        w.u32(users - 0x1170, 0)
        signin = p.get("signin", [0, 0, 0, 0])
        xuids = p.get("xuids", [0, 0, 0, 0])
        for i in range(4):
            w.u32(users + i * 0x1170, signin[i])
            w.u64(users + i * 0x1170 + 0x1140, xuids[i])

        demo = at(0x1425A3280)
        w.u32(demo + 0x88, p.get("demo_state", 0))
        w.u32(demo + 0x200DC, p.get("demo_version", 0))

        w.ptr(at(0x140E53A20), CG if p.get("cg_array", True) else 0)
        w.ptr(at(0x1425A31B0), GLASSES if p.get("glasses", True) else 0)

        cls = at(0x142CB7C80)
        w.write(cls + 0x188, struct.pack("<fff", 9.0, 8.0, 7.0))
        w.u32(cls + 0x8DA8, 0x3333)
        gs = cls + 0x49814
        w.write(gs + 0x57A8, p.get("config_string", b"7.5 8.5 9.5") + b"\0")
        w.ptr(at(0x144129C70), OBJECTS + 0x1F0000)
        w.u32(at(0x144129C68), p.get("config_table_checksum", 0xAAA))
        w.u32(at(0x141F04864), p.get("frame_number", 0x12345678))

        faction = at(0x143BFAD80)
        w.write(faction, bytes(0x7C))
        if p.get("faction_initialized", False):
            w.u8(faction + 0x78, 1)

        w.write(at(0x142215670), bytes(0x880))
        w.u32(at(0x1421ED620), 0)

        cm = at(0x141EF8680)
        cons = p.get("constraints", [])
        w.u32(cm + 0x220, len(cons))
        w.ptr(cm + 0x228, CONSTRAINTS)
        for i, (typ, a1, a2, i1, n1, i2, n2) in enumerate(cons):
            base = CONSTRAINTS + i * 0xC8
            w.write(base, bytes(0xC8))
            w.u32(base + 0x4, typ)
            w.u32(base + 0x8, a1)
            w.u32(base + 0xC, i1)
            w.u32(base + 0x20, a2)
            w.u32(base + 0x24, i2)

        lan = at(0x14426E180)
        w.write(lan, bytes(0x18))
        if p.get("lan_stored", 0):
            w.u64(lan + 0x10, p["lan_stored"])
        w.u32(at(0x1443C5628), p.get("s_lui", 0xABCDEF01))

        write_dvar(w, "splitscreen", p.get("dvar_splitscreen", ("bool", False)))
        write_dvar(w, "bspmismatch", p.get("dvar_bspmismatch", ("bool", False)))
        write_dvar(w, "paused", p.get("dvar_paused", ("bool", False)))
        write_dvar(w, "sv_running", p.get("dvar_sv_running", ("bool", False)))
        write_dvar(w, "lui", p.get("dvar_lui", None))
        write_dvar(w, "lan", p.get("dvar_lan", None))

        if p.get("migration", 0):
            w.u8(CLIENTS + 0x2BE4, 1 if p.get("saved_stanceHeld", 0) else 0)
            w.u32(CLIENTS + 0x2BE8, p.get("saved_stance", 0))
            w.u32(CLIENTS + 0x2BEC, p.get("saved_stancePosition", 0))
            w.u32(CLIENTS + 0x2BF0, p.get("saved_stanceTime", 0))
            w.u32(CLIENTS + 0x2C00, p.get("saved_offhand", 0) & 0xFFFFFFFF)
            w.u32(CLIENTS + 0x2C04, p.get("saved_weapon", 0) & 0xFFFFFFFF)
            w.u32(CLIENTS + 0x2CB0, p.get("skel_ts", 5) & 0xFFFFFFFF)
            w.u32(CLIENTS + 0x2CB4, 9)
            w.ptr(CLIENTS + 0x42CB8, 0x4141)

        comap = at(0x143FCD390)
        w.write(comap, bytes(0x701 * 2))
        handle = p.get("obj_handle", 0)
        if handle:
            idx = p.get("obj_index", 0)
            w.write(comap + idx * 2, struct.pack("<h", handle))
            obj = at(0x143F85390) + handle * 0x90
            w.write(obj + 0x18, bytes([0x5A]) * 0x48)

        w.write(FACTION_NAMES, b"".join((f"f{i}".encode() + b"\0").ljust(8, b"\0") for i in range(10)))
        STATE["gametype_ok"] = p.get("gametype_ok", True)
    return run


def params():
    c_lan = []
    # no constraints; type 8 with both attach types, one non-rope and attach type 1
    cons0 = []
    cons1 = [
        (8, 2, 2, 0x1111, 0x2222, 0x3333, 0x4444),
        (8, 2, 1, 0x5555, 0x6666, 0x7777, 0x8888),
        (8, 1, 2, 0x9999, 0xAAAA, 0xBBBB, 0xCCCC),
        (7, 2, 2, 0, 0, 0, 0),
    ]

    out = []

    def add(**kw):
        p = dict(kw)
        # message fields that must be present for setup too
        if "mapname" not in p:
            p["mapname"] = "mp_test"
        p.setdefault("server_config_checksum", 0)
        p.setdefault("constraints", [])
        out.append(p)

    # basic full path: all sections, one config command + sscanf, one visibility command, faction init
    add(commands=[{"kind": "config"}, {"kind": "visibility", "value": 0x1234}],
        destructibles=[(1, [10, -20, 300]),(2, [])],
        constraints=cons1, glasses=True, migration=1,
        mp={"time": 0x11223344, "stanceHeld": 1, "stance": 2, "stancePosition": 1, "stanceTime": 0x99,
            "weapon": 0x11, "offhand": 0x22, "weaponSelect": 0x33, "weaponSelectTime": 0x44,
            "weaponLatestPrimary": 0x55, "holdBreathTime": 0x66, "holdBreathInTime": 0x77,
            "holdBreathDelay": 0x88, "holdBreathFrac": 1.5},
        saved_stanceHeld=0, saved_stance=1, saved_stancePosition=0, saved_stanceTime=3,
        skel_ts=-1, obj_handle=2, obj_index=5,
        signin=[2, 0, 0, 0], xuids=[0xAABBCCDD11223344, 0, 0, 0],
        c0=0x101, c1=0x202, c2=0x303, frame_number=0x777)

    # header branches: demo playing with version <8 skips the BSP long; version >=8 reads it
    add(commands=[], demo_state=2, demo_version=7, server_bsp=0xDEADBEEF)
    add(commands=[], demo_state=2, demo_version=8, server_bsp=BSP_LOCAL)
    add(commands=[], demo_state=2, demo_version=8, server_bsp=BSP_LOCAL ^ 1,
        dvar_bspmismatch=("bool", True))
    add(commands=[], demo_state=2, demo_version=8, server_bsp=BSP_LOCAL ^ 1,
        dvar_bspmismatch=("string", "1"))
    add(commands=[], demo_state=2, demo_version=8, server_bsp=BSP_LOCAL ^ 1,
        dvar_bspmismatch=("string", "0"))
    add(commands=[], dvar_bspmismatch=None, server_bsp=BSP_LOCAL ^ 1)
    add(commands=[], dvar_bspmismatch=("bool", False), server_bsp=BSP_LOCAL ^ 1)
    add(commands=[], dvar_bspmismatch=("bool", True), server_bsp=BSP_LOCAL ^ 1)

    # config checksum table: ui_mp/ui_zm clear the table and expect 0; other maps load and compare
    for mapname in ("ui_mp", "ui_zm", "mp_test"):
        for server_cs, table_cs in ((0, 0), (7, 7), (7, 0), (0, 7), (7, 8)):
            add(mapname=mapname, server_config_checksum=server_cs, config_table_checksum=table_cs,
                commands=[])

    # live XUID xor: local client matches controller 0/2; mismatch (controller -1); signInState 0/1
    for cgs_local, cgs_controller, signin, xuids in (
        (0, 0, [2, 0, 0, 0], [0x1122334455667788, 0, 0, 0]),
        (0, 2, [0, 0, 2, 0], [0, 0, 0, 0x99AABBCCDDEEFF00]),
        (1, 0, [1, 1, 1, 1], [0x1, 2, 3, 4]),
        (0, 0, [0, 1, 1, 1], [0xFFFFFFFFFFFFFFFF, 0x2, 0x3, 0x4]),
    ):
        add(commands=[], cgs_local=cgs_local, cgs_controller=cgs_controller, signin=signin,
            xuids=xuids, signin_before_zero=1)

    # guard branch: public online + splitscreen hack + another primary not primed
    guard = dict(session=4, primary=1, conn_state=8,
                 dvar_splitscreen=("bool", True),
                 commands=[], stop_after_commands=True)
    add(**guard)
    add(**{**guard, "session": 12})  # private + online: no guard
    add(**{**guard, "session": 4 | 8})  # private set: no guard
    add(**{**guard, "session": 1 | 4})  # online + offline? still &4 and !&8 -> guard
    add(**{**guard, "dvar_splitscreen": ("bool", False), "mapname": "mp_test"})
    add(**{**guard, "dvar_splitscreen": ("string", "0")})
    add(**{**guard, "dvar_splitscreen": ("string", "1")})
    add(**{**guard, "dvar_splitscreen": None})
    add(**{**guard, "primary": 0})  # primary local client: no guard
    add(**{**guard, "conn_state": 9})  # CA_PRIMED: no guard
    add(**{**guard, "conn_state": 10})  # CA_ACTIVE: no guard

    # commands: config only, visibility only, three baseline encodings, combined
    add(commands=[{"kind": "config"}], config_string=b"1 2 3")
    add(commands=[{"kind": "config"}], config_string=b"123456789 0 0", glasses=False)
    add(commands=[{"kind": "visibility", "value": 0}])
    for mode, value in (("increment", 0), ("delta", 0), ("delta", 5), ("delta", 15),
                        ("absolute", 0), ("absolute", 7), ("absolute", 1023)):
        add(commands=[{"kind": "baseline", "mode": mode, "value": value}],
            destructibles=[(3, [1, 2])])
    add(commands=[{"kind": "config"}, {"kind": "baseline", "mode": "absolute", "value": 1023},
                  {"kind": "visibility", "value": 0x55}],
        destructibles=[(0x7FFF, [0, 1, 2, 3, 4, 5])])
    # two config commands exercise sscanf repeated / string pointer each time
    add(commands=[{"kind": "config"}, {"kind": "config"}], config_string=b"0 0 0")

    # destructible list shapes within bounds
    add(commands=[], destructibles=[])
    add(commands=[], destructibles=[(1, [])])
    add(commands=[], destructibles=[(0, [])] * 32)
    add(commands=[], destructibles=[(i, [i, -i]) for i in range(16)])
    add(commands=[], destructibles=[(0x1234, list(range(32)))])
    add(commands=[], destructibles=[(0x7FFF, [-32768, 32767, 0, -1])])

    # rope constraints shapes
    add(commands=[], constraints=[])
    add(commands=[], constraints=[(8, 2, 2, 1, 0x1234, 2, 0x5678)])
    add(commands=[], constraints=[(8, 1, 1, 1, 2, 3, 4), (7, 2, 2, 1, 2, 3, 4),
                                 (8, 2, 2, 1, -5, 2, -6)])
    add(commands=[], constraints=[(8, 1, 2, 0x11111111, 0x22222222, 0x33333333, -1)])

    # glasses pointer null / non-null
    add(commands=[], glasses=False)
    add(commands=[], glasses=True)

    # gametype settings ok/failure, lua checksum bypasses/failures
    add(commands=[], gametype_ok=False)
    add(commands=[], gametype_ok=False, lua_checksum=0x11111111)
    add(commands=[], lua_checksum=0xABCDEF01, dvar_lui=("bool", True))
    add(commands=[], lua_checksum=0x30A5F3, dvar_lui=("bool", True))
    add(commands=[], lua_checksum=0xABCDEF02, dvar_lui=("bool", True))
    add(commands=[], lua_checksum=0xABCDEF02, dvar_lui=("bool", True), flags_word=0x20)
    add(commands=[], lua_checksum=0xABCDEF02, dvar_lui=("string", "0"))
    add(commands=[], lua_checksum=0xABCDEF02, dvar_lui=("string", "1"))
    add(commands=[], lua_checksum=0xABCDEF02, dvar_lui=("string", "0"), flags_word=0)
    add(commands=[], lua_checksum=0x30A5F3, dvar_lui=("string", "1"))
    add(commands=[], lua_checksum=0xABCDEF01, dvar_lui=None)

    # System Link challenge response: lan checks off / on, response 0->set, match, mismatch,
    # sv_running skip, areWeHost skip
    add(commands=[], session=2, lan_response=0x1111, lan_stored=0, dvar_lan=("bool", True))
    add(commands=[], session=2, lan_response=0x1111, lan_stored=0x1111, dvar_lan=("bool", True))
    add(commands=[], session=2, lan_response=0x2222, lan_stored=0x1111, dvar_lan=("bool", True))
    add(commands=[], session=2, lan_response=0x2222, lan_stored=0x1111,
        dvar_lan=("string", "1"))
    add(commands=[], session=2, lan_response=0x2222, lan_stored=0x1111, dvar_lan=("bool", False))
    add(commands=[], session=2, lan_response=0x2222, lan_stored=0x1111, dvar_lan=None)
    add(commands=[], session=0, lan_response=0x2222, lan_stored=0x1111, dvar_lan=("bool", True))
    add(commands=[], session=2, lan_response=0x2222, lan_stored=0x1111, dvar_lan=("bool", True),
        dvar_sv_running=("bool", True))
    add(commands=[], session=2, lan_response=0x2222, lan_stored=0x1111, dvar_lan=("bool", True),
        dvar_sv_running=("bool", False))

    # migration restore: inactive / active; saved fields differ from migrationPers
    add(commands=[], migration=0, signin=[1, 0, 0, 0])
    add(commands=[], migration=1, mp={"time": 1, "stanceHeld": 1, "stance": 2, "stancePosition": 1,
                                      "stanceTime": 0x1234, "weapon": 0xAA, "offhand": 0xBB,
                                      "weaponSelect": 0xCC, "weaponSelectTime": 0xDD,
                                      "weaponLatestPrimary": 0xEE, "holdBreathTime": 0x10,
                                      "holdBreathInTime": 0x20, "holdBreathDelay": 0x30,
                                      "holdBreathFrac": 2.25},
        saved_stanceHeld=0, saved_stance=1, saved_stancePosition=0, saved_stanceTime=9,
        saved_offhand=0x111, saved_weapon=0x222, skel_ts=5)
    add(commands=[], migration=1, skel_ts=-1, mp={"time": 3, "holdBreathFrac": -1.0})

    # faction initialized skips the table; false colors leave zero for teams 3 and 7
    add(commands=[], faction_initialized=True)
    add(commands=[], faction_initialized=False, mapname="mp_faction_test")
    add(commands=[], faction_initialized=False, mapname="ui_mp", session=0)
    add(commands=[], faction_initialized=False, mapname="ui_zm")

    # invalid / unknown / truncated messages
    add(commands=[{"kind": "raw", "byte": 0x05}], stop_after_commands=True)
    add(commands=[{"kind": "raw", "byte": 0xFF}], stop_after_commands=True)
    add(commands=[], stop_after_commands=True)  # no 0x0e
    add(commands=[], stop_after_client_num=True, client_num=18)  # bad client
    add(commands=[], stop_after_client_num=True, client_num=-1)

    return out


INPUTS = [{"args": [0, MSG], "setup": setup_for(p)} for p in params()]

CASES = [{
    "name": "CL_ParseGamestate",
    "ret": "void",
    "builds": BUILDS,
    "inputs": INPUTS,
    "imports": IMPORTS,
    "fakes": FAKES,
    "observe": OBSERVE,
}]
