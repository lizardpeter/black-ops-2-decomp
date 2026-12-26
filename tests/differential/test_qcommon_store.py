"""qcommon/ (cmd.cpp, cm_load.cpp, com_gametypesettings.cpp, common.cpp, graph.cpp, sv_msg_write.cpp, ...), universal/
(q_parse.cpp, dvar.cpp, curve.cpp, com_utf.cpp, ...) and xanim/ in the Store, with auto() (its docstring has the method).
party() and its command line are test_party_store.py's.
"""
import random
import struct

import test_client_party_store as K
import test_client_store as C
import test_demo_server_store as D
import test_party_store as P
from auto import POOL
from harness import OBJECTS, TLS_BLOCK

S, reg, one = P.S, C.reg, K.one
some = lambda *values: lambda mu: S["rnd"].choice(values)
A = OBJECTS + 0x140000  # what a case makes for itself


def crt(name, letters, result):
    """An import that is only logged with its arguments (i an int, s a text, x one that isn't compared)."""
    def model(m, mu):
        regs = [reg(mu, r) for r in ("RCX", "RDX", "R8", "R9")]
        m.observed.append((name, *(v & 0xFFFFFFFF if c == "i" else m.read_cstr(v) for c, v in zip(letters, regs) if c != "x")))
        mu.reg_write(C.X.UC_X86_REG_RAX, result(m, *regs))
    return model


def crt_float(m, mu):
    """atof"""
    text = m.read_cstr(reg(mu, "RCX")).decode()
    try:
        value = float(text)
    except ValueError:
        value = 0.0
    mu.reg_write(C.X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", value))[0])


def compared(m, a, b, n, _):
    """strncmp"""
    a, b = m.read_cstr(a)[:n], m.read_cstr(b)[:n]
    return 0 if a == b else 1


P.IMPORTS.update({
    "kernel32.dll!EnterCriticalSection": (crt("enter", "", lambda m, *a: 0), 0),
    "kernel32.dll!LeaveCriticalSection": (crt("leave", "", lambda m, *a: 0), 0),
    "api-ms-win-crt-string-l1-1-0.dll!isalnum": (crt("isalnum", "x", lambda m, c, *a: 4 if chr(c & 0xFF).isalnum() and c < 128 else 0), 0),
    "api-ms-win-crt-string-l1-1-0.dll!strncmp": (crt("strncmp", "xx", compared), 0),
    "api-ms-win-crt-convert-l1-1-0.dll!atof": (crt_float, 0),
})


def text_buffer(var, size):
    def more(w, rnd):
        waiting = rnd.choice((b"", b"map mp_raid\n", b'say "a;b";god\r\nquit', b"x" * (size - 20), b"y" * (size - 1), b"one;two\nthree",
                              b'"' + b"z" * 4094 + b"\n;end" if size > 5000 else b"set a 1"))
        w.write(A, waiting + b"\xcc" * 0x40)
        w.write(var, struct.pack("<Qii", A, size, len(waiting)))
        S["text"], S["at"] = waiting, 0
    return more


def waited(mu):
    """Cbuf_ExecuteInternal, SV_WaitServer: nothing."""


LINES = (b"map mp_raid", b"p0 quit", b"P0give all", b"P1 x", b"p", b"", b"x" * 30, b"cmd\n")
SCRIPTS = (b"", b"a", b"a;b;c", b'say "x;y" ;z', b"\n\n", b"one\r\ntwo;", b"q" * 5000 + b";w", b'"unended;x\ny', b"r" * 4095 + b";s", b"t" * 4096)


def arguments(w, rnd):
    w.write(A, bytes(0x3200))
    nesting = rnd.randrange(-1, 6)
    w.write(A, struct.pack("<i", nesting))
    w.u32(A + 0x3128, rnd.randrange(500))
    w.u32(A + 0x312C, rnd.randrange(8000))


ENTS = A + 0x1000


def map_ents(w, rnd):
    w.write(0x141EF87A0, struct.pack("<IIQ", rnd.randrange(1, 4), 0, A))
    w.write(A, bytes(rnd.randrange(256) for _ in range(0x58 * 4)))
    w.write(ENTS + 0x50, struct.pack("<IIQ", rnd.choice((0, 4, 5)), 0, ENTS + 0x100))
    w.write(ENTS + 0x100, bytes(0x58 * 5))
    w.u32(0x143ED9A14, rnd.choice((0, 0x10)))


GRAPH = A + 0x2000


def graphs(w, rnd):
    count = rnd.choice((0, 1, 4, 8))
    w.u32(0x141F049FC, count)
    for i in range(8):
        w.write(0x141F04A30 + 0x148 * i, rnd.choice((b"view.graph", b"b.graph", b"c%d" % i)).ljust(0x20, b"\0"))
    text = rnd.choice((b"GRAPH_FLOAT_FILE\n2\n0 0\n1 1\n", b"GRAPH_FLOAT_FILE", b"GRAPH_VEC", b'GRAPH_FLOAT_FILE "x"', b"GRAPH_FLOAT_FILE a;b"))
    w.write(GRAPH, struct.pack("<QiiQ", 0, len(text), 0, GRAPH + 0x40) + bytes(0x28) + text + b"\0")


def settings(w, rnd):
    """Nine DDL states with their members."""
    for i in range(9):
        at = A + 0x40 * i
        count = rnd.choice((1, 1, 2))
        w.write(0x141F02D90 + 0x20 * i, struct.pack("<iiQQi4x", rnd.choice((-1, 0, 8, 100, 256)), 0, rnd.choice((0, at, at, at)), A + 0x800, 0))
        w.write(at, struct.pack("<Q10i", 0, count * rnd.choice((0, 1, 8, 32, 33)), 0, rnd.choice((0, 2, 8, 9)), 0, 0, 0, 0, count, 0, 0))
    w.write(A + 0x800, struct.pack("<ii", 1, 200))


def found_state(mu):
    """DDL_MoveTo: a state with a member, or none."""
    m, rnd = S["w"].m, S["rnd"]
    m.observed.append(("names", m.read_cstr(reg(mu, "R9"))))
    if rnd.random() < 0.2:
        return 0
    at = A + 0x40 * rnd.randrange(9)
    m.program_write(reg(mu, "RDX"), struct.pack("<iiQQi4x", rnd.choice((0, 8, 100, 256)), 0, rnd.choice((0, at, at, at)), A + 0x800, 0))
    return 1


def film(w, rnd):
    w.u32(C.DEMO + 0x88, rnd.choice((2, 2, 2, 1, 0)))
    w.u32(C.DEMO + 0x200DC, rnd.randrange(1, 15))


def ring(w, rnd):
    w.u32(A, rnd.choice((0, 100, 0x3FF0, 0x3FFF, 0x4000)))


def sessions(w, rnd):
    """The four threads' stacks of sessions; this thread is one of them or another."""
    for i in range(4):
        depth = rnd.choice((0, 0, 1, 7, 14, 15))
        at = 0x1441B2F40 + 0x4818 * i
        w.u32(at + 0x4400, depth)
        for k in (depth, depth + 1):
            w.write(at + 0x440 * k + 0x400, struct.pack("<ii6B2xQQQi4xQQ", 1, rnd.randrange(900), *(rnd.randrange(2) for _ in range(6)),
                    0, w.cstr("prefix: "), 0, rnd.randrange(900), A, w.cstr("weapons.csv")))
    S["thread"] = rnd.choice(THREADS + (THREADS[0],) * 3)
    for index, thread in zip((0, 1, 10, 11), THREADS):
        w.u32(0x14406FBF0 + 4 * index, thread)
    w.write(TLS_BLOCK + 0x3C, struct.pack("<i", rnd.choice((0, S["thread"]))))


THREADS = (70, 71, 72, 73)


def any_thread(w, rnd):
    sessions(w, rnd)
    S["thread"] = rnd.choice(THREADS + (74, 0))
    w.write(TLS_BLOCK + 0x3C, struct.pack("<i", rnd.choice((0, S["thread"]))))


def my_session(mu):
    return 0x1441B2F40 + 0x4818 * THREADS.index(S["thread"])


def a_dvar(w, rnd):
    kind = rnd.choice((8, 8, 7, 7, 6, 1, 9))
    P.dvar(w, A, A + 0x100, 6 if kind == 8 else kind if kind != 7 else 6, 5)
    w.write(A + 0x18, struct.pack("<i", kind))
    w.write(A + 0x40, struct.pack("<4i", 1, 2, 3, 4))
    w.write(A + 0x50, struct.pack("<4i", 5, 6, 7, 8))
    if rnd.random() < 0.1:
        w.u64(A, 0)


def as_value(mu):
    """Dvar_StringToValue: the choice that isn't there, or some value."""
    m = S["w"].m
    m.observed.append(("domain", bytes(mu.mem_read(reg(mu, "R8"), 16))))
    m.program_write(reg(mu, "RCX"), struct.pack("<4i", S["rnd"].choice((-1337, -1337, 0, 9)), 1, 2, 3))
    return reg(mu, "RCX")


def new_value(mu):
    """Dvar_SetVariant: the value, which is the caller's local: as much of it as the dvar's type has."""
    m = S["w"].m
    kind, = struct.unpack("<i", mu.mem_read(reg(mu, "RCX") + 0x18, 4))
    data = bytes(mu.mem_read(reg(mu, "RDX"), 16))
    if kind == 8 and S["text"]:
        data = m.read_cstr(struct.unpack("<Q", data[:8])[0])
    m.observed.append(("value", data if S["whole"] or kind == 8 else data[:4]))


def dvars(whole, text):
    return lambda w, rnd: (a_dvar(w, rnd), S.update(whole=whole, text=text))


def one_dvar(name, letters, **kw):
    """d a dvar or none."""
    case = one(name, letters.replace("d", "0"), **kw)
    for i, given in enumerate(case["inputs"]):
        given["args"][letters.index("d")] = ("q", random.Random(f"{name} {i}").choice((A,) * 9 + (0,)))
    return case


def pointed(name, letters, places, **kw):
    """one(), with each upper case letter of places its address."""
    case = one(name, "".join("0" if c in places else c for c in letters), **kw)
    for given in case["inputs"]:
        for i, c in enumerate(letters):
            if c in places:
                given["args"][i] = ("q", places[c])
    return case


MODELS = A + 0x4000


def dobj(w, rnd):
    count = rnd.randrange(4)
    bones = [rnd.choice((0, 3, 5)) for _ in range(count)]
    w.write(A, bytes(0x90))
    w.u8(A + 0xD, count)
    w.u8(A + 0xE, sum(bones) or rnd.choice((0, 3)))
    w.u64(A + 0x88, A + 0x100)
    for i in range(count):
        at = MODELS + 0x200 * i
        w.u64(A + 0x100 + 8 * i, at)
        w.u8(at + 8, bones[i])
        w.u64(at + 0x10, at + 0x180)
        w.write(at + 0x180, struct.pack("<5H", *(rnd.randrange(1, 9) for _ in range(5))))
        w.u32(at + 0xCC, 1 << rnd.randrange(8))
        w.u8(at + 0x118, rnd.randrange(4))
        w.u64(at + 0x120, at + 0x140)
        for k in range(3):
            w.u64(at + 0x140 + 8 * k, rnd.choice((0, at + 0x160)))
        w.u32(at + 0x170, 1 << rnd.randrange(8, 16))
    w.u8(A + 0xF0, rnd.choice((0, 1, 4, 8, 12, 255)))


def lods(w, rnd):
    count = rnd.randrange(0, 5)
    w.write(A, bytes(0x130))
    w.write(A + 0xF4, struct.pack("<h", max(1, count)))
    for i in range(4):
        w.write(A + 0x50 + 0x1C * i, struct.pack("<f", rnd.choice((0.0, 0.0, 100.0 * i + 50, -1.0))))


def anims(w, rnd):
    w.write(A, struct.pack("<QIIQQ", 0, 4, 0, 0, rnd.choice((0, A + 0x200))))
    for i in range(5):
        parts = A + 0x300 + 0x40 * i
        w.write(A + 0x20 + 0x18 * i, struct.pack("<5H6xQ", 1, rnd.choice((0, 0, 3)), 0, 0, 0, parts))
        w.u64(parts, w.cstr(f"anim_{i}"))
        w.u64(A + 0x200 + 8 * i, w.cstr(f"debug_{i}"))


def curve(w, rnd):
    count = rnd.choice((0, 1, 2, 299))
    w.u32(A + 0x2A40, count)
    w.write(A + 0x2A4C, struct.pack("<f", rnd.uniform(0, 1000)))
    if count:
        w.write(A + 0x24 * (count - 1), struct.pack("<3f", *(rnd.uniform(-500, 500) for _ in range(3))))
    w.write(A + 0x3000, struct.pack("<3f", *(rnd.uniform(-500, 500) for _ in range(3))))


def config_table(w, rnd):
    columns, rows = rnd.randrange(4), rnd.randrange(4)
    w.write(A, struct.pack("<QiiQQ", w.cstr("mp/configStrings/x.csv"), columns, rows, A + 0x100, 0))
    for i in range(9):
        w.write(A + 0x100 + 0x10 * i, struct.pack("<Qii", w.cstr(rnd.choice(("", "a", "text", f"cell{i}"))), 0, 0))


def the_table(mu):
    S["w"].m.program_write(reg(mu, "RDX"), struct.pack("<Q", A))


def checksum(mu):
    return S["rnd"].randrange(1 << 32)


UTF8 = (b"a", b"", b"\xc3\xa9", b"\xe2\x82\xac!", b"\xf0\x9f\x98\x80", b"\xf8\x88\x80\x80\x80", b"\xfc\x84\x80\x80\x80\x80", b"\x80x", b"\xfe",
        b"\xc3x", b"\xe2x\xac")
SLOW = 0x141F02F10

CASES = [
    # 14039149B: a first letter that is a space where it was a P
    one("Cbuf_AddText", "0s", strings=LINES, more=text_buffer(0x143F00468, 60)),
    one("Cbuf_InsertText", "0s", strings=LINES, more=text_buffer(0x143F00468, 60)),
    one("Cbuf_ExecuteBuffer", "0Cms", keep=("chkstk",), strings=SCRIPTS, seeds=60),
    one("Cbuf_Execute", "0C", keep=("chkstk",), more=text_buffer(0x143F00480, 6000), seeds=60),
    pointed("Cmd_TokenizeStringKernel", "lCxsibA", {"A": A}, more=arguments),
    one("CM_Unload", more=lambda w, rnd: w.u32(0x141EF8688, rnd.randrange(2)), seeds=10),
    one("Com_UnloadWorld", more=lambda w, rnd: w.u32(0x141EF88D0, rnd.randrange(2)), seeds=10),
    one("CM_LoadAddonMapEnts_FastFile", "s", strings=(b"maps/so_x.mapents",), more=map_ents, fakes={"DB_FindXAssetHeader": some(0, ENTS, ENTS)},
        calls={"DB_FindXAssetHeader": "q:isb"}),
    # its Com_IsAddonMap is inlined, and with no place for the name what comes after the prefix isn't looked at
    one("CM_LoadAddonMapEnts", "s", strings=(b"so_mp_raid", b"zo_town", b"SO_X_Y", b"mp_raid", b"zo_a_b", b"so_"), more=lambda w, rnd: (map_ents(w, rnd), D.addon_maps(w, rnd)),
        keep=("I_strnicmp",), fakes={"sprintf": K.put}, calls={"sprintf": "i:xss"}),
    one("Com_GametypeSettings_ClearUploadInfo_f", seeds=5, more=lambda w, rnd: w.write(0x142FF69B0, b"\x5a" * 0x160)),
    one("?Com_GametypeSettings_GetUInt@@YAIW4GameTypeSettingsType@@@Z", "k", more=settings, seeds=600, calls={"DDL_Buffer_ReadBits": "i:qii"}),
    one("Com_GametypeSettings_RestrictItem_f", words=((b"weapon_x",),), more=settings, seeds=400, calls={"DDL_MoveTo": "i:qxi"}, fakes={
        "DDL_MoveTo": found_state, "BG_UnlockablesGetItemIndexFromRef": some(0xFFFFFFFF, 0, 5, 77),
        "DDL_WriteUIntValueIfChanged": some(0, 1, 2)}),
    one("Com_GametypeSettings_RestrictAttachment_f", words=((b"dw",),), more=settings, seeds=400, calls={"DDL_MoveTo": "i:qxi"}, fakes={
        "DDL_MoveTo": found_state, "BG_GetAttachmentIndex": some(30, 0, 5, 29), "DDL_WriteUIntValueIfChanged": some(0, 1, 2)}),
    # 140395508, 140395546: Cmd_Argv(2)'s own test of the count, which was asked already
    one("Com_GametypeSettings_GametypeSetting_f", words=((b"timelimit",), P.NUMBERS + (b"2.5",)), seeds=400, fakes={
        "Com_GametypeSettings_GetDDLMemberTypeForSetting": some(0xFFFFFFFF, 0, 2, 3, 4, 5, 6, 7)}),
    one("?GraphFloat_Load@@YAPEAUGraphFloat@@PEBD@Z", "s", more=graphs, keep=("I_stricmp",), ret="uint64",
        strings=(b"view.graph", b"B.GRAPH", b"new.graph", b"", None), calls={"GraphFloat_Load": "v:qs"}),
    one("?GraphFloat_Load@@YAXPEAUGraphFloat@@PEBD@Z", "ms", more=graphs, strings=(b"view.graph",), fakes={
        "DB_FindXAssetHeader": some(0, GRAPH, GRAPH, GRAPH, GRAPH, GRAPH)}, calls={"DB_FindXAssetHeader": "q:isb"}, seeds=300),
    one("Com_LoadRawTextFile", "s", strings=(b"a.txt",), fakes={"DB_FindXAssetHeader": some(0, POOL)}, ret="uint64",
        calls={"DB_FindXAssetHeader": "q:isb"}, seeds=30),
    one("Com_IsRunningMenuLevel", "s", dvars={0x1420FA618: P.STRING + ((8, "ui"), (8, "ui"), (8, "uis"), (8, "u")), 0x141F048F0: P.BOOL},
        seeds=400),
    one("Com_SessionMode_IsPublicBotGame", dvars={0x141CDB2A0: P.INT}),
    one("Com_SetSlowMotion", "FFi", more=lambda w, rnd: (w.write(SLOW, bytes(0x38)), w.write(SLOW + 0x1C, struct.pack("<f", rnd.choice((1.0, 0.5)))),
        w.write(0x143F81E28, struct.pack("<f", rnd.choice((1.0, 0.7)))), w.u32(0x141F04894, 5000))),
    one("FS_TouchFile_f", words=((b"file.txt",),), fakes={"FS_GetCurrentThread": some(0, 1, 6)}, seeds=60),
    one("MSG_GetNetFieldList", "kb", more=film, fakes={"Com_Error": P.no_return}, ret="uint64", seeds=300),
    one("MSG_GetStateFieldListForEntityType", "kb", more=film, fakes={"Com_Error": P.no_return}, ret="uint64", seeds=400),
    pointed("MSG_WriteReliableCommandToBuffer", "sRBiP", {"R": A + 8, "B": A + 0x40, "P": A}, more=ring,
            strings=(b"", b"e \x92quoted\x92", b"100%", b"x" * 100)),
    one("Com_GetParseThreadInfo", more=any_thread, ret="uint64"),
    one("Com_BeginParseSession", "s", strings=(b"a.csv",), more=sessions, fakes={"Com_GetParseThreadInfo": my_session}),
    pointed("Com_Parse", "R", {"R": A}, more=sessions, fakes={"Com_GetParseThreadInfo": my_session}, ret="uint64"),
    one("Com_ScriptErrorDrop", "si", keep=("chkstk", "_local_stdio_printf_options"), strings=(b"bad token %i\n",), more=sessions, fakes={"Com_GetParseThreadInfo": my_session}),
    one("Dvar_IsValidName", "s", strings=(b"cg_fov2", b"a b", b"", None, b"\xe9", b"_", b"a.b")),
    one_dvar("Dvar_SetString", "ds", more=dvars(False, True), strings=(b"tdm", b"", None, b"x" * 1500), fakes={"Dvar_SetVariant": new_value},
             calls={"Dvar_SetVariant": "v:qxi"}),
    one_dvar("Dvar_SetFromStringFromSource", "dsi", more=dvars(True, False), strings=(b"5", b"", None, b"x" * 1500), fakes={
        "Dvar_StringToValue": as_value, "Dvar_SetVariant": new_value}, calls={"Dvar_StringToValue": "q:xixs", "Dvar_SetVariant": "v:qxi"}),
    one("CCS_LoadConstantConfigStrings", "s", strings=(b"mp_raid",), more=config_table, fakes={"StringTable_GetAsset": the_table,
        "LUI_ChecksumContinue": checksum, "Com_sprintf": K.said}, calls={"Com_sprintf": "i:xisss", "StringTable_GetAsset": "v:sq"}),
    pointed("utf8_to_utf32", "skR", {"R": A}, strings=UTF8, ret="uint64", seeds=500),
    pointed("AddNode@cCurve", "AV", {"A": A, "V": A + 0x3000}, more=curve, ret="void"),
    pointed("DObjGetContents", "A", {"A": A}, more=dobj),
    pointed("DObjGetBoneIndex", "AkIk", {"A": A, "I": A + 0xF0}, more=dobj, seeds=800),
    # the rest is the search four at a time, for more than the four levels a model has
    pointed("XModelGetLodOutDist", "A", {"A": A}, more=lods),
    pointed("XAnimGetAnimDebugName", "Ak", {"A": A}, more=anims, ret="cstr", seeds=200, fakes={"DB_IsXAssetDefault": some(0, 1)}),
]
