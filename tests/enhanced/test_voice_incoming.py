"""P0065 (B0010): Voice_IncomingVoiceData_Platform bounds-checks the talker before indexing its arrays.

The original reads s_clientSamples[talker] and writes s_clientTalkTime[talker] before the assert that would have
checked 0 <= talker < 18; the Store builds compile the assert out. The enhanced function returns 0 for an invalid
talker without touching either array, and matches the original for a valid talker.
"""
import struct

import test_win_voice as v
from harness import OBJECTS
from unicorn import x86_const as x86

PATCH = "P0065"
BUILDS = ["CoDMPServer_PC", "t6mp_msstore", "t6zm_msstore"]
NAME = "Voice_IncomingVoiceData_Platform"
SAMPLES, TALK = 0, 0
DVAR = OBJECTS + 0x1F0000


def _setup_server(talker, present):
    def run(w):
        v.STATE.clear()
        v.STATE["x64"] = False
        w.write(v.G["winvoice_save_voice"], struct.pack("<I", 0))
        w.write(v.G["g_voice_initialized"], struct.pack("<I", 1))
        if present is not None:
            if 0 <= talker < 18:
                w.write(v.G["s_clientSamples"] + 4 * talker, struct.pack("<I", present))
            else:
                w.write(v.G["s_clientSamples"] + 4 * talker, struct.pack("<I", present))
        w.write(v.G["s_clientTalkTime"], bytes(18 * 4))
    return run


def _setup_store(talker, present):
    def run(w):
        v.STATE.clear()
        v.STATE["x64"] = True
        # A valid dvar for the inlined winvoice_save_voice check (bool false).
        w.write(DVAR, bytes(0x60))
        w.u32(DVAR + 0x18, 1)
        w.u8(DVAR + 0x20, 0)
        w.ptr(v.STORE_VOICE["winvoice_save_voice"], DVAR)
        w.u32(v.STORE_VOICE["g_voice_initialized"], 1)
        w.u8(v.STORE_VOICE["playing"], 0)
        w.write(v.STORE_VOICE["s_clientSamples"], bytes(18 * 8))
        w.write(v.STORE_VOICE["s_clientTalkTime"], bytes(18 * 4))
        w.u32(v.at(0x1421E448C), 0)  # sys_timeBase
        w.u8(v.at(0x14449E974), 1)   # Sys_Milliseconds' initialized
        if present is not None:
            w.ptr(v.STORE_VOICE["s_clientSamples"] + 8 * talker, present)
        else:
            # the out-of-range slot (entry 18 / entry -1) read by the original
            w.write(v.STORE_VOICE["s_clientSamples"] + 8 * talker, struct.pack("<Q", 0x9000))
    return run


def _setup(ctx, talker, present):
    return _setup_server(talker, present) if ctx.build == "CoDMPServer_PC" else _setup_store(talker, present)


def _time_get_time(m, mu):
    mu.reg_write(x86.UC_X86_REG_RAX if m.x64 else x86.UC_X86_REG_EAX, 0x1234)


def _call(ctx, va, talker, present):
    ctx.imports({"winmm.dll!timeGetTime": (_time_get_time, 0)})
    fakes = ctx.hooks({"Sys_Milliseconds": lambda mu: 0x1234, "Dvar_GetBool": lambda mu: 0,
                       "Assert_MyHandler": lambda mu: 1}) if ctx.build == "CoDMPServer_PC" else {}
    return ctx.m.call(va, [0, talker, 0, 0], "int", _setup(ctx, talker, present), fakes, None)


def _talk_addr(ctx, talker):
    if ctx.build == "CoDMPServer_PC":
        return v.G["s_clientTalkTime"] + 4 * talker
    return v.STORE_VOICE["s_clientTalkTime"] + 4 * talker


def _bytes_at(writes, addr, n):
    return bytes(writes.get(addr + i, b"\0")[0] for i in range(n))


def check_redirected(ctx):
    if not ctx.m.x64:
        assert ctx.enhanced(NAME) != ctx.original(NAME)
        return
    exe = ctx.m.images[0]
    table = ctx.recon.exports["t6_redirects"]
    count, = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(table, 8)))
    entries = {}
    for k in range(count):
        rva, target = struct.unpack("<QQ", bytes(ctx.m.mu.mem_read(table + 8 + 32 * k, 16)))
        entries[exe.base + rva] = target
    original = ctx.original(NAME)
    assert original in entries, f"{NAME} is not in the redirect table"
    assert entries[original] == ctx.enhanced(NAME), "the redirect does not reach the enhanced handler"


def check_out_of_range_talker_is_rejected(ctx):
    for talker in (-1, 18, 100):
        # the out-of-range s_clientSamples slot must be non-null for the original to reach its write
        present = 0x9000 if talker not in (-1, 18) else 0x9000
        setup = _setup(ctx, talker, present)
        # for -1 and 18 the pointer read is the adjacent global: set it explicitly
        if talker == -1:
            base_setup = setup
            def setup(w, base_setup=base_setup):
                base_setup(w)
                if ctx.build == "CoDMPServer_PC":
                    w.write(v.G["s_clientSamples"] - 4, struct.pack("<I", present))
                else:
                    w.write(v.STORE_VOICE["s_clientSamples"] - 8, struct.pack("<Q", present))
        elif talker == 18:
            base_setup = setup
            def setup(w, base_setup=base_setup):
                base_setup(w)
                if ctx.build == "CoDMPServer_PC":
                    w.write(v.G["s_clientSamples"] + 4 * 18, struct.pack("<I", present))
                else:
                    w.write(v.STORE_VOICE["s_clientSamples"] + 8 * 18, struct.pack("<Q", present))
        ctx.imports({"winmm.dll!timeGetTime": (_time_get_time, 0)})
        fakes = ctx.hooks({"Sys_Milliseconds": lambda mu: 0x1234, "Dvar_GetBool": lambda mu: 0,
                           "Assert_MyHandler": lambda mu: 1}) if ctx.build == "CoDMPServer_PC" else {}
        want = ctx.m.call(ctx.original(NAME), [0, talker, 0, 0], "int", setup, fakes, None)
        got = ctx.m.call(ctx.enhanced(NAME), [0, talker, 0, 0], "int", setup, fakes, None)
        assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"talker {talker}: {got[0]}"
        assert not (isinstance(want[0], str) and want[0].startswith("fault")), f"talker {talker}: original {want[0]}"
        assert got[0] == 0, f"talker {talker}: enhanced returned {got[0]!r}"
        addr = _talk_addr(ctx, talker)
        assert _bytes_at(want[2], addr, 4) == struct.pack("<I", 0x1234), f"talker {talker}: original did not write talk time"
        assert _bytes_at(got[2], addr, 4) == bytes(4), f"talker {talker}: enhanced wrote talk time"


def check_valid_talker_matches(ctx):
    setup = _setup(ctx, 3, 0x9000)
    ctx.imports({"winmm.dll!timeGetTime": (_time_get_time, 0)})
    fakes = ctx.hooks({"Sys_Milliseconds": lambda mu: 0x1234, "Dvar_GetBool": lambda mu: 0,
                       "Assert_MyHandler": lambda mu: 1}) if ctx.build == "CoDMPServer_PC" else {}
    want = ctx.m.call(ctx.original(NAME), [0, 3, 0, 0], "int", setup, fakes, None)
    got = ctx.m.call(ctx.enhanced(NAME), [0, 3, 0, 0], "int", setup, fakes, None)
    assert want[0] == got[0] == 0
    assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2])


CHECKS = [check_redirected, check_out_of_range_talker_is_rejected, check_valid_talker_matches]
