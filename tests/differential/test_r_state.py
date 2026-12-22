"""gfx_d3d/r_state.cpp: R_DX11_ReleaseSamplerStates (server; the Store build inlines it into RB_SwapBuffers). Each
sampler state is a com.py object, so every Release is compared, and the table's cleared slots are compared writes.
"""
import random
import os
import struct
import zlib

from com import ComModel
import symbols  # noqa: E402

SERVER = ["CoDMPServer_PC"]
S_SAMPLER_STATES = 0x08503D18


def table(seed, density):
    def run(w):
        r = random.Random(seed)
        model = ComModel({("ID3D11State", 2 * 8): ""})
        model.install(w.m)
        for i in range(256):
            w.write(S_SAMPLER_STATES + 4 * i,
                    struct.pack("<I", model.new("ID3D11State") if r.random() < density else 0))
    return run


CASES = [
    {"name": "R_DX11_ReleaseSamplerStates", "ret": "void", "builds": SERVER,
     "inputs": [{"args": [], "setup": table(s, d)} for s, d in enumerate((0.0, 0.05, 0.5, 1.0))]},
]


# ---- Store native Vulkan boundary functions (r_buffer_store.cpp, r_pipeline_state_store.cpp) ------------------------
from harness import OBJECTS, TLS_BLOCK, X  # noqa: E402

STORE = ["t6mp_msstore"]
DX_VA = 0x1427F1D80
LOAD_DVAR_VA = 0x1427E7070
BIAS_DVAR_VA = 0x1427E6E90
SCALE_DVAR_VA = 0x142161668
STATE_BITS_PTR_VA = 0x140E63948
RETRY_VA = 0x142155DFC
EXT_BYTES_VA = 0x143C26388
SLOT_COUNT_VA = 0x14282E5F8
TARGETS_VA = 0x142C3F790

BUF_BASE = OBJECTS + 0x40000
DVAR_LOAD = BUF_BASE
DVAR_BIAS = BUF_BASE + 0x80
DVAR_SCALE = BUF_BASE + 0x100
STATE_BITS_OBJ = BUF_BASE + 0x180
SHADER_DEF_OBJ = BUF_BASE + 0x200
MTL_SHADER_OBJ = BUF_BASE + 0x240
PROG_BYTES = BUF_BASE + 0x280
MESH_OBJ = BUF_BASE + 0x300
ALLOC_MEM = BUF_BASE + 0x400
CMD_CTX_OBJ = BUF_BASE + 0x1000
CMD_STATE_OBJ = BUF_BASE + 0x1100
LINK_OBJ = BUF_BASE + 0x6600
DRAW_ARGS_OBJ = BUF_BASE + 0x6700
IMAGE_OBJ = BUF_BASE + 0x6740
CB_SRC_BASE = BUF_BASE + 0x7000
CB_MAP_BASE = BUF_BASE + 0xA000

PIPE_SIGS = {
    ("ID3D11Device", 3 * 8): "ppp",
    ("ID3D11Device", 12 * 8): "pipp",
    ("ID3D11Device", 15 * 8): "pipp",
    ("ID3D11Device", 20 * 8): "pp",
    ("ID3D11Device", 21 * 8): "pp",
    ("ID3D11Device", 22 * 8): "pp",
    ("ID3D11DeviceContext", 8 * 8): "iip",
    ("ID3D11DeviceContext", 12 * 8): "iii",
    ("ID3D11DeviceContext", 14 * 8): "piiip",
    ("ID3D11DeviceContext", 15 * 8): "pi",
    ("ID3D11DeviceContext", 18 * 8): "iippp",
    ("ID3D11DeviceContext", 19 * 8): "pii",
    ("ID3D11DeviceContext", 44 * 8): "ip",
    ("ID3D11DeviceContext", 45 * 8): "ip",
    ("ID3D11DeviceContext", 47 * 8): "pp",
    ("ID3D11DeviceContext", 57 * 8): "pipii",
    ("ID3D11View", 7 * 8): "p",
    ("ID3D11View", 8 * 8): "p",
    ("ID3D11Resource", 2 * 8): "",
}

PIPE_DUMPS = {
    ("ID3D11Device", 3 * 8): {0: 24},
    ("ID3D11Device", 12 * 8): {0: 64},
    ("ID3D11Device", 15 * 8): {0: 64},
    ("ID3D11Device", 20 * 8): {0: 0x108},
    ("ID3D11Device", 21 * 8): {0: 0x34},
    ("ID3D11Device", 22 * 8): {0: 0x28},
    # PSSetShaderResources' views: the views array's first entry, by content (a GfxImage starts with its view, so an
    # image passed for the array is right and a pointer to a pointer to one is not)
    ("ID3D11DeviceContext", 8 * 8): {2: 8},
    ("ID3D11DeviceContext", 44 * 8): {1: 24},
    ("ID3D11DeviceContext", 45 * 8): {1: 16},
}


def write_dvar(w, slot_va, obj_va, enabled, dtype=1, val=0):
    if not enabled:
        w.write(slot_va, struct.pack("<Q", 0))
        return
    w.write(obj_va + 0x18, struct.pack("<i", dtype))
    if dtype == 2:
        w.write(obj_va + 0x20, struct.pack("<f", float(val)) + bytes(12))
    elif int(val) < 0:
        w.write(obj_va + 0x20, struct.pack("<i", int(val)) + bytes(12))
    else:
        # The value is a 16-byte union: colours are 4 unsigned bytes and strings are 8-byte pointers.
        w.write(obj_va + 0x20, struct.pack("<Q", int(val)) + bytes(8))
    w.write(slot_va, struct.pack("<Q", obj_va))


def _crt_text_arg(m, mu):
    text = m.read_cstr(mu.reg_read(X.UC_X86_REG_RCX))
    return (text.decode("latin-1") if isinstance(text, bytes) else text).strip()


def _crt_atof(m, mu):
    """atof: the double goes in xmm0."""
    import re as _re
    hit = _re.match(r"[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?", _crt_text_arg(m, mu))
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(hit.group(0)) if hit else 0.0))[0])


def _crt_atoi(m, mu):
    import re as _re
    hit = _re.match(r"[+-]?\d+", _crt_text_arg(m, mu))
    mu.reg_write(X.UC_X86_REG_RAX, (int(hit.group(0)) if hit else 0) & 0xFFFFFFFF)


# the models set their own result registers (atof: xmm0)
CRT_CONVERT_IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (_crt_atof, 1),
                       "api-ms-win-crt-convert-l1-1-0.dll!atoi": (_crt_atoi, 1)}


def setup_device(w, busy=0):
    model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS)
    model.install(w.m)

    def create_out(slot_idx, kind):
        def fn(call):
            b = struct.unpack("<i", bytes(call.mu.mem_read(RETRY_VA, 4)))[0]
            call.write(RETRY_VA, struct.pack("<i", max(b - 1, 0)))
            call.out_object(slot_idx, kind)
            return 0
        return fn

    model.results[("ID3D11Device", 3 * 8)] = create_out(2, "ID3D11Resource")
    model.results[("ID3D11Device", 12 * 8)] = create_out(3, "ID3D11Resource")
    model.results[("ID3D11Device", 15 * 8)] = create_out(3, "ID3D11Resource")
    model.results[("ID3D11Device", 20 * 8)] = create_out(1, "ID3D11Resource")
    model.results[("ID3D11Device", 21 * 8)] = create_out(1, "ID3D11Resource")
    model.results[("ID3D11Device", 22 * 8)] = create_out(1, "ID3D11Resource")
    dev = model.new("ID3D11Device")
    w.write(DX_VA + 0x8, struct.pack("<Q", dev))
    w.write(RETRY_VA, struct.pack("<i", busy))
    w.write(EXT_BYTES_VA, struct.pack("<i", 5000))
    return model


def shader_setup(enabled, busy):
    def run(w):
        setup_device(w, busy)
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1 if enabled else 0)
        w.write(PROG_BYTES, b"DXBC" + bytes(60))
        w.write(SHADER_DEF_OBJ, struct.pack("<QI4x", PROG_BYTES, 64))
        w.write(MTL_SHADER_OBJ, struct.pack("<QQQI4x", 0, 0x1234, PROG_BYTES, 64))
    return run


def state_bits_setup(enabled, b0, b1, bias, scale, busy):
    def run(w):
        setup_device(w, busy)
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1 if enabled else 0)
        write_dvar(w, BIAS_DVAR_VA, DVAR_BIAS, True, 6, bias)
        write_dvar(w, SCALE_DVAR_VA, DVAR_SCALE, True, 2, scale)
        w.write(STATE_BITS_OBJ, struct.pack("<IIQQQ", b0, b1, 0x11, 0x22, 0x33))
        w.write(STATE_BITS_PTR_VA, struct.pack("<Q", STATE_BITS_OBJ))
    return run


def mesh_setup(enabled, busy):
    def run(w):
        setup_device(w, busy)
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1 if enabled else 0)
        w.write(MESH_OBJ, bytes(64))
    return run


def cmd_state_setup(dr_init=0, mask=7, slots=4, dim=6):
    def run(w):
        model = setup_device(w, 0)
        ctx = model.new("ID3D11DeviceContext")
        w.write(DX_VA + 0x10, struct.pack("<Q", ctx))
        for i in range(4):
            cb = model.new("ID3D11Resource")
            w.write(DX_VA + 0x18 + 8 * i, struct.pack("<Q", cb))
            w.write(CB_SRC_BASE + i * 0xA00, bytes((i + j) & 0xFF for j in range(0x990)))
            w.write(CMD_STATE_OBJ + 0xD0 + 0x10C0 + 8 * i, struct.pack("<Q", CB_SRC_BASE + i * 0xA00))
            w.write(CMD_STATE_OBJ + 0xD0 + 0x10E0 + i, bytes([(mask >> i) & 1]))
        model.results[("ID3D11DeviceContext", 14 * 8)] = lambda call: (
            call.write(RETRY_VA, struct.pack("<i", max(struct.unpack("<i", bytes(call.mu.mem_read(RETRY_VA, 4)))[0] - 1, 0)))
            or call.write(call.arg(4), struct.pack("<QII", CB_MAP_BASE, 0, 0)) or 0
        )
        model.results[("ID3D11View", 7 * 8)] = lambda call: call.out_object(0, "ID3D11Resource") and 0
        model.results[("ID3D11View", 8 * 8)] = lambda call: (
            call.write(call.arg(0), struct.pack("<6I", 28, dim, 0, 0, 0, 0)) or 0
        )
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", ctx))
        w.write(CMD_STATE_OBJ + 0xD8, struct.pack("<Q", 0x7777 if (mask & 1) else 0))
        for i in range(3):
            dirty = (mask >> i) & 1
            w.write(CMD_STATE_OBJ + 0xD0 + 0x28 + 8 * i, struct.pack("<Q", 0x3000 + i if dirty else 0))
            w.write(CMD_STATE_OBJ + 0xD0 + 0x40 + 4 * i, struct.pack("<I", 16 + i if dirty else 0))
            w.write(CMD_STATE_OBJ + 0xD0 + 0x18 + 4 * i, struct.pack("<I", 32 + i if dirty else 0))
        for i in range(8):
            w.write(CMD_STATE_OBJ + 0x50 + 8 * i, struct.pack("<Q", 0x4000 + i))
        w.write(SLOT_COUNT_VA, struct.pack("<I", slots))
        w.write(LINK_OBJ + 0xB0, struct.pack("<Q", 0xABCDEF))
        w.write(CMD_STATE_OBJ + 0x11A8, struct.pack("<Q", LINK_OBJ))
        w.write(CMD_STATE_OBJ + 0x11E4, struct.pack("<iff", dr_init, 0.5, 0.25))
        w.write(CMD_STATE_OBJ + 0x53E0, struct.pack("<4i", 0, 0, 1920, 1080))
        w.write(CMD_STATE_OBJ + 0x5404, bytes([1]))
        rt_view = model.new("ID3D11View")
        img_view = model.new("ID3D11View")
        w.write(TARGETS_VA + 32, struct.pack("<QQQHH4x", 0, rt_view, 0, 1920, 1080))
        w.write(IMAGE_OBJ, struct.pack("<Q", img_view))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", 0, CMD_STATE_OBJ))
        w.write(DRAW_ARGS_OBJ, struct.pack("<3i", 60, 20, 12))
    return run



CASES += [
    {"name": "Load_CreateMaterialPixelShader", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SHADER_DEF_OBJ, MTL_SHADER_OBJ], "setup": shader_setup(en, 0)} for en in (False, True)]},
    {"name": "Load_CreateMaterialVertexShader", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SHADER_DEF_OBJ, MTL_SHADER_OBJ], "setup": shader_setup(en, b)}
                for en in (False, True) for b in (0, 2)]},
    {"name": "R_HW_CreateBlendState", "ret": "uint64", "builds": STORE,
     "inputs": [{"args": [b0], "setup": lambda w, b=busy: (setup_device(w, b), None)[1]}
                for b0 in (0, 0x08000121, 0x12340254, 0x1A230512) for busy in (0, 1)]},
    {"name": "R_HW_CreateDepthStencilState", "ret": "uint64", "builds": STORE,
     "inputs": [{"args": [b1, mask], "setup": lambda w, b=busy: (setup_device(w, b), None)[1]}
                for b1, mask in ((0, 0xFF), (0x45, 0x7F), (0xC9, 0xFF), (0x12345643, 0x0F)) for busy in (0, 1)]},
    {"name": "Load_CreateStateBits", "ret": "void", "builds": STORE,
     "inputs": [{"args": [], "setup": state_bits_setup(en, b0, b1, -16, 2.0, busy)}
                for en in (False, True) for b0, b1 in ((0, 0), (0x80004121, 0x10), (0x08008232, 0x75))
                for busy in (0, 1)]},
    {"name": "R_InitDynamicMesh", "ret": "void", "builds": STORE,
     "fakes": {"Store_SkinVirtualAlloc": lambda mu: ALLOC_MEM, "Store_SkinAllocFatal": lambda mu: None},
     "observe": {"Store_SkinVirtualAlloc": "i", "Store_SkinAllocFatal": ""},
     "inputs": [{"args": [MESH_OBJ, 128, 64, 32], "setup": mesh_setup(en, b)}
                for en in (False, True) for b in (0, 1)]},
    {"name": "R_ChangeDepthRange", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ, dt], "setup": cmd_state_setup(init)}
                for init in (-1, 0, 1) for dt in (-1, 0, 1)]},
    {"name": "R_ClearAllStreamSources", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ + 0xD0], "setup": cmd_state_setup(0, m)} for m in range(8)]},
    {"name": "R_ShutdownCmdBufState", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ], "setup": cmd_state_setup(0, m, s)} for m in (0, 1, 5, 7) for s in (0, 3)]},
    {"name": "R_DrawIndexedPrimitive", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ, CMD_STATE_OBJ + 0xD0, DRAW_ARGS_OBJ], "setup": cmd_state_setup(0, m)}
                for m in range(16)]},
    {"name": "R_Resolve", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_CTX_OBJ, IMAGE_OBJ], "setup": cmd_state_setup(0, 1, 0, dim)} for dim in (4, 6)]},
]


# ---- Additional Store buffer, render-target state, sampler, pass and dynamic upload cases ----------------------------
from unicorn import x86_const as x86  # noqa: E402

SKIN_POOL_VA = 0x142C3E730
SAMPLERS_VA = 0x142C48470
TEX_QUAL_DVAR_VA = 0x1427E71A8

OUT_PTR_OBJ = BUF_BASE + 0x500
VB_STATE_OBJ = BUF_BASE + 0x540
SKIN_DEF_OBJ = BUF_BASE + 0x580
SOURCE_STATE_OBJ = BUF_BASE + 0x10000
VIEW_INPUT_OBJ = BUF_BASE + 0x12000
CLEAR_COLOR_OBJ = BUF_BASE + 0x12200
BACKEND_OBJ = (BUF_BASE + 0x20000) - 0x4BE9D0
DYN_IB_STATE_OBJ = BUF_BASE + 0x12300
DYN_VB_STATE_OBJ = BUF_BASE + 0x12340
TECH_OBJ = BUF_BASE + 0x12400
MAT_OBJ = BUF_BASE + 0x12600
MAT_STATES_OBJ = BUF_BASE + 0x12700
VDECL_OBJ = BUF_BASE + 0x12800
VS_OBJ = BUF_BASE + 0x12900
PS_OBJ = BUF_BASE + 0x12940
STR_MAT_OBJ = BUF_BASE + 0x12980
STR_VS_OBJ = BUF_BASE + 0x129A0
DVAR_QUAL_OBJ = BUF_BASE + 0x12A00
CRIT_LOG_OBJ = BUF_BASE + 0x12B00

PIPE_SIGS.update({
    ("ID3D11Device", 23 * 8): "pp",
    ("ID3D11DeviceContext", 9 * 8): "ppi",
    ("ID3D11DeviceContext", 10 * 8): "iip",
    ("ID3D11DeviceContext", 11 * 8): "ppi",
    ("ID3D11DeviceContext", 17 * 8): "p",
    ("ID3D11DeviceContext", 33 * 8): "ipp",
    ("ID3D11DeviceContext", 35 * 8): "ppi",
    ("ID3D11DeviceContext", 36 * 8): "pi",
    ("ID3D11DeviceContext", 43 * 8): "p",
    ("ID3D11DeviceContext", 50 * 8): "pp",
    ("ID3D11DeviceContext", 53 * 8): "pifb",
})
PIPE_DUMPS.update({
    ("ID3D11Device", 23 * 8): {0: 28},
    ("ID3D11DeviceContext", 50 * 8): {1: 16},
})


def crit_import(tag):
    def fn(m, mu):
        n = struct.unpack("<I", bytes(mu.mem_read(CRIT_LOG_OBJ, 4)))[0]
        rcx = mu.reg_read(x86.UC_X86_REG_RCX)
        m.program_write(CRIT_LOG_OBJ + 8 + n * 16, struct.pack("<QQ", tag, rcx))
        m.program_write(CRIT_LOG_OBJ, struct.pack("<I", n + 1))
    return fn


def vfree_import(m, mu):
    n = struct.unpack("<I", bytes(mu.mem_read(CRIT_LOG_OBJ, 4)))[0]
    rcx = mu.reg_read(x86.UC_X86_REG_RCX)
    rdx = mu.reg_read(x86.UC_X86_REG_RDX)
    r8 = mu.reg_read(x86.UC_X86_REG_R8) & 0xFFFFFFFF
    m.program_write(CRIT_LOG_OBJ + 8 + n * 16, struct.pack("<QQ", rcx, (rdx << 32) | r8))
    m.program_write(CRIT_LOG_OBJ, struct.pack("<I", n + 1))
    mu.reg_write(x86.UC_X86_REG_RAX, 1)


CRIT_IMPORTS = {
    "kernel32.dll!EnterCriticalSection": (crit_import(0xEC), 1),
    "kernel32.dll!LeaveCriticalSection": (crit_import(0x1C), 1),
    "kernel32.dll!VirtualFree": (vfree_import, 3),
}


def static_buf_setup(enabled, busy):
    def run(w):
        setup_device(w, busy)
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1 if enabled else 0)
        w.write(OUT_PTR_OBJ, struct.pack("<Q", 0x9999))
        w.write(PROG_BYTES, bytes(range(64)))
        w.write(VB_STATE_OBJ, struct.pack("<IIQQ", 7, 13, 0x8888, 0x7777))
        w.write(SKIN_DEF_OBJ, struct.pack("<III", 0, 0, 16))
        for i in range(2):
            w.write(SKIN_POOL_VA + i * 24, struct.pack("<IIQQ", i + 1, i + 2, 0, 0))
    return run


def skin_shutdown_setup(mask):
    def run(w):
        model = setup_device(w, 0)
        w.write(CRIT_LOG_OBJ, struct.pack("<I", 0))
        for i in range(2):
            buf = model.new("ID3D11Resource") if (mask & (1 << i)) else 0
            w.write(SKIN_POOL_VA + i * 24, struct.pack("<IIQQ", 10 + i, 20 + i, buf, ALLOC_MEM + i * 64))
    return run


def source_view_setup(mode, flag_bits):
    def run(w):
        for i in range(7):
            w.write(SOURCE_STATE_OBJ + 0x1AA6 + i * 2, struct.pack("<H", 10 + i))
        w.write(SOURCE_STATE_OBJ + 0x1AC0, struct.pack("<3f", 4.0, -8.0, 12.0))
        w.write(SOURCE_STATE_OBJ + 0x1AE0, struct.pack("<Q", VIEW_INPUT_OBJ))
        w.write(SOURCE_STATE_OBJ + 0x1B10, struct.pack("<I", mode))
        w.write(VIEW_INPUT_OBJ, bytes((i * 11 + 5) & 0xFF for i in range(0x150)))
        w.write(VIEW_INPUT_OBJ + 0x100, struct.pack("<3fI", 2.5, -5.0, 7.5, flag_bits))
    return run


def rt_clear_setup(old_id, new_id):
    def run(w):
        model = cmd_state_setup(0, 3, 4, 6)
        model(w)
        w.write(CMD_STATE_OBJ + 0x5404, bytes([old_id]))
        for i in range(4):
            w.write(TARGETS_VA + i * 32, struct.pack("<QQQHH4x", 0x4000 + i, 0x5000 + (i // 2), 0x6000 + (i % 2),
                                                     640 + i * 64, 480 + i * 32))
        w.write(CLEAR_COLOR_OBJ, struct.pack("<4f", 0.1, 0.2, 0.3, 1.0))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


def sampler_setup(cached, qual, busy):
    def run(w):
        model = setup_device(w, busy)
        model.results[("ID3D11Device", 23 * 8)] = lambda call: (
            call.write(RETRY_VA, struct.pack("<i", max(struct.unpack("<i", bytes(call.mu.mem_read(RETRY_VA, 4)))[0] - 1, 0)))
            or call.out_object(1, "ID3D11Resource") and 0
        )
        ctx = model.new("ID3D11DeviceContext")
        w.write(DX_VA + 0x10, struct.pack("<Q", ctx))
        write_dvar(w, TEX_QUAL_DVAR_VA, DVAR_QUAL_OBJ, True, 6, qual)
        for i in range(256):
            w.write(SAMPLERS_VA + 8 * i, struct.pack("<Q", model.new("ID3D11Resource") if (cached and i == 0x72) else 0))
    return run


def pass_decl_setup(has_layout, same_layout, same_vs, same_ps, stable_cnt, used_idx, busy):
    def run(w):
        cmd_state_setup(0, 3, 4, 6)(w)
        w.write(RETRY_VA, struct.pack("<i", busy))
        w.write(CRIT_LOG_OBJ, struct.pack("<I", 0))
        w.write(STR_MAT_OBJ, b"mat_test\0")
        w.write(STR_VS_OBJ, b"vs_test\0")
        w.write(VS_OBJ, struct.pack("<QQ", STR_VS_OBJ, 0x8888))
        w.write(PS_OBJ, struct.pack("<QQ", STR_VS_OBJ, 0x7777))
        layout = 0x4444 if has_layout else 0
        w.write(VDECL_OBJ + 0x28 + 8, struct.pack("<Q", layout))
        w.write(CMD_STATE_OBJ + 0xE0, struct.pack("<i", 1))
        w.write(CMD_STATE_OBJ + 0x120, struct.pack("<Q", layout if same_layout else 0x1111))
        w.write(CMD_STATE_OBJ + 0x53D8, struct.pack("<Q", VS_OBJ if same_vs else 0))
        w.write(CMD_STATE_OBJ + 0x53D0, struct.pack("<Q", PS_OBJ if same_ps else 0))
        pass_va = TECH_OBJ + 16
        w.write(pass_va, struct.pack("<QQQBBBxI", VDECL_OBJ, VS_OBJ, PS_OBJ, 1, 2, stable_cnt, 0))
        w.write( pass_va + 0x20, struct.pack("<Q", MAT_OBJ + 0x100))
        w.write(CMD_STATE_OBJ + 0x11D0, struct.pack("<Q", TECH_OBJ))
        w.write(CMD_STATE_OBJ + 0x11D8, struct.pack("<Q", pass_va))
        w.write(MAT_STATES_OBJ, struct.pack("<IIQQQ", 0, 0, 0xB01, 0xD01, 0xA01))
        w.write(MAT_OBJ, struct.pack("<Q", STR_MAT_OBJ))
        w.write(MAT_OBJ + 0x30, bytes([0, 0]))
        w.write(MAT_OBJ + 0x78, struct.pack("<Q", MAT_STATES_OBJ))
        w.write(CMD_STATE_OBJ + 0x11C0, struct.pack("<Q", MAT_OBJ))
        w.write(CMD_STATE_OBJ + 0x11C8, bytes([0]))
        w.write(CMD_STATE_OBJ + 0x53B8, struct.pack("<QQQ", 0xB00, 0xD00, 0xA00))
        ib_res = w.m._com.new("ID3D11Resource")
        vb_res = w.m._com.new("ID3D11Resource")
        w.write(DYN_IB_STATE_OBJ, struct.pack("<iiQ", used_idx, 64, ib_res))
        w.write(DYN_VB_STATE_OBJ, struct.pack("<iiQ", used_idx * 32, 2048, vb_res))
        w.write(BACKEND_OBJ + 0x4BE9D0, struct.pack("<QQ", DYN_IB_STATE_OBJ, DYN_VB_STATE_OBJ))
        w.write(CMD_STATE_OBJ + 0x5410, struct.pack("<Q", BACKEND_OBJ))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


OUTDOOR_AWAY_DVAR_VA = 0x1427E70A8
OUTDOOR_DOWN_DVAR_VA = 0x1427E7180
GFX_DRAW_CONSTS_VA = 0x142C3E680
SHADOWMAP_SUN_VA = 0x142C3F9B0
SHADOWMAP_SPOT_VA = 0x142C3F9F0

SCENE_DEF_OBJ = BUF_BASE + 0xB000
VIEW_PARMS_OBJ = BUF_BASE + 0xB100
VIEW_INFO_OBJ = BUF_BASE + 0xB300
CMDBUF_OBJ = BUF_BASE + 0xB600
OUT_MAT_OBJ = BUF_BASE + 0xB700
DVAR_OUTDOOR_AWAY = BUF_BASE + 0xB800
DVAR_OUTDOOR_DOWN = BUF_BASE + 0xB880
DRAW_CB_STUB = BUF_BASE + 0xB900


def _write_mat4(w, addr, vals):
    w.write(addr, struct.pack("<16f", *vals))


def matrix_setup(depth_hack=0, cached=False, float_time=0.25):
    def run(w):
        w.write(OUTDOOR_AWAY_DVAR_VA, struct.pack("<Q", DVAR_OUTDOOR_AWAY))
        w.write(OUTDOOR_DOWN_DVAR_VA, struct.pack("<Q", DVAR_OUTDOOR_DOWN))
        w.write(DVAR_OUTDOOR_AWAY + 0x18, struct.pack("<IIf", 2, 0, 32.0))
        w.write(DVAR_OUTDOOR_DOWN + 0x18, struct.pack("<IIf", 2, 0, -4.0))
        _write_mat4(w, GFX_DRAW_CONSTS_VA, [
            1.0, 0.0, 0.0, 0.0,
            0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 0.5, 0.0,
            0.125, 0.25, 0.375, 1.0,
        ])
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        # world matrix [0]
        _write_mat4(w, SOURCE_STATE_OBJ, [
            1.0, 0.0, 0.0, 0.0,
            0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 0.0,
            10.0, 20.0, 30.0, 1.0,
        ])
        # viewParms at 0x1730 (dyadic rationals, invertible, non-zero 3x3)
        _write_mat4(w, SOURCE_STATE_OBJ + 0x1730, [
            1.0, 0.5, 0.25, 0.0,
            -0.5, 1.0, 0.25, 0.0,
            0.25, -0.25, 1.0, 0.0,
            1.0, 2.0, 3.0, 1.0,
        ])
        _write_mat4(w, SOURCE_STATE_OBJ + 0x1770, [
            1.5, 0.0, 0.0, 0.0,
            0.0, 2.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 1.0,
            0.0, 0.0, -0.5, 0.0,
        ])
        # scale proj m[2][3] != 1 so R_DeriveProjectionMatrix exercises division
        w.write(SOURCE_STATE_OBJ + 0x1770 + 11 * 4, struct.pack("<f", 2.0))
        _write_mat4(w, SOURCE_STATE_OBJ + 0x17B0, [
            1.5, 0.0, 0.0, 0.0,
            0.0, 0.0, -1.0, -1.0,
            0.0, 2.0, 0.0, 0.0,
            1.0, 2.0, 3.0, 4.0,
        ])
        _write_mat4(w, SOURCE_STATE_OBJ + 0x1880, [
            0.5, 0.0, 0.0, 0.0,
            0.0, 0.5, 0.0, 0.0,
            0.0, 0.0, 0.5, 0.0,
            0.25, 0.25, 0.0, 1.0,
        ])
        w.write(SOURCE_STATE_OBJ + 0x1730 + 0x134, struct.pack("<f", 0.125))
        w.write(SOURCE_STATE_OBJ + 0x1AC0, struct.pack("<4f", -1.0, 2.0, -3.0, 1.0))
        w.write(SOURCE_STATE_OBJ + 0x1AE8, struct.pack("<I", depth_hack))
        for i in range(8):
            w.write(SOURCE_STATE_OBJ + 0x1AA6 + i * 2, struct.pack("<H", 5))
        if cached:
            for c in range(211, 243):
                w.write(SOURCE_STATE_OBJ + 0x18C0 + c * 2, struct.pack("<H", 5))
        # sceneDef & viewParms for R_BeginView
        w.write(SCENE_DEF_OBJ, struct.pack("<If3f", 1234, float_time, 5.0, -6.0, 7.0))
        _write_mat4(w, VIEW_PARMS_OBJ, [
            1.0, 0.0, 0.0, 0.0,
            0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 0.0,
            0.0, 0.0, 0.0, 1.0,
        ])
        w.write(VIEW_PARMS_OBJ + 0x100, struct.pack("<4f", 1.0, 2.0, 3.0, 1.0))
    return run


def draw_call_setup(has_spot=True):
    def run(w):
        matrix_setup(0, False, 0.0)(w)
        w.write(VIEW_INFO_OBJ, b"\x00" * 0x200)
        w.write(VIEW_INFO_OBJ + 0x180, struct.pack("<If3f", 42, 0.0, 1.0, 2.0, 3.0))
        w.write(SOURCE_STATE_OBJ + 0x1720, struct.pack("<Q", BACKEND_OBJ))
        w.write(CMDBUF_OBJ, struct.pack("<Q", 0x12340000))
        w.write(SHADOWMAP_SUN_VA, struct.pack("<Q", IMAGE_OBJ))
        w.write(SHADOWMAP_SPOT_VA, struct.pack("<Q", IMAGE_OBJ + 0x40 if has_spot else 0))
        w.write(DRAW_CB_STUB, b"\xc3")  # ret
    return run

import math as _math

def _f32_arg(mu):
    from unicorn import x86_const as x86
    return struct.unpack("<f", struct.pack("<I", mu.reg_read(x86.UC_X86_REG_XMM0) & 0xffffffff))[0]

def _f32_ret(mu, val):
    from unicorn import x86_const as x86
    bits = struct.unpack("<I", struct.pack("<f", val))[0]
    mu.reg_write(x86.UC_X86_REG_XMM0, bits)

def _floorf_imp(m, mu):
    x = _f32_arg(mu)
    _f32_ret(mu, x if (_math.isnan(x) or _math.isinf(x)) else float(_math.floor(x)))

def _sinf_imp(m, mu):
    x = _f32_arg(mu)
    _f32_ret(mu, _math.sin(x))

def _cosf_imp(m, mu):
    x = _f32_arg(mu)
    _f32_ret(mu, _math.cos(x))

MATH_IMPORTS = {
    "api-ms-win-crt-math-l1-1-0.dll!floorf": (_floorf_imp, 0),
    "api-ms-win-crt-math-l1-1-0.dll!sinf": (_sinf_imp, 0),
    "api-ms-win-crt-math-l1-1-0.dll!cosf": (_cosf_imp, 0),
}



WORLD_PTR_VA = 0x1428383F8
WORLD_OBJ = BUF_BASE + 0xC000
SMODEL_INSTS_OBJ = BUF_BASE + 0xC600
BSP_SURF_OBJ = BUF_BASE + 0xCA00
BSP_RANGE_OBJ = BUF_BASE + 0xCB00
XSURF_OBJ = BUF_BASE + 0xCC00
SMODEL_DRAWSURF_OBJ = BUF_BASE + 0xCD00
SMODEL_LIST_OBJ = BUF_BASE + 0xCE00
SMODEL_INDICES_OBJ = BUF_BASE + 0xCF00
CONST3_BUF = BUF_BASE + 0xD000


def _smodel_inst_setup(w):
    w.write(0x143012E80, struct.pack("<4I", 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0))
    w.write(WORLD_PTR_VA, struct.pack("<Q", WORLD_OBJ))
    w.write(WORLD_OBJ + 0x4E0, struct.pack("<Q", SMODEL_INSTS_OBJ))
    for i in range(2):
        base = SMODEL_INSTS_OBJ + i * 0xD0
        w.write(base, b"\x00" * 0xD0)
        w.write(base + 0x04, struct.pack("<3f", 10.0 + i, 20.0, 30.0))
        w.write(base + 0x10, struct.pack("<9f", 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0))
        w.write(base + 0x34, struct.pack("<f", 2.0))


def draw_tris_setup(same_ib=False, with_arg=True):
    def run(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev_ctx = model.new("ID3D11DeviceContext")
        ib = model.new("ID3D11Resource")
        vb = model.new("ID3D11Resource")
        w.write(CMD_STATE_OBJ, b"\x00" * 0x5420)
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", dev_ctx))
        w.write(CMD_STATE_OBJ + 0xD8, struct.pack("<Q", ib if same_ib else 0))
        w.write(CMD_STATE_OBJ + 0x11D8, struct.pack("<Q", TECH_OBJ + 16))
        w.write(TECH_OBJ + 16, b"\x00" * 0x28)
        w.write(TECH_OBJ + 16 + 0x18, struct.pack("<B", 1 if with_arg else 0))
        w.write(TECH_OBJ + 16 + 0x20, struct.pack("<Q", SHADER_ARGS_OBJ))
        w.write(SHADER_ARGS_OBJ, struct.pack("<HH", 3 if with_arg else 0, 0))
        w.write(BSP_SURF_OBJ, b"\x00" * 0x50)
        w.write(BSP_SURF_OBJ + 0x38, struct.pack("<Q", vb))
        w.write(BSP_SURF_OBJ + 0x48, struct.pack("<Q", ib))
        w.write(BSP_RANGE_OBJ, b"\x00" * 0x30)
        w.write(BSP_RANGE_OBJ + 0x20, struct.pack("<HHH", 6, 24, 8))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


def draw_smodel_surf_setup(same_ib=False, cull=True):
    def run(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev_ctx = model.new("ID3D11DeviceContext")
        ib = model.new("ID3D11Resource")
        _smodel_inst_setup(w)
        w.write(CMD_STATE_OBJ, b"\x00" * 0x5420)
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", dev_ctx))
        w.write(CMD_STATE_OBJ + 0xD8, struct.pack("<Q", ib if same_ib else 0))
        w.write(CMD_STATE_OBJ + 0x11A8, struct.pack("<Q", CONST3_BUF))
        w.write(XSURF_OBJ, b"\x00" * 0x50)
        w.write(XSURF_OBJ + 0x04, struct.pack("<HH", 16, 8))
        w.write(XSURF_OBJ + 0x48, struct.pack("<Q", ib))
        w.write(SMODEL_INDICES_OBJ, struct.pack("<HH", 0, 1))
        w.write(SMODEL_DRAWSURF_OBJ, b"\x00" * 0x48)
        w.write(SMODEL_DRAWSURF_OBJ + 0x10, struct.pack("<I", 2))
        w.write(SMODEL_DRAWSURF_OBJ + 0x18, struct.pack("<Q", SMODEL_INDICES_OBJ))
        w.write(SMODEL_DRAWSURF_OBJ + 0x2C, struct.pack("<3f", 1.0, 2.0, 3.0))
        w.write(SMODEL_DRAWSURF_OBJ + 0x38, struct.pack("<f", 100.0 if cull else 0.0))
        w.write(SMODEL_DRAWSURF_OBJ + 0x40, struct.pack("<Q", XSURF_OBJ))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


def smodel_world_setup():
    def run(w):
        _smodel_inst_setup(w)
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        w.write(SOURCE_STATE_OBJ + 0x1AC0, struct.pack("<3f", 1.0, 2.0, 3.0))
    return run


def smodel_nonopt_setup(count=2):
    def run(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        _smodel_inst_setup(w)
        dyn_vb = model.new("ID3D11Resource")
        w.write(CMD_STATE_OBJ, b"\x00" * 0x5420)
        w.write(CMD_STATE_OBJ + 0x5410, struct.pack("<Q", BACKEND_OBJ))
        w.write(BACKEND_OBJ + 0x4BE9D8, struct.pack("<Q", DYN_VB_STATE_OBJ))
        w.write(DYN_VB_STATE_OBJ + 0x08, struct.pack("<Q", dyn_vb))
        w.write(CMD_STATE_OBJ + 0x11D8, struct.pack("<Q", TECH_OBJ + 16))
        w.write(TECH_OBJ + 16, b"\x00" * 0x28)
        w.write(XSURF_OBJ, b"\x00" * 0x50)
        w.write(XSURF_OBJ + 0x04, struct.pack("<HH", 12, 4))
        w.write(XSURF_OBJ + 0x10, struct.pack("<Q", BUF_BASE + 0xD200))
        w.write(XSURF_OBJ + 0x30, struct.pack("<Q", BUF_BASE + 0xD300))
        w.write(SMODEL_LIST_OBJ, struct.pack("<IIQ", count, 0, XSURF_OBJ))
        w.write(SMODEL_LIST_OBJ + 0x10, struct.pack("<HH", 0, 1))
        next_off = 0x10 + ((count + 1) >> 1) * 4
        w.write(SMODEL_LIST_OBJ + next_off, struct.pack("<I", 0))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run



CASES += [
    {"name": "Load_IndexBuffer", "ret": "void", "builds": STORE,
     "inputs": [{"args": [OUT_PTR_OBJ, PROG_BYTES, 16], "setup": static_buf_setup(en, b)}
                for en in (False, True) for b in (0, 1)]},
    {"name": "Load_VertexBuffer", "ret": "void", "builds": STORE,
     "inputs": [{"args": [OUT_PTR_OBJ, ptr, 64], "setup": static_buf_setup(en, b)}
                for en in (False, True) for ptr in (0, PROG_BYTES) for b in (0, 1)]},
    {"name": "R_InitDynamicVertexBufferState", "ret": "void", "builds": STORE,
     "inputs": [{"args": [VB_STATE_OBJ, 256], "setup": static_buf_setup(en, b)}
                for en in (False, True) for b in (0, 1)]},
    {"name": "R_InitSkinnedVertexBuffers", "ret": "void", "builds": STORE,
     "fakes": {"Store_SkinVirtualAlloc": lambda mu: ALLOC_MEM, "Store_SkinAllocFatal": lambda mu: None},
     "observe": {"Store_SkinVirtualAlloc": "i", "Store_SkinAllocFatal": ""},
     "inputs": [{"args": [SKIN_DEF_OBJ], "setup": static_buf_setup(en, b)}
                for en in (False, True) for b in (0, 1)]},
    {"name": "R_ShutdownSkinnedVertexBuffers", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [], "setup": skin_shutdown_setup(m)} for m in range(4)]},
    {"name": "Store_ResetWorldMatrix", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": source_view_setup(0, 0)}]},
    {"name": "Store_Set3DView", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": source_view_setup(m, f)}
                for m in (0, 1) for f in (0, 0x3F800000, 0x7FC00000)]},
    {"name": "R_SetRenderTarget", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_CTX_OBJ, nid], "setup": rt_clear_setup(oid, nid)}
                for oid in (0, 1) for nid in (0, 1, 2)]},
    {"name": "Store_ClearScreen", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ, mask, CLEAR_COLOR_OBJ, ("f", 0.75), 3], "setup": rt_clear_setup(1, 1)}
                for mask in (0, 1, 4, 7)]},
    {"name": "R_SetState", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ, MAT_STATES_OBJ], "setup": pass_decl_setup(True, True, True, True, 0, 0, 0)}]},
    {"name": "R_SetStreamSource", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ + 0xD0, 0x3000, 16, 32], "setup": cmd_state_setup(0, m)} for m in range(8)]},
    {"name": "R_HW_ForceSamplerState", "ret": "void", "builds": STORE,
     "inputs": [{"args": [0x320A0040, 3, 0x72], "setup": sampler_setup(c, q, b)}
                for c in (False, True) for q in (0, 1, 2) for b in (0, 1)]},
    {"name": "R_UpdateVertexDecl", "ret": "void", "builds": STORE,
     "fakes": {"Com_Error": lambda mu: None}, "observe": {"Com_Error": "isiss"},
     "inputs": [{"args": [CMD_STATE_OBJ], "setup": pass_decl_setup(hl, sl, sv, True, 0, 0, 0)}
                for hl in (True, False) for sl in (False, True) for sv in (False, True)]},
    {"name": "R_SetupPass", "ret": "void", "builds": STORE,
     "fakes": {"R_SetPassShaderStableArguments": lambda mu: None},
     "observe": {"R_SetPassShaderStableArguments": "qiq"},
     "inputs": [{"args": [CMD_CTX_OBJ, 0], "setup": pass_decl_setup(True, True, True, sp, sc, 0, 0)}
                for sp in (False, True) for sc in (0, 3)]},
    {"name": "R_SetIndexDataIndexCount", "ret": "int", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [CMD_STATE_OBJ, PROG_BYTES, 12], "setup": pass_decl_setup(True, True, True, True, 0, u, b)}
                for u in (0, 8, 60) for b in (0, 1)]},
    {"name": "R_SetVertexData", "ret": "int", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [CMD_STATE_OBJ, PROG_BYTES, 2], "setup": pass_decl_setup(True, True, True, True, 0, u, b)}
                for u in (0, 4) for b in (0, 1)]},
]


# ---- Store gfx_d3d: shader arguments, view and draw state (the second renderer batch) -------------------------------------
WORLD_DRAW_PTR_VA = 0x1427E7328
CMD_INPUT_VA = 0x142C404F0
CODE_IMG_NAMES_VA = 0x1427F1B90
GRAY_IMG_PTR_VA = 0x142838218
DVAR_DEBUG_SHADER_VA = 0x1427E6FC0
DVAR_COLOR_MAP_VA = 0x1427E7048
DVAR_ALPHA_MAP_VA = 0x1427E6FA8
DVAR_NORMAL_MAP_VA = 0x1427E7078
DVAR_SPECULAR_MAP_VA = 0x1427E7000
DVAR_GLOSS_MAP_VA = 0x1427E70B0
DVAR_OCCLUSION_MAP_VA = 0x1427E70E8
DVAR_SCALE_VP_VA = 0x1427E7018

INPUT_ARG_OBJ = BUF_BASE + 0x13000
VP_OUT_OBJ = BUF_BASE + 0x14000
VEC4_ARG_OBJ = BUF_BASE + 0x14040
WORLD_DRAW_OBJ = BUF_BASE + 0x14100
PROBES_ARR_OBJ = BUF_BASE + 0x14200
PROBE_TEX_ARR_OBJ = BUF_BASE + 0x14400
SRF_TRIS_OBJ = BUF_BASE + 0x14500
ROUTING_ARG_OBJ = BUF_BASE + 0x14580
SOURCE_TBL_OBJ = BUF_BASE + 0x14600
VDECL_PTR_OBJ = BUF_BASE + 0x14680
TECH_SET_OBJ = BUF_BASE + 0x14700
SHADER_ARGS_OBJ = BUF_BASE + 0x14900
CONST_TABLE_OBJ = BUF_BASE + 0x14B00
TEX_TABLE_OBJ = BUF_BASE + 0x14C00
CODE_MAT_OUT_OBJ = BUF_BASE + 0x14D00
DVAR_DBG_BASE = BUF_BASE + 0x15000

PIPE_SIGS.update({
    ("ID3D11Device", 11 * 8): "pipip",
    ("ID3D11DeviceContext", 45 * 8): "ip",
})
PIPE_DUMPS.update({
    ("ID3D11DeviceContext", 45 * 8): {1: 16},
})


def init_source_setup(use_global_input, dbg_val, camera_view):
    def run(w):
        write_dvar(w, DVAR_DEBUG_SHADER_VA, DVAR_DBG_BASE, True, 6, dbg_val)
        inp_va = CMD_INPUT_VA if use_global_input else INPUT_ARG_OBJ
        for i in range(0xF30 // 4):
            w.write(inp_va + i * 4, struct.pack("<I", 0x3F000000 + (i % 7)))
        w.write(SOURCE_STATE_OBJ, bytes([0xAA]) * 0x200)
    return run


def debug_features_setup(c_idx, a_idx, n_val, s_idx, g_idx, o_idx, kind=None):
    """kind None keeps each dvar's own type (int, the normal map a float); otherwise every dvar is that type:
    "absent", "bool", "int", "float", "enum" or "string" (parsed by atoi/atof)."""
    def run(w):
        specs = ((DVAR_COLOR_MAP_VA, 0x80, 6, c_idx), (DVAR_ALPHA_MAP_VA, 0x100, 6, a_idx),
                 (DVAR_NORMAL_MAP_VA, 0x180, 2, n_val), (DVAR_SPECULAR_MAP_VA, 0x200, 6, s_idx),
                 (DVAR_GLOSS_MAP_VA, 0x280, 6, g_idx), (DVAR_OCCLUSION_MAP_VA, 0x300, 6, o_idx))
        for va, off, own, v in specs:
            obj = DVAR_DBG_BASE + off
            if kind is None:
                write_dvar(w, va, obj, True, own, v)
            elif kind == "absent":
                write_dvar(w, va, obj, False)
            elif kind == "string":
                w.write(obj + 0x40, (repr(float(v)) if own == 2 else str(int(v))).encode() + b"\0")
                write_dvar(w, va, obj, True, 8, obj + 0x40)
            elif kind == "float":
                write_dvar(w, va, obj, True, 2, float(v))
            else:
                write_dvar(w, va, obj, True, {"bool": 1, "enum": 7, "int": 6}[kind], 1 if kind == "bool" and v else int(v))
        for c in range(205, 211):
            w.write(SOURCE_STATE_OBJ + 0x18C0 + c * 2, struct.pack("<H", 3))
    return run


def viewport_setup(behavior, view_mode, scale):
    def run(w):
        write_dvar(w, DVAR_SCALE_VP_VA, DVAR_DBG_BASE + 0x380, True, 2, scale)
        w.write(SOURCE_STATE_OBJ + 0x1B10, struct.pack("<i", view_mode))
        w.write(SOURCE_STATE_OBJ + 0x1B28, struct.pack("<4i", 10, 20, 1280, 720))
        w.write(SOURCE_STATE_OBJ + 0x1B50, bytes([behavior]))
        w.write(SOURCE_STATE_OBJ + 0x1B54, struct.pack("<2i", 1920, 1080))
        w.write(SOURCE_STATE_OBJ + 0x1B5C, bytes([1]))
        w.write(VP_OUT_OBJ, struct.pack("<4i", 10, 20, 1280, 720))
        for i in range(8):
            w.write(SOURCE_STATE_OBJ + 0x1AA6 + i * 2, struct.pack("<H", 5 + i))
    return run


def code_const_vec4_setup(same):
    def run(w):
        vals = (1.25, -2.5, 3.75, 0.5)
        w.write(SOURCE_STATE_OBJ + 0x800 + 12 * 16, struct.pack("<4f", *vals))
        w.write(SOURCE_STATE_OBJ + 0x18C0 + 12 * 2, struct.pack("<H", 7))
        arg_vals = vals if same else (1.25, -2.5, 3.75, 1.0)
        w.write(VEC4_ARG_OBJ, struct.pack("<4f", *arg_vals))
    return run


def tex_override_setup(ovr_type):
    def run(w):
        cmd_state_setup(0, 1, 4, 6)(w)
        w.write(CMD_STATE_OBJ + 0x11C0, struct.pack("<Q", MAT_OBJ))
        for i in range(16):
            w.write(CMD_STATE_OBJ + 0x50 + i * 8, struct.pack("<Q", 0x4100 if (i in (2, 9)) else 0x4000 + i))
        ovr_base = BACKEND_OBJ + 0x4A89B0
        # Entry 0 (tail): prev = -1
        if ovr_type == 0:
            w.write(ovr_base, struct.pack("<hBBIQQQ", -1, 0, 0, 0xFFFF, MAT_OBJ, 0x4100, 0x4200))
        else:
            w.write(ovr_base, struct.pack("<hBBIQI4f", -1, 2, 0, 0xFFFF, 0, 10, 1.0, 2.0, 3.0, 4.0))
        w.write(SOURCE_STATE_OBJ + 0x800 + 10 * 16, struct.pack("<4f", 0.0, 0.0, 0.0, 0.0))
        w.write(SOURCE_STATE_OBJ + 0x18C0 + 10 * 2, struct.pack("<H", 1))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


def init_cmdbuf_state_setup():
    def run(w):
        sampler_setup(True, 1, 0)(w)
        ctx = struct.unpack("<Q", bytes(w.m.mu.mem_read(DX_VA + 0x10, 8)))[0]
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", ctx))
        w.write(CMD_STATE_OBJ, bytes([0x5A]) * 0xD0)
    return run


def bsp_probe_setup(decl_type, custom_flags, same_probe):
    def run(w):
        sampler_setup(True, 1, 0)(w)
        ctx = struct.unpack("<Q", bytes(w.m.mu.mem_read(DX_VA + 0x10, 8)))[0]
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", ctx))
        w.write(CMD_STATE_OBJ + 0xE0, struct.pack("<i", decl_type))
        for i in range(3):
            w.write(CMD_STATE_OBJ + 0xD0 + 0x28 + 8 * i, struct.pack("<Q", 0x3000 + i))
            w.write(CMD_STATE_OBJ + 0xD0 + 0x40 + 4 * i, struct.pack("<I", 4 + i))
            w.write(CMD_STATE_OBJ + 0xD0 + 0x18 + 4 * i, struct.pack("<I", 12 + i))
        w.write(WORLD_DRAW_OBJ + 0x8, struct.pack("<Q", PROBES_ARR_OBJ))
        w.write(WORLD_DRAW_OBJ + 0x10, struct.pack("<Q", PROBE_TEX_ARR_OBJ))
        w.write(WORLD_DRAW_OBJ + 0x48, struct.pack("<Q", 0xB000))
        w.write(WORLD_DRAW_OBJ + 0x60, struct.pack("<Q", 0xB001))
        w.write(WORLD_DRAW_PTR_VA, struct.pack("<Q", WORLD_DRAW_OBJ))
        w.write(SRF_TRIS_OBJ + 0xC, struct.pack("<i", 64))
        w.write(SRF_TRIS_OBJ + 0x1C, struct.pack("<i", 128))
        probe_tex_addr = PROBE_TEX_ARR_OBJ + 8
        w.write(probe_tex_addr, struct.pack("<Q", 0x7700))
        w.write(PROBES_ARR_OBJ + 0x58 + 0xC, struct.pack("<12f", *[float(i + 1) for i in range(12)]))
        pass_va = TECH_OBJ + 16
        w.write(pass_va + 0x1B, bytes([custom_flags]))
        w.write(CMD_STATE_OBJ + 0x11D8, struct.pack("<Q", pass_va))
        w.write(CMD_STATE_OBJ + 0xC8, struct.pack("<Q", probe_tex_addr if same_probe else 0))
        w.write(CMD_STATE_OBJ + 0x4C, struct.pack("<I", 0x72 if same_probe else 1))
        w.write(CMD_STATE_OBJ + 0x11A8, struct.pack("<Q", CB_SRC_BASE))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


def vertex_decl_setup(enabled, has_ff, busy):
    def run(w):
        model = setup_device(w, busy)
        model.results[("ID3D11Device", 11 * 8)] = lambda call: (
            call.write(RETRY_VA, struct.pack("<i", max(struct.unpack("<i", bytes(call.mu.mem_read(RETRY_VA, 4)))[0] - 1, 0)))
            or call.out_object(4, "ID3D11Resource") and 0
        )
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1 if enabled else 0)
        # 3 routing pairs: source 1->dest 1, source 0->dest 0, source 2->dest 5
        w.write(ROUTING_ARG_OBJ, bytes([1, 1, 0, 0, 2, 5]))
        # sourceTable entries (3 bytes each: stream, offset, format)
        w.write(SOURCE_TBL_OBJ, bytes([1, 0, 34, 0, 0, 2, 0xFF if has_ff else 0, 16, 28]))
        w.write(PROG_BYTES, b"DXBC" + bytes(60))
        w.write(VDECL_OBJ, bytes([2, 0, 0, 0, 0, 0, 0, 0]) + bytes([0, 0, 1, 1]) + bytes(28))
        w.write(VDECL_PTR_OBJ, struct.pack("<Q", VDECL_OBJ))
        w.write(VS_OBJ, struct.pack("<QQQI4x", STR_VS_OBJ, 0x8888, PROG_BYTES, 64))
        pass_va = TECH_OBJ + 16
        w.write(pass_va + 0x8, struct.pack("<Q", VS_OBJ))
    return run


def release_techset_setup(loaded):
    def run(w):
        model = setup_device(w, 0)
        ps_res = model.new("ID3D11Resource")
        vs_res = model.new("ID3D11Resource")
        decl_res = model.new("ID3D11Resource")
        w.write(PS_OBJ, struct.pack("<QQ", STR_VS_OBJ, ps_res))
        w.write(VS_OBJ, struct.pack("<QQ", STR_VS_OBJ, vs_res))
        w.write(VDECL_OBJ, bytes([1, 0, 1 if loaded else 0]) + bytes(0x25))
        for i in range(20):
            w.write(VDECL_OBJ + 0x28 + i * 8, struct.pack("<Q", decl_res if (loaded and i == 0) else 0))
        w.write(TECH_OBJ, struct.pack("<QHH4x", STR_MAT_OBJ, 0, 1))
        w.write(TECH_OBJ + 0x10, struct.pack("<QQQ", VDECL_OBJ, VS_OBJ, PS_OBJ) + bytes(0x10))
        w.write(TECH_SET_OBJ, bytes(0x130))
        w.write(TECH_SET_OBJ + 0x10, struct.pack("<Q", TECH_OBJ))
    return run


def pixel_args_input(*kinds):
    """A pass's stable arguments of these kinds (below 5: not the pixel shader's), the material constants found third."""
    def run(w):
        shader_args_setup(False, False, False)(w)
        consts = b"".join(struct.pack("<I12s4f", 0x1000 + n, b"c", n, n + 0.5, n + 1.5, n + 2.5) for n in range(3))
        w.write(CONST_TABLE_OBJ, consts)
        for n, kind in enumerate(kinds):
            value = {5: struct.pack("<II", 5 | (1 << 24), 0), 7: struct.pack("<Q", CONST_TABLE_OBJ + 0x10 + 0x20 * (n % 3))}
            data = value.get(kind, struct.pack("<II", 0x1000 + n % 3, 0))
            w.write(SHADER_ARGS_OBJ + 0x40 + 16 * n, struct.pack("<HHHH", kind, 16 * n, 16, 0) + data)
    return {"args": [CMD_CTX_OBJ, len(kinds), SHADER_ARGS_OBJ + 0x40], "setup": run}


def shader_args_setup(is_matrix, cached, mature):
    def run(w):
        sampler_setup(True, 1, 0)(w)
        ctx = struct.unpack("<Q", bytes(w.m.mu.mem_read(DX_VA + 0x10, 8)))[0]
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", ctx))
        for i in range(4):
            w.write(CMD_STATE_OBJ + 0x1190 + i * 8, struct.pack("<Q", CB_SRC_BASE + i * 0x400))
            w.write(CMD_STATE_OBJ + 0x32B0 + i * 8, struct.pack("<Q", CMD_STATE_OBJ + 0x11F0 + i * 0x400))
            w.write(CMD_STATE_OBJ + 0x5390 + i * 8, struct.pack("<Q", CMD_STATE_OBJ + 0x32D0 + i * 0x400))
            w.write(CMD_STATE_OBJ + 0x11B0 + i, bytes([0]))
        w.write(CODE_MAT_OUT_OBJ, struct.pack("<8f", *[float(i + 1) for i in range(8)]))
        w.write(SOURCE_STATE_OBJ + 0x800 + 5 * 16, struct.pack("<4f", 10.0, 20.0, 30.0, 40.0))
        w.write(SOURCE_STATE_OBJ + 0x18C0 + 5 * 2, struct.pack("<H", 9))
        w.write(SOURCE_STATE_OBJ + 0x1AA6, struct.pack("<H", 11))
        w.write(SOURCE_STATE_OBJ + 0x1530 + 2 * 8, struct.pack("<Q", 0x6100))
        w.write(SOURCE_STATE_OBJ + 0x16E8 + 2, bytes([0x72]))
        w.write(SOURCE_STATE_OBJ + 0x1720, struct.pack("<Q", BACKEND_OBJ))
        w.write(BACKEND_OBJ + 0x4C005C, struct.pack("<i", 1 if mature else 0))
        w.write(GRAY_IMG_PTR_VA, struct.pack("<Q", 0x6999))
        w.write(CONST_TABLE_OBJ, struct.pack("<I12s4f", 0x11223344, b"c0", 1.5, 2.5, 3.5, 4.5))
        w.write(TEX_TABLE_OBJ, struct.pack("<IBBBBBBH4xQ", 0x55667788, 0, 0, 0x72, 0, 1 if mature else 0, 0, 0, 0x6200))
        w.write(MAT_OBJ, struct.pack("<Q", STR_MAT_OBJ))
        w.write(MAT_OBJ + 0x1C, struct.pack("<I", 0x40000000))
        w.write(MAT_OBJ + 0x68, struct.pack("<QQ", TEX_TABLE_OBJ, CONST_TABLE_OBJ))
        w.write(CMD_STATE_OBJ + 0x11C0, struct.pack("<Q", MAT_OBJ))
        # Build MaterialShaderArgument entries (16 bytes each)
        code_idx = 211 if is_matrix else 5
        row_cnt = 2 if is_matrix else 1
        raw_bits = code_idx | (row_cnt << 24)
        ver = 11 if is_matrix else 9
        tag = (raw_bits << 32) | ver
        w.write(CMD_STATE_OBJ + 0x11F0, struct.pack("<Q", tag if cached else 0))
        w.write(CMD_STATE_OBJ + 0x32D0, struct.pack("<Q", ((ver << 32) | raw_bits) if cached else 0))
        # arg[0]: code vertex const (type 3)
        w.write(SHADER_ARGS_OBJ, struct.pack("<HHHHII", 3, 0, 16 * row_cnt, 0, raw_bits, 0))
        # arg[1]: code pixel sampler (type 4)
        w.write(SHADER_ARGS_OBJ + 0x10, struct.pack("<HBBHHHII", 4, 1, 2, 0, 0, 2, 0, 0))
        pass_va = TECH_OBJ + 16
        w.write(pass_va + 0x18, bytes([0, 2, 0, 0]))
        w.write(pass_va + 0x20, struct.pack("<Q", SHADER_ARGS_OBJ))
        w.write(CMD_STATE_OBJ + 0x11D8, struct.pack("<Q", pass_va))
        # Pixel stable args at SHADER_ARGS_OBJ + 0x40: type 5 (code), type 6 (material), type 7 (literal)
        w.write(SHADER_ARGS_OBJ + 0x40, struct.pack("<HHHHII", 5, 0, 16, 0, 5 | (1 << 24), 0))
        w.write(SHADER_ARGS_OBJ + 0x50, struct.pack("<HHHHII", 6, 16, 16, 0, 0x11223344, 0))
        w.write(SHADER_ARGS_OBJ + 0x60, struct.pack("<HHHHQ", 7, 32, 16, 0, CONST_TABLE_OBJ + 0x10))
        # Vertex/sampler stable args at SHADER_ARGS_OBJ + 0x80: type 0, type 1, type 2, type 3, type 4
        w.write(SHADER_ARGS_OBJ + 0x80, struct.pack("<HHHHII", 0, 0, 16, 0, 0x11223344, 0))
        w.write(SHADER_ARGS_OBJ + 0x90, struct.pack("<HHHHQ", 1, 16, 16, 0, CONST_TABLE_OBJ + 0x10))
        w.write(SHADER_ARGS_OBJ + 0xA0, struct.pack("<HBBHHII", 2, 0, 1, 0, 0, 0x55667788, 0))
        w.write(SHADER_ARGS_OBJ + 0xB0, struct.pack("<HHHHII", 3, 32, 16, 0, 5 | (1 << 24), 0))
        w.write(SHADER_ARGS_OBJ + 0xC0, struct.pack("<HBBHHII", 4, 1, 2, 0, 0, 2, 0))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


SORTED_MATERIALS_VA = 0x14282E600
DEPTH_PREPASS_MAT_VA = 0x142838350
MODEL_LIGHT_INV_H_VA = 0x14444EA30

DRAWSURF_INFO_OBJ = BUF_BASE + 0xD400
SH_QUANT_OBJ = BUF_BASE + 0xD500
SH_OUT_OBJ = BUF_BASE + 0xD600
BSP_STREAM_OBJ = BUF_BASE + 0xD700
BSP_SURFACES_OBJ = BUF_BASE + 0xD800
BSP_PRIM_POS_OBJ = BUF_BASE + 0xDC00
VC_STATE3_OBJ = BUF_BASE + 0xDD00
LMAP_TEX_OBJ = BUF_BASE + 0xDE00
PREPASS_MAT_OBJ = BUF_BASE + 0xDF00


def mat_time_setup(cur_time=0.0):
    def run(w):
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        w.write(SOURCE_STATE_OBJ + 0x1B18, struct.pack("<f", 2.0))
        w.write(SOURCE_STATE_OBJ + 0x1B48, struct.pack("<f", cur_time))
    return run


BACKEND_TECH_OBJ = OBJECTS - 0xCC000
BACKEND_SCS_OBJ = OBJECTS - 0x4A0000

def tech_mat_setup(disable_shadow=0, base_tech=4, scs_used=0x5, state_flags=1):
    def run(w):
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        w.write(SOURCE_STATE_OBJ + 0x1720, struct.pack("<Q", BACKEND_TECH_OBJ if base_tech == 4 else BACKEND_SCS_OBJ))
        w.write(CMD_STATE_OBJ, b"\x00" * 0x5420)
        w.write(CMD_STATE_OBJ + 0x11A8, struct.pack("<Q", CONST3_BUF))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
        w.write(DRAWSURF_INFO_OBJ, b"\x00" * 0x38)
        w.write(DRAWSURF_INFO_OBJ + 0x0C, struct.pack("<B", base_tech))
        w.write(DRAWSURF_INFO_OBJ + 0x30, struct.pack("<i", disable_shadow))
        # primaryLightTechType[surfType=7][light=3] = 8
        w.write(BACKEND_TECH_OBJ + 0xDCC00 + (7 << 8) + 3, struct.pack("<B", 8))
        # ShaderConstantSet[1] at BACKEND_OBJ + 0x4A7DAC + 0x78
        scs = BACKEND_SCS_OBJ + 0x4A7DAC + 0x78
        for i in range(7):
            w.write(scs + i * 16, struct.pack("<4f", 1.0 + i, 2.0, 3.0, 4.0))
            w.write(scs + 0x70 + i, struct.pack("<B", 10 + i))
        w.write(scs + 0x77, struct.pack("<B", scs_used))
        # Material 2 & prepass material
        w.write(SORTED_MATERIALS_VA + 2 * 8, struct.pack("<Q", MAT_OBJ))
        w.write(DEPTH_PREPASS_MAT_VA, struct.pack("<Q", PREPASS_MAT_OBJ))
        for m in (MAT_OBJ, PREPASS_MAT_OBJ):
            w.write(m, b"\x00" * 0x90)
            w.write(m + 0x57, struct.pack("<B", state_flags))
            w.write(m + 0x60, struct.pack("<Q", TECH_SET_OBJ))
        w.write(TECH_SET_OBJ, b"\x00" * 0x130)
        for t in (1, 4, 7, 8, 18, 19):
            w.write(TECH_SET_OBJ + 0x10 + t * 8, struct.pack("<Q", TECH_OBJ))
    return run


def lighting_consts_setup():
    def run(w):
        w.write(MODEL_LIGHT_INV_H_VA, struct.pack("<f", 0.00390625))
        for addr in (0x1409B3A5C, 0x1409B32B4, 0x1409B3304, 0x1409B330C,
                     0x1408E2820, 0x140979900, 0x1408E28D0, 0x1408E28B0,
                     0x1409B4970, 0x1409B4D20, 0x1409B4FD0):
            w.write(addr, bytes(w.m.orig_pe_bytes(addr, 16))) if hasattr(w.m, "orig_pe_bytes") else None
        w.write(SH_QUANT_OBJ, struct.pack("<12H",
            0x8000, 0x4000, 0xC000, 0x0000,
            0x8000, 0x8000, 0x8000, 0x8000,
            0x2000, 0x6000, 0xA000, 0xE000))
    return run


def smodel_lit_setup(use_probe=1, lmap_vc=False):
    def run(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS)
        model.install(w.m)
        dev_ctx = model.new("ID3D11DeviceContext")
        ib = model.new("ID3D11Resource")
        vb0 = model.new("ID3D11Resource")
        lmap_vb = model.new("ID3D11Resource")
        _smodel_inst_setup(w)
        w.write(MODEL_LIGHT_INV_H_VA, struct.pack("<f", 0.00390625))
        for i in range(2):
            base = SMODEL_INSTS_OBJ + i * 0xD0
            w.write(base + 0x48, struct.pack("<HH", 5 + i, 0))
            w.write(base + 0x4C, struct.pack("<12H", *([0x8000] * 12)))
            w.write(base + 0x65, struct.pack("<BB", 128, 1))
            for l in range(4):
                w.write(base + 0x70 + l * 0x18 + 8, struct.pack("<Q", lmap_vb))
        w.write(WORLD_DRAW_PTR_VA, struct.pack("<Q", WORLD_DRAW_OBJ))
        w.write(WORLD_DRAW_OBJ + 0x08, struct.pack("<QQ", PROBES_ARR_OBJ, PROBE_TEX_ARR_OBJ))
        w.write(WORLD_DRAW_OBJ + 0x30, struct.pack("<Q", LMAP_TEX_OBJ))
        w.write(PROBES_ARR_OBJ + 0x58 + 0x0C, struct.pack("<12f", *([0.5] * 12)))
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        w.write(SOURCE_STATE_OBJ + 0x1720, struct.pack("<Q", BACKEND_TECH_OBJ))
        w.write(SOURCE_STATE_OBJ + 0x1AC0, struct.pack("<3f", 1.0, 2.0, 3.0))
        w.write(BACKEND_TECH_OBJ + 0xCC000, struct.pack("<4B", 1, 2, 0, 0))
        w.write(BACKEND_OBJ + 0x4BE9D8, struct.pack("<Q", DYN_VB_STATE_OBJ))
        w.write(DYN_VB_STATE_OBJ + 0x08, struct.pack("<Q", vb0))
        w.write(CMD_STATE_OBJ, b"\x00" * 0x5420)
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", dev_ctx))
        w.write(CMD_STATE_OBJ + 0x11A8, struct.pack("<Q", CONST3_BUF))
        w.write(CMD_STATE_OBJ + 0x11C0, struct.pack("<Q", MAT_OBJ))
        w.write(CMD_STATE_OBJ + 0x11D8, struct.pack("<Q", TECH_OBJ + 16))
        w.write(CMD_STATE_OBJ + 0x32C8, struct.pack("<Q", VC_STATE3_OBJ))
        w.write(CMD_STATE_OBJ + 0x5410, struct.pack("<Q", BACKEND_OBJ))
        w.write(MAT_OBJ, struct.pack("<Q", PROG_BYTES))
        w.write(TECH_OBJ + 16, b"\x00" * 0x28)
        w.write(TECH_OBJ + 16 + 0x08, struct.pack("<Q", VDECL_OBJ))
        w.write(TECH_OBJ + 16 + 0x1B, struct.pack("<BBB", use_probe, 2 if lmap_vc else 1, 3))
        w.write(VDECL_OBJ + 0x04, struct.pack("<BB", 0, 3))
        w.write(XSURF_OBJ, b"\x00" * 0x50)
        w.write(XSURF_OBJ + 0x04, struct.pack("<HHH", 16, 8, 4))
        w.write(XSURF_OBJ + 0x10, struct.pack("<Q", BUF_BASE + 0xD200))
        w.write(XSURF_OBJ + 0x30, struct.pack("<Q", BUF_BASE + 0xD300))
        w.write(XSURF_OBJ + 0x38, struct.pack("<Q", vb0))
        w.write(XSURF_OBJ + 0x48, struct.pack("<Q", ib))
        w.write(SMODEL_INDICES_OBJ, struct.pack("<HH", 0, 1))
        w.write(SMODEL_DRAWSURF_OBJ, b"\x00" * 0x48)
        w.write(SMODEL_DRAWSURF_OBJ + 0x10, struct.pack("<I", 2))
        w.write(SMODEL_DRAWSURF_OBJ + 0x18, struct.pack("<Q", SMODEL_INDICES_OBJ))
        w.write(SMODEL_DRAWSURF_OBJ + 0x28, struct.pack("<I", use_probe))
        w.write(SMODEL_DRAWSURF_OBJ + 0x2C, struct.pack("<4f", 1.0, 2.0, 3.0, 50.0))
        w.write(SMODEL_DRAWSURF_OBJ + 0x3C, struct.pack("<I", 0))
        w.write(SMODEL_DRAWSURF_OBJ + 0x40, struct.pack("<Q", XSURF_OBJ))
        w.write(SMODEL_LIST_OBJ, struct.pack("<IIQHH", 2, 0, XSURF_OBJ, 0, 1))
        w.write(SMODEL_LIST_OBJ + 0x14, struct.pack("<I", 0))
        w.write(VIEW_INFO_OBJ + 0x19C, struct.pack("<i", 0))
        w.write(DRAWSURF_INFO_OBJ, b"\x00" * 0x38)
        w.write(DRAWSURF_INFO_OBJ + 0x10, struct.pack("<Q", VIEW_INFO_OBJ))
        w.write(DRAWSURF_INFO_OBJ + 0x18, struct.pack("<4f", 1.0, 2.0, 3.0, 50.0))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


def bsp_draw_surfs_setup(flags=3):
    def run(w):
        smodel_lit_setup(1, False)(w)
        w.write(CMD_STATE_OBJ + 0x11D0, struct.pack("<Q", TECH_OBJ))
        w.write(TECH_OBJ + 0x08, struct.pack("<I", 8))
        w.write(MAT_OBJ + 0x60, struct.pack("<Q", TECH_SET_OBJ))
        w.write(TECH_SET_OBJ + 0x08, struct.pack("<B", 2))
        # two BSP surfaces at BSP_SURFACES_OBJ (0x60 bytes each)
        for i in range(2):
            s = BSP_SURFACES_OBJ + i * 0x60
            w.write(s, b"\x00" * 0x60)
            w.write(s + 0x0C, struct.pack("<i", 0))
            w.write(s + 0x1C, struct.pack("<i", 0))
            w.write(s + 0x28, struct.pack("<HHi", 12, 4, i * 12))
            w.write(s + 0x38, struct.pack("<BB", 1, 1))
        # primDrawSurfPos stream: count=2, padding=0, list=[0, 1], next count=0
        w.write(BSP_PRIM_POS_OBJ, struct.pack("<IIHHII", 2, 0, 0, 1, 0, 0))
        w.write(BSP_STREAM_OBJ, b"\x00" * 0x48)
        w.write(BSP_STREAM_OBJ + 0x00, struct.pack("<Q", BSP_PRIM_POS_OBJ))
        w.write(BSP_STREAM_OBJ + 0x28, struct.pack("<I", flags))
        w.write(BSP_STREAM_OBJ + 0x40, struct.pack("<Q", BSP_SURFACES_OBJ))
    return run


CASES += [
    {"name": "R_InitCmdBufSourceState", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, CMD_INPUT_VA if g else INPUT_ARG_OBJ, cv],
                 "setup": init_source_setup(g, dbg, cv)}
                for g in (False, True) for dbg in (0, 2, 6) for cv in (0, 1)]},
    {"name": "R_SetDebugShaderFeatures", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": debug_features_setup(c, a, n, 1, 3, 2)}
                for c, a, n in ((0, 0, 0.0), (2, 1, 1.0), (4, 2, 0.5))]
               + [{"args": [SOURCE_STATE_OBJ], "setup": debug_features_setup(2, 1, 0.75, 1, 3, 2, kind)}
                  for kind in ("absent", "bool", "int", "float", "enum", "string")]
               + [{"args": [SOURCE_STATE_OBJ], "setup": debug_features_setup(0, 0, 0.0, 0, 0, 0, "bool")}]},
    {"name": "R_GetViewport", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, VP_OUT_OBJ], "setup": viewport_setup(beh, vm, sc)}
                for beh in (0, 1) for vm in (1, 2) for sc in (1.0, 0.5)]},
    {"name": "R_UpdateViewport", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, VP_OUT_OBJ], "setup": viewport_setup(0, 1, 1.0)}]},
    {"name": "R_Set2D", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": viewport_setup(beh, vm, 1.0)}
                for beh in (0, 1) for vm in (1, 2)]},
    {"name": "R_UpdateCodeConstantFromVec4", "ret": "int", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, 12, VEC4_ARG_OBJ], "setup": code_const_vec4_setup(s)}
                for s in (False, True)]},
    {"name": "R_TextureOverride", "ret": "void", "builds": STORE,
     "inputs": [{"args": [BACKEND_OBJ, CMD_CTX_OBJ, 1, ovr_idx], "setup": tex_override_setup(t)}
                for ovr_idx in (-1, 0) for t in (0, 2)]},
    {"name": "R_InitCmdBufState", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ, BACKEND_OBJ], "setup": init_cmdbuf_state_setup()}]},
    {"name": "R_SetStreamsForBspSurface", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ + 0xD0, SRF_TRIS_OBJ], "setup": bsp_probe_setup(dt, 1, False)}
                for dt in (4, 5, 12)]},
    {"name": "R_SetReflectionProbe", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_CTX_OBJ, 1], "setup": bsp_probe_setup(4, cf, sp)}
                for cf in (0, 1) for sp in (False, True)]},
    {"name": "Material_BuildVertexDecl", "ret": "uint64", "builds": STORE,
     "inputs": [{"args": [ROUTING_ARG_OBJ, 3, SOURCE_TBL_OBJ, PROG_BYTES, 64],
                 "setup": vertex_decl_setup(True, ff, b)}
                for ff in (False, True) for b in (0, 1)]},
    {"name": "Load_BuildVertexDecl", "ret": "void", "builds": STORE,
     "inputs": [{"args": [VDECL_PTR_OBJ, TECH_OBJ + 16], "setup": vertex_decl_setup(en, False, 0)}
                for en in (False, True)]},
    {"name": "Material_ReleaseTechniqueSetResources", "ret": "void", "builds": STORE,
     "inputs": [{"args": [TECH_SET_OBJ], "setup": release_techset_setup(ld)} for ld in (False, True)]},
    {"name": "R_SetVertexShaderConstantFromCode", "ret": "void", "builds": STORE,
     "fakes": {"R_GetCodeMatrix": lambda mu: CODE_MAT_OUT_OBJ},
     "observe": {"R_GetCodeMatrix": "pii"},
     "inputs": [{"args": [CMD_CTX_OBJ, SHADER_ARGS_OBJ], "setup": shader_args_setup(m, c, False)}
                for m in (False, True) for c in (False, True)]},
    {"name": "R_SetupPassPerObjectArgs", "ret": "void", "builds": STORE,
     "fakes": {"R_GetCodeMatrix": lambda mu: CODE_MAT_OUT_OBJ},
     "inputs": [{"args": [CMD_CTX_OBJ], "setup": shader_args_setup(False, False, False)}]},
    {"name": "R_SetPassPixelShaderStableArguments", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_CTX_OBJ, 3, SHADER_ARGS_OBJ + 0x40], "setup": shader_args_setup(False, c, False)}
                for c in (False, True)] + [pixel_args_input(*kinds) for kinds in (
                    (0,), (4, 3, 0), (0, 4, 5), (3, 6), (0, 6, 6), (5, 5, 6, 7, 7), (7,), (7, 7, 7), (6, 7), (5,), (4, 5, 6, 7))]},
    {"name": "R_SetPassShaderStableArguments", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_CTX_OBJ, 5, SHADER_ARGS_OBJ + 0x80], "setup": shader_args_setup(False, False, m)}
                for m in (False, True)]},

    {"name": "R_BeginView", "ret": "void", "builds": STORE, "imports": MATH_IMPORTS,
     "inputs": [{"args": [SOURCE_STATE_OBJ, SCENE_DEF_OBJ, VIEW_PARMS_OBJ], "setup": matrix_setup(0, False, ft)}
                for ft in (0.0, 1.0, 2.0)]},
    {"name": "R_DeriveWorldViewMatrix", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": matrix_setup()}]},
    {"name": "R_DeriveProjectionMatrix", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": matrix_setup(dh)} for dh in (0, 0x40000000)]},
    {"name": "R_DeriveViewProjectionMatrix", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": matrix_setup(dh)} for dh in (0, 0x40000000)]},
    {"name": "R_DeriveWorldViewProjectionMatrix", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": matrix_setup(dh)} for dh in (0, 0x40000000)]},
    {"name": "R_GenerateWorldOutdoorLookupMatrix", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, OUT_MAT_OBJ], "setup": matrix_setup()}]},
    {"name": "R_DeriveCodeMatrix", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, SOURCE_STATE_OBJ, base_idx], "setup": matrix_setup()}
                for base_idx in (4, 8, 12, 16, 20, 24, 28)]},
    {"name": "R_GetCodeMatrix", "ret": "uint64", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, src_idx, row], "setup": matrix_setup(0, cached)}
                for src_idx in (215, 216, 217, 218, 223, 235) for row in (0, 2) for cached in (False, True)]},
    {"name": "R_DrawCall", "ret": "void", "builds": STORE, "imports": MATH_IMPORTS,
     "fakes": {"R_InitCmdBufState": lambda mu: None, "R_ShutdownCmdBufState": lambda mu: None},
     "inputs": [{"args": [DRAW_CB_STUB, 0x777, SOURCE_STATE_OBJ, VIEW_INFO_OBJ, VIEW_PARMS_OBJ, CMDBUF_OBJ],
                 "setup": draw_call_setup(hs)} for hs in (False, True)]},
    {"name": "R_DrawTriangles", "ret": "void", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetStreamSource": lambda mu: None,
               "R_SetVertexShaderConstantFromCode": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [CMD_CTX_OBJ, BSP_SURF_OBJ, BSP_RANGE_OBJ], "setup": draw_tris_setup(sib, wa)}
                for sib in (False, True) for wa in (False, True)]},
    {"name": "R_DrawStaticModelSurf", "ret": "void", "builds": STORE,
     "fakes": {"R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [SMODEL_DRAWSURF_OBJ, CMD_CTX_OBJ], "setup": draw_smodel_surf_setup(sib, cull)}
                for sib in (False, True) for cull in (False, True)]},
    {"name": "Store_SetStaticModelWorldMatrix", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SMODEL_INSTS_OBJ, SOURCE_STATE_OBJ], "setup": smodel_world_setup()}]},
    {"name": "R_DrawStaticModelDrawSurfNonOptimized", "ret": "void", "builds": STORE,
     "fakes": {"R_SetupPassPerObjectArgs": lambda mu: None, "R_UpdateVertexDecl": lambda mu: None,
               "R_SetIndexDataIndexCount": lambda mu: 4, "R_SetVertexData": lambda mu: 8,
               "R_SetStreamSource": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [SMODEL_LIST_OBJ, CMD_CTX_OBJ], "setup": smodel_nonopt_setup(c)} for c in (0, 2)]},
    {"name": "R_UpdateMaterialTime", "ret": "int", "builds": STORE, "imports": MATH_IMPORTS,
     "inputs": [{"args": [SOURCE_STATE_OBJ, 0x3F000000, 0x3E800000], "setup": mat_time_setup(ct)}
                for ct in (0.0, 0.5)]},
    {"name": "R_GetTechType", "ret": "uchar", "builds": STORE,
     "inputs": [{"args": [CMD_CTX_OBJ, DRAWSURF_INFO_OBJ, bt, 31577984687407104], "setup": tech_mat_setup(ds, bt)}
                for bt in (1, 4) for ds in (0, 1)]},
    {"name": "R_SetMaterial", "ret": "int", "builds": STORE,
     "fakes": {"R_SetShadowableLight": lambda mu: None},
     "inputs": [{"args": [CMD_CTX_OBJ, DRAWSURF_INFO_OBJ, 31577984687407104], "setup": tech_mat_setup(0, bt)}
                for bt in (1, 4)]},
    {"name": "R_SetStaticModelLightingConsts", "ret": "void", "builds": STORE,
     "inputs": [{"args": [5, 128, SH_QUANT_OBJ, SH_OUT_OBJ, SH_OUT_OBJ + 16, SH_OUT_OBJ + 32, SH_OUT_OBJ + 48],
                 "setup": lighting_consts_setup()}]},
    {"name": "R_DrawStaticModelLitNoPrepass", "ret": "void", "builds": STORE,
     "fakes": {"R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [SMODEL_DRAWSURF_OBJ, CMD_CTX_OBJ], "setup": smodel_lit_setup(up, False)}
                for up in (0, 1)]},
    {"name": "R_DrawStaticModelLitLightmapVCNoPrepass", "ret": "void", "builds": STORE,
     "fakes": {"R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [SMODEL_DRAWSURF_OBJ, CMD_CTX_OBJ], "setup": smodel_lit_setup(up, True)}
                for up in (0, 1)]},
    {"name": "R_DrawStaticModelsLit", "ret": "void", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetStreamSource": lambda mu: None,
               "R_DrawStaticModelLitLightmapVCNoPrepass": lambda mu: None,
               "R_DrawStaticModelLitNoPrepass": lambda mu: None, "R_DrawStaticModelSurf": lambda mu: None},
     "inputs": [{"args": [SMODEL_LIST_OBJ, CMD_CTX_OBJ, DRAWSURF_INFO_OBJ], "setup": smodel_lit_setup(1, lvc)}
                for lvc in (False, True)]},
    {"name": "R_DrawStaticModels", "ret": "void", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetStreamSource": lambda mu: None,
               "R_DrawStaticModelSurf": lambda mu: None},
     "inputs": [{"args": [SMODEL_LIST_OBJ, CMD_CTX_OBJ, DRAWSURF_INFO_OBJ], "setup": smodel_lit_setup(1, False)}]},
    {"name": "R_DrawStaticModelsSkinnedDrawSurfLighting", "ret": "void", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetIndexDataIndexCount": lambda mu: 0,
               "R_SetVertexData": lambda mu: 0, "R_SetStreamSource": lambda mu: None,
               "R_SetReflectionProbe": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [SMODEL_DRAWSURF_OBJ, CMD_CTX_OBJ], "setup": smodel_lit_setup(1, False)}]},
    {"name": "R_DrawStaticModelsSkinnedDrawSurf", "ret": "void", "builds": STORE,
     "fakes": {"R_SetupPassPerObjectArgs": lambda mu: None,
               "R_DrawStaticModelsSkinnedDrawSurfLighting": lambda mu: None},
     "inputs": [{"args": [SMODEL_LIST_OBJ, CMD_CTX_OBJ, DRAWSURF_INFO_OBJ], "setup": smodel_lit_setup(1, False)}]},
    {"name": "R_DrawBspDrawSurfsLit", "ret": "void", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetStreamsForBspSurface": lambda mu: None,
               "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [BSP_STREAM_OBJ, CMD_STATE_OBJ], "setup": bsp_draw_surfs_setup(fl)} for fl in (0, 3)]},
    {"name": "R_DrawBspDrawSurfs", "ret": "void", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetStreamsForBspSurface": lambda mu: None,
               "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [BSP_STREAM_OBJ, CMD_STATE_OBJ], "setup": bsp_draw_surfs_setup(0)}]},
]
# ---- Store gfx_d3d: Batch 4 (XModel rigid surfaces, model lighting, placement, shadowable light, Tess lists) ----
QUAT_OBJ = BUF_BASE + 0xE000
AXIS_OUT_OBJ = BUF_BASE + 0xE020
PLACEMENT_OBJ = BUF_BASE + 0xE060
SH_IN_OBJ = BUF_BASE + 0xE0A0
SH_VIS_ARR_OBJ = BUF_BASE + 0xE100
DRAWSURF_LIST_OBJ = BUF_BASE + 0xE300
LIST_ARGS_OBJ = BUF_BASE + 0xE380
G_KEEP_XYZ_VA = 0x143012E80
BACKEND_BSS_OBJ = 0x143500000


def quat_placement_setup(same_placement=False):
    def run(w):
        q = (0.25, -0.5, 0.75, 0.35355338)
        w.write(QUAT_OBJ, struct.pack("<4f", *q))
        w.write(AXIS_OUT_OBJ, b"\x00" * 36)
        w.write(PLACEMENT_OBJ, struct.pack("<4f3ff", *q, 10.0, 20.0, 30.0, 2.5))
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        w.write(SOURCE_STATE_OBJ + 0x1AC0, struct.pack("<4f", 1.0, 2.0, 3.0, 1.0))
        w.write(SOURCE_STATE_OBJ + 0x1AD8, struct.pack("<Q", PLACEMENT_OBJ if same_placement else 0))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))
    return run


def shadowable_light_setup(light_type=1, has_shadow_map=1, same_lookup=False):
    def run(w):
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        w.write(SOURCE_STATE_OBJ + 0x1720, struct.pack("<Q", BACKEND_BSS_OBJ))
        w.write(SOURCE_STATE_OBJ + 0x1AD0, struct.pack("<I", 1 if same_lookup else 0))
        # shadowableLights[1] at BACKEND_BSS_OBJ + 0x4C0070 + 0x160
        light_va = BACKEND_BSS_OBJ + 0x4C0070 + 0x160
        w.write(light_va, b"\x00" * 0x160)
        w.write(light_va + 0x00, struct.pack("<B", light_type))
        w.write(light_va + 0x3C, struct.pack("<I", 1))
        w.write(light_va + 0x150, struct.pack("<Q", 0x9900))
        w.write(BACKEND_BSS_OBJ + 0x4A6C98 + 1, struct.pack("<B", has_shadow_map))
        # sunShadow.lookupMatrix at BACKEND_BSS_OBJ + 0x4D6090
        w.write(BACKEND_BSS_OBJ + 0x4D6090, struct.pack("<16f", *[float(i + 1) for i in range(16)]))
        # spotShadows[1] at BACKEND_BSS_OBJ + 0x4D6510 + 0x1F0
        spot_va = BACKEND_BSS_OBJ + 0x4D6510 + 0x1F0
        w.write(spot_va + 0x150, struct.pack("<16f", *[float(i + 10) for i in range(16)]))
        w.write(spot_va + 0x1A0, struct.pack("<f", 0.75))
        w.write(spot_va + 0x1C8, struct.pack("<Q", 0x8800))
        w.write(spot_va + 0x1D0, struct.pack("<4f", 0.1, 0.2, 0.3, 0.4))
    return run


def encode_sh_setup(values=(-20.0, -16.0, -8.0, 0.0, 4.0, 8.0, 16.0, 25.0, -4.5, 0.25, 12.75, -0.125)):
    def run(w):
        w.write(SH_IN_OBJ, struct.pack("<12f", *values))
        w.write(SH_QUANT_OBJ, b"\x00" * 0x18)
    return run


def model_lighting_source_setup():
    def run(w):
        w.write(MODEL_LIGHT_INV_H_VA + 0x00, struct.pack("<fI", 0.00390625, 2))
        w.write(MODEL_LIGHT_INV_H_VA + 0x48, struct.pack("<Q", SH_VIS_ARR_OBJ))
        for i in range(6):
            entry = SH_VIS_ARR_OBJ + i * 0x34
            w.write(entry, struct.pack("<13f", *[float(i + j * 0.25) for j in range(13)]))
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
    return run


def xmodel_surf_setup(ent_idx0=1, ent_idx1=1, same_key=True, base_tech=4):
    def run(w):
        smodel_lit_setup(1, False)(w)
        model_lighting_source_setup()(w)
        w.write(G_KEEP_XYZ_VA, struct.pack("<4I", 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0))
        w.write(SOURCE_STATE_OBJ + 0x1720, struct.pack("<Q", BACKEND_BSS_OBJ))
        w.write(SOURCE_STATE_OBJ + 0x1AC0, struct.pack("<4f", 1.0, 2.0, 3.0, 1.0))
        w.write(SOURCE_STATE_OBJ + 0x1AE8, struct.pack("<I", 0))
        w.write(SOURCE_STATE_OBJ + 0x1B18, struct.pack("<f", 2.0))
        w.write(SOURCE_STATE_OBJ + 0x1B48, struct.pack("<ff", 0.5, 0.25))
        # GfxEntity[1] and GfxEntity[2] at BACKEND_BSS_OBJ + 0x4A6DA8
        ent1 = BACKEND_BSS_OBJ + 0x4A6DA8 + 1 * 0x10
        ent2 = BACKEND_BSS_OBJ + 0x4A6DA8 + 2 * 0x10
        w.write(ent1, struct.pack("<Iffi", 0, 0.5, 0.25, 3))
        w.write(ent2, struct.pack("<Iffi", 0, 0.5, 0.25, 5))
        # Two GfxModelRigidSurface entries at BACKEND_BSS_OBJ + 0x100 (offset/4 = 0x40) and + 0x200 (offset/4 = 0x80)
        q = (0.25, -0.5, 0.75, 0.35355338)
        for idx, (off, eidx) in enumerate(((0x100, ent_idx0), (0x200, ent_idx1))):
            ms = BACKEND_BSS_OBJ + off
            w.write(ms, b"\x00" * 0x80)
            w.write(ms + 0x00, struct.pack("<iI", -17, 0))  # 1 piece (-16 - (-17) = 1)
            w.write(ms + 0x08, struct.pack("<Q", XSURF_OBJ))
            w.write(ms + 0x1A, struct.pack("<HHB", eidx, 5, 0))
            w.write(ms + 0x28, struct.pack("<4f3ffHHHH", *q, 10.0 + idx, 20.0, 30.0, 2.0, 0, 16, 8, 0))
        ds0 = (0x0100000000000000 | (1 << 25) | 0x40)
        ds1 = (0x0100000000000000 if same_key else 0x0200000000000000) | (1 << 25) | 0x80
        w.write(DRAWSURF_LIST_OBJ, struct.pack("<QQ", ds0, ds1))
        w.write(DRAWSURF_INFO_OBJ, b"\x00" * 0x38)
        w.write(DRAWSURF_INFO_OBJ + 0x00, struct.pack("<QI", DRAWSURF_LIST_OBJ, 2))
        w.write(DRAWSURF_INFO_OBJ + 0x0C, struct.pack("<B", base_tech))
        w.write(DRAWSURF_INFO_OBJ + 0x10, struct.pack("<Q", VIEW_INFO_OBJ))
        w.write(DRAWSURF_INFO_OBJ + 0x2C, struct.pack("<i", 1 if base_tech == 4 else 0))
        w.write(LIST_ARGS_OBJ, struct.pack("<QQIIQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ, 0, 0, DRAWSURF_INFO_OBJ))
    return run


def tess_list_setup(base_tech=4, camera_view=1):
    def run(w):
        bsp_draw_surfs_setup(3)(w)
        xmodel_surf_setup(1, 1, True, base_tech)(w)
        w.write(SOURCE_STATE_OBJ + 0x1720, struct.pack("<Q", BACKEND_BSS_OBJ))
        w.write(SOURCE_STATE_OBJ + 0x1AE8, struct.pack("<I", 0x40000000))
        w.write(SOURCE_STATE_OBJ + 0x1B0C, struct.pack("<i", camera_view))
        w.write(DRAWSURF_INFO_OBJ + 0x0C, struct.pack("<B", base_tech))
        w.write(DRAWSURF_INFO_OBJ + 0x2C, struct.pack("<i", camera_view))
        # primDrawSurfsBuf at BACKEND_BSS_OBJ + 0x4C000; drawSurf low16 = 0x40 -> offset 0x40 * 8 = 0x200
        prim_va = BACKEND_BSS_OBJ + 0x4C000 + 0x40 * 8
        w.write(prim_va, struct.pack("<IIQHHII", 2, 0, XSURF_OBJ, 0, 1, 0, 0))
        w.write(WORLD_PTR_VA, struct.pack("<Q", WORLD_OBJ))
        w.write(WORLD_OBJ + 0x4D8, struct.pack("<QQ", BSP_SURFACES_OBJ, SMODEL_INSTS_OBJ))
        w.write(WORLD_DRAW_OBJ + 0x78, struct.pack("<Q", 0xB002))
        w.write(CMD_STATE_OBJ + 0x11C0, struct.pack("<Q", MAT_OBJ))
        w.write(CMD_STATE_OBJ + 0x11D0, struct.pack("<Q", TECH_OBJ))
    return run


TESS_PASS_OBJ = OBJECTS + 0xD400       # a MaterialPass for gfxCmdBufState.pass (state +0x11D8)
TESS_PASS_ARGS_OBJ = OBJECTS + 0xD480  # its arguments, 0x10 each


TESS_MTIME_CTL = OBJECTS + 0xD3F0  # test control: what the R_UpdateMaterialTime fake returns


def _tess_material_time_fake(mu):
    return struct.unpack("<I", bytes(mu.mem_read(TESS_MTIME_CTL, 4)))[0]


def tess_variant(base, key_bits=0, ent2=None, entity=None, preset42=None, pass_args=None, ent1=None, key2_bits=0,
                 material_time_changed=False, pass_flags=0, post=None):
    """Extra state for the XModel tessellation lists on top of base(): key_bits ORed into both draw surfaces (sort
    key bits 52-55 select the lighting constant, bits 18-24 a primary light), the second surface's entity index,
    entity record 1 (flags, materialTime, value, textureOverride) at backEndData +0x4A6DA8 + 16*index, consts[42]
    (source +0xEA0) preset, and pass_args = ((stable, perObject, perPrim), [argument types]) for the current pass
    (MaterialPass: stable/perObject/perPrim counts at +0x18/+0x19/+0x1A, args at +0x20)."""
    def run(w):
        base(w)
        ds = struct.unpack("<QQ", bytes(w.m.mu.mem_read(DRAWSURF_LIST_OBJ, 16)))
        w.write(DRAWSURF_LIST_OBJ, struct.pack("<QQ", ds[0] | key_bits, ds[1] | key_bits | key2_bits))
        if ent2 is not None:
            w.write(BACKEND_BSS_OBJ + 0x200 + 0x1A, struct.pack("<H", ent2))
        if ent1 is not None:
            w.write(BACKEND_BSS_OBJ + 0x100 + 0x1A, struct.pack("<H", ent1))
        w.write(TESS_MTIME_CTL, struct.pack("<I", 1 if material_time_changed else 0))
        if entity is not None:
            w.write(BACKEND_BSS_OBJ + 0x4A6DA8 + 0x10, struct.pack("<Iffi", *entity))
        if preset42 is not None:
            w.write(SOURCE_STATE_OBJ + 0xEA0, struct.pack("<4f", *preset42))
        if pass_args is not None:
            counts, types = pass_args
            w.write(TESS_PASS_OBJ, b"\0" * 0x28)
            w.write(TESS_PASS_OBJ + 0x18, bytes(counts) + bytes([pass_flags]))
            w.write(TESS_PASS_OBJ + 0x20, struct.pack("<Q", TESS_PASS_ARGS_OBJ))
            for i, t in enumerate(types):
                w.write(TESS_PASS_ARGS_OBJ + 0x10 * i, struct.pack("<HHHHI4x", t, 4 * i, 1, 0, i))
            w.write(CMD_STATE_OBJ + 0x11D8, struct.pack("<Q", TESS_PASS_OBJ))
        if post is not None:
            post(w)
    return run


# argument-loop shapes: every first-is-code, stop-on-other and count-runs-out case of the three loops
TESS_PASS_SHAPES = (((2, 1, 3), [3, 3, 0, 1, 3, 3]), ((2, 0, 2), [3, 5, 0, 5]), ((0, 0, 1), [2]),
                    ((1, 0, 0), [4]), ((1, 0, 2), [3, 1, 2]))
TESS_EXTRA_INPUTS = ([{"pass_args": shape} for shape in TESS_PASS_SHAPES]
                     + [{"key_bits": 7 << 52}, {"key_bits": (7 << 52) | (3 << 18)},
                        {"key_bits": 7 << 52, "entity": (0x40000000, 0.5, 0.0, -1), "preset42": (0.0, 0.0, 0.0, 0.0)},
                        {"key_bits": 7 << 52, "entity": (0, 0.5, 0.0, -1), "preset42": (0.0, 1.0, 0.0, 0.0)},
                        {"key_bits": 7 << 52, "entity": (0, 0.5, 0.0, -1), "preset42": (0.0, 0.0, 1.0, 0.0)},
                        {"key_bits": 7 << 52, "entity": (0, 0.5, 0.0, -1), "preset42": (0.0, 0.0, 0.0, 1.0)},
                        {"ent2": 2}, {"ent2": 0}, {"entity": (0x40000000, 0.75, 0.5, -1)},
                        {"ent1": 0}, {"ent1": 0, "ent2": 0}, {"key2_bits": 1 << 40}, {"key2_bits": 1 << 31},
                        {"key2_bits": 1 << 62}]
                     + [{"material_time_changed": True, "pass_args": shape} for shape in TESS_PASS_SHAPES])
# the same argument loops behind the other technique and camera-view paths: (base technique, camera view, shape)
TESS_BASE_PASS = [(bt, cv, shape) for bt, cv in ((1, 1), (1, 0), (4, 0)) for shape in TESS_PASS_SHAPES[:2] + TESS_PASS_SHAPES[4:]]


def mesh_extras(probe_entry=None, smodel_light=None, sampler_state=None, third=None, mesh1_type=None):
    """Mark-mesh and brush-model details: probe_entry fills g_worldDraw->lightmaps (+0x20, GfxLightmapArray, 0x10
    each) 0-3 with secondary images probe_entry + i; smodel_light sets static model 0's lighting handle (+0x48); sampler_state presets the state's
    reflection sampler bytes (+0xD sampler, +0x44 forced state); third adds a third draw surface key."""
    def run(w):
        if probe_entry is not None:
            w.write(WORLD_DRAW_PTR_VA, struct.pack("<Q", WORLD_DRAW_OBJ))
            w.write(WORLD_DRAW_OBJ + 0x20, struct.pack("<Q", WORLD_DRAW_OBJ + 0x200))
            for i in range(4):  # GfxLightmapArray[i]: primary, secondary
                w.write(WORLD_DRAW_OBJ + 0x200 + 0x10 * i, struct.pack("<QQ", 0, probe_entry + i))
        if smodel_light is not None:
            w.write(SMODEL_INSTS_OBJ + 0x48, struct.pack("<H", smodel_light))
        if sampler_state is not None:
            w.write(CMD_STATE_OBJ + 0xD, bytes([sampler_state[0]]))
            w.write(CMD_STATE_OBJ + 0x44, struct.pack("<I", sampler_state[1]))
            w.write(CMD_STATE_OBJ + 0xB8, struct.pack("<Q", sampler_state[2]))
        if mesh1_type is not None:  # FxMarkMeshData[1] (backEndData +0x4B59C0 + 0x18): model type and surface +0x12
            w.write(BACKEND_BSS_OBJ + 0x4B59C0 + 0x18 + 0x12, bytes([mesh1_type]))
        if third is not None:
            w.write(DRAWSURF_LIST_OBJ + 0x10, struct.pack("<Q", third))
            w.write(DRAWSURF_INFO_OBJ + 0x08, struct.pack("<I", 3))
    return run


CASES += [
    {"name": "UnitQuatToAxis", "ret": "void", "builds": STORE,
     "inputs": [{"args": [QUAT_OBJ, AXIS_OUT_OBJ], "setup": quat_placement_setup()}]},
    {"name": "R_SetObjectPlacement", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, PLACEMENT_OBJ], "setup": quat_placement_setup(sp)}
                for sp in (False, True)]},
    {"name": "R_SetBModelPlacement", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_CTX_OBJ, 0, PLACEMENT_OBJ], "setup": quat_placement_setup()}]},
    {"name": "R_SetShadowableLight", "ret": "void", "builds": STORE,
     "fakes": {"R_SetLightProperties": lambda mu: None},
     "inputs": [{"args": [SOURCE_STATE_OBJ, 1], "setup": shadowable_light_setup(lt, hsm, sl)}
                for lt in (1, 2) for hsm in (0, 1) for sl in (False, True)]},
    {"name": "R_EncodeLightingSH", "ret": "void", "builds": STORE,
     # every value inside, above and below the range, and mixes of them
     "inputs": [{"args": [SH_IN_OBJ, SH_QUANT_OBJ], "setup": encode_sh_setup(*v)}
                for v in ([()] + [([x] * 12,) for x in (0.0, 15.99, 17.0, -17.0, 16.0, -16.0, 1e30, -1e30)]
                          + [([random.Random(1000 * k + i).uniform(-20.0, 20.0) for i in range(12)],) for k in range(30)])]},
    {"name": "R_SetModelLightingForSource", "ret": "void", "builds": STORE,
     "inputs": [{"args": [5, SOURCE_STATE_OBJ], "setup": model_lighting_source_setup()}]},
    {"name": "R_DrawXModelSurfLitInternal", "ret": "uint", "builds": STORE,
     "fakes": {"R_SetReflectionProbe": lambda mu: None, "R_UpdateVertexDecl": lambda mu: None,
               "R_SetStreamSource": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [DRAWSURF_LIST_OBJ, 2, CMD_CTX_OBJ, DRAWSURF_INFO_OBJ],
                 "setup": xmodel_surf_setup(1, e1, sk, 4)}
                for e1 in (1, 2, 0) for sk in (True, False)]},
    {"name": "R_DrawXModelSurfCameraInternal", "ret": "uint", "builds": STORE,
     "fakes": {"R_DrawTriangles": lambda mu: None},
     "inputs": [{"args": [DRAWSURF_LIST_OBJ, 2, CMD_CTX_OBJ, DRAWSURF_INFO_OBJ],
                 "setup": xmodel_surf_setup(1, e1, True, bt)}
                for e1 in (1, 2, 0) for bt in (1, 2)]},
    {"name": "R_DrawXModelSurfInternal", "ret": "uint", "builds": STORE,
     "fakes": {"R_DrawTriangles": lambda mu: None},
     "inputs": [{"args": [DRAWSURF_LIST_OBJ, 2, CMD_CTX_OBJ, DRAWSURF_INFO_OBJ],
                 "setup": xmodel_surf_setup(1, 1, sk, bt)}
                for sk in (True, False) for bt in (1, 2)]},
    {"name": "R_TessStaticModelRigidList", "ret": "uint", "builds": STORE, "imports": MATH_IMPORTS,
     "fakes": {"R_SetPassPixelShaderStableArguments": lambda mu: None, "R_ChangeDepthRange": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_HW_ForceSamplerState": lambda mu: None,
               "R_DrawStaticModelsLit": lambda mu: None, "R_DrawStaticModels": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_list_setup(bt, 1)} for bt in (1, 4)]},
    {"name": "R_TessStaticModelSkinnedDrawSurfList", "ret": "uint", "builds": STORE,
     "fakes": {"R_SetPassPixelShaderStableArguments": lambda mu: None, "R_ChangeDepthRange": lambda mu: None,
               "R_DrawStaticModelsSkinnedDrawSurf": lambda mu: None, "R_DrawStaticModelDrawSurfNonOptimized": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_list_setup(bt, 1)} for bt in (1, 4)]},
    {"name": "R_TessTrianglesList", "ret": "uint", "builds": STORE,
     "fakes": {"R_SetPassPixelShaderStableArguments": lambda mu: None, "R_SetObjectPlacement": lambda mu: None,
               "R_ChangeDepthRange": lambda mu: None, "R_SetupPassPerObjectArgs": lambda mu: None,
               "R_HW_ForceSamplerState": lambda mu: None, "R_DrawBspDrawSurfsLit": lambda mu: None,
               "R_DrawBspDrawSurfs": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_list_setup(bt, 1)} for bt in (1, 4)]},
    {"name": "R_TessXModelRigidDrawSurfList", "ret": "uint", "builds": STORE,
     "observe": {"R_SetVertexShaderConstantFromCode": "xq"},
     "fakes": {"R_SetVertexShaderConstantFromCode": lambda mu: None, "R_TextureOverride": lambda mu: None, "R_UpdateMaterialTime": _tess_material_time_fake,
               "R_SetPassPixelShaderStableArguments": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_HW_ForceSamplerState": lambda mu: None,
               "R_DrawXModelSurfLitInternal": lambda mu: 2, "R_DrawXModelSurfCameraInternal": lambda mu: 2,
               "R_DrawXModelSurfInternal": lambda mu: 2},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_list_setup(bt, cv)}
                for bt in (1, 4) for cv in (0, 1)]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_list_setup(4, 1), **kw)}
                  for kw in TESS_EXTRA_INPUTS]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_list_setup(bt, cv), pass_args=shape)}
                  for bt, cv, shape in TESS_BASE_PASS]},
]

# ---- Store gfx_d3d: Batch 5 (Skinned XModels, Code/Rope/Glass/Mark/ParticleCloud Meshes, BModel, ResetModelLighting) ----
SCS_DEST_OBJ = BUF_BASE + 0xE400
SCS_SRC_OBJ = BUF_BASE + 0xE480
CLOUD_OBJ = BUF_BASE + 0xE500
SKINNED_VB_STATE_OBJ = BUF_BASE + 0xE580
CODE_MESH_DATA_OBJ = BUF_BASE + 0xE600
FREE_BITS_OBJ = BUF_BASE + 0xE680
ORIGINS_OBJ = BUF_BASE + 0xE780
SMODEL_LIGHT_GLOB_VA = 0x14444ED00
PARTICLE_VB_VA = 0x142C3E798
PARTICLE_IB_VA = 0x142C3E7A0


def scs_save_setup(used_mask=0x15):
    def run(w):
        w.write(SCS_DEST_OBJ, b"\xff" * 0x78)
        w.write(SCS_SRC_OBJ, b"\x00" * 0x78)
        w.write(SCS_SRC_OBJ + 0x70, struct.pack("<7BB", 10, 20, 30, 40, 50, 60, 70, used_mask))
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        for i, cidx in enumerate((10, 20, 30, 40, 50, 60, 70)):
            w.write(SOURCE_STATE_OBJ + 0x800 + cidx * 16,
                    struct.pack("<4f", float(i + 1), float(i + 2), float(i + 3), float(i + 4)))
    return run


def reset_model_lighting_setup(assigned_count=2):
    def run(w):
        w.write(MODEL_LIGHT_INV_H_VA + 0x30, struct.pack("<I", 4))
        w.write(MODEL_LIGHT_INV_H_VA + 0x40, struct.pack("<Q", ORIGINS_OBJ))
        for i in range(4):
            w.write(MODEL_LIGHT_INV_H_VA + 0x58 + i * 8, struct.pack("<Q", FREE_BITS_OBJ + i * 16))
            w.write(FREE_BITS_OBJ + i * 16, b"\x00" * 16)
        w.write(MODEL_LIGHT_INV_H_VA + 0x90, struct.pack("<I", 16))
        w.write(ORIGINS_OBJ, b"\x00" * 64)
        w.write(WORLD_PTR_VA, struct.pack("<Q", WORLD_OBJ))
        w.write(WORLD_OBJ + 0x4E0, struct.pack("<Q", SMODEL_INSTS_OBJ))
        for idx in (0, 1):
            w.write(SMODEL_INSTS_OBJ + idx * 0xD0 + 0x48, struct.pack("<H", 7 + idx))
        w.write(SMODEL_LIGHT_GLOB_VA + 0x4400, struct.pack("<HH", 0, 1))
        w.write(SMODEL_LIGHT_GLOB_VA + 0xF804, struct.pack("<I", assigned_count))
    return run


def particle_cloud_const_setup(uses_vel=False, diff_radius=True):
    def run(w):
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        # viewParms.viewMatrix at +0x1730
        w.write(SOURCE_STATE_OBJ + 0x1730, struct.pack("<16f",
            1.0, 0.0, 0.0, 0.0,
            0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 0.0,
            0.0, 0.0, 0.0, 1.0))
        q = (0.0, 0.0, 0.0, 1.0)
        r0 = 12.0
        r1 = 24.0 if diff_radius else 12.0
        w.write(CLOUD_OBJ, struct.pack("<4f3ff3f4B2fHHBBBB",
            *q, 1.0, 2.0, 3.0, 1.0,
            3.0, 4.0, 0.0,
            64, 128, 192, 255,
            r0, r1,
            16, 8, 1, 0, 0, 0))
    return run


def skinned_uncached_setup(has_ib=True, overflow=False):
    def run(w):
        smodel_lit_setup(1, False)(w)
        w.write(CMD_STATE_OBJ + 0x5410, struct.pack("<Q", BACKEND_BSS_OBJ))
        w.write(BACKEND_BSS_OBJ + 0x4BE9D8, struct.pack("<Q", SKINNED_VB_STATE_OBJ))
        used = 0x10000 if overflow else 0x100
        w.write(SKINNED_VB_STATE_OBJ, struct.pack("<iiQQ", used, 0x2000, 0xB100, 0))
        w.write(XSURF_OBJ + 0x04, struct.pack("<HHH", 8, 4, 0))
        w.write(XSURF_OBJ + 0x10, struct.pack("<Q", 0x9100))
        w.write(XSURF_OBJ + 0x30, struct.pack("<Q", 0x9200))
        w.write(XSURF_OBJ + 0x48, struct.pack("<Q", 0xB200 if has_ib else 0))
    return run


def skinned_modelsurf_setup(cached_offset=64):
    def run(w):
        skinned_uncached_setup(True, False)(w)
        w.write(SOURCE_STATE_OBJ + 0x1720, struct.pack("<Q", BACKEND_BSS_OBJ))
        w.write(BACKEND_BSS_OBJ + 0x4BE9C0, struct.pack("<Q", SKINNED_VB_STATE_OBJ))
        ms = BACKEND_BSS_OBJ + 0x100
        w.write(ms, b"\x00" * 0x28)
        w.write(ms + 0x00, struct.pack("<iI", cached_offset, 0))
        w.write(ms + 0x08, struct.pack("<Q", XSURF_OBJ))
        w.write(ms + 0x1A, struct.pack("<HHB", 1, 5, 0))
        w.write(ms + 0x20, struct.pack("<Q", 0x9300))
    return run


def tess_skinned_setup(base_tech=4, camera_view=1, cached=True):
    def run(w):
        tess_list_setup(base_tech, camera_view)(w)
        w.write(BACKEND_BSS_OBJ + 0x4BE9C0, struct.pack("<Q", SKINNED_VB_STATE_OBJ))
        w.write(BACKEND_BSS_OBJ + 0x4BE9D8, struct.pack("<Q", SKINNED_VB_STATE_OBJ))
        w.write(SKINNED_VB_STATE_OBJ, struct.pack("<iiQQ", 0x100, 0x2000, 0xB100, 0))
        q = (0.25, -0.5, 0.75, 0.35355338)
        for idx, off in enumerate((0x100, 0x200)):
            ms = BACKEND_BSS_OBJ + off
            w.write(ms, b"\x00" * 0x80)
            w.write(ms + 0x00, struct.pack("<iI", 64 if cached else -17, 0))
            w.write(ms + 0x08, struct.pack("<Q", XSURF_OBJ))
            w.write(ms + 0x1A, struct.pack("<HHB", 1, 5, 0))
            w.write(ms + 0x20, struct.pack("<Q", 0x9300))
            w.write(ms + 0x28, struct.pack("<4f3ffHHHH", *q, 10.0 + idx, 20.0, 30.0, 2.0, 0, 16, 8, 0))
    return run


def tess_mesh_setup(base_tech=4, viewmodel_flag=False, mark_type=0x40):
    def run(w):
        tess_list_setup(base_tech, 1)(w)
        # codeMeshPtr at BACKEND_BSS_OBJ + 0x122C00 -> CODE_MESH_DATA_OBJ
        w.write(BACKEND_BSS_OBJ + 0x122C00, struct.pack("<Q", CODE_MESH_DATA_OBJ))
        w.write(CODE_MESH_DATA_OBJ, b"\x00" * 0x40)
        w.write(CODE_MESH_DATA_OBJ + 0x10, struct.pack("<QQ", 0xB300, 0x9400))
        w.write(CODE_MESH_DATA_OBJ + 0x28, struct.pack("<Q", 0xB400))
        w.write(CODE_MESH_DATA_OBJ + 0x38, struct.pack("<I", 32))
        # markMesh at BACKEND_BSS_OBJ + 0x122C10
        mark_mesh = BACKEND_BSS_OBJ + 0x122C10
        w.write(mark_mesh, b"\x00" * 0x40)
        w.write(mark_mesh + 0x10, struct.pack("<QQ", 0xB500, 0x9500))
        w.write(mark_mesh + 0x28, struct.pack("<Q", 0xB600))
        w.write(mark_mesh + 0x38, struct.pack("<I", 44))
        # codeMeshes[0] and [1] at BACKEND_BSS_OBJ + 0x40000
        cm0 = BACKEND_BSS_OBJ + 0x40000
        cm1 = BACKEND_BSS_OBJ + 0x40000 + 0x18
        w.write(cm0, struct.pack("<IIQHHBBH", 2, 0, 0x9400, 0, 1, 0, 1, 5))
        w.write(cm1, struct.pack("<IIQHHBBH", 4, 0, 0x940C, 0, 0, 0, 1, 5))
        # codeMeshArgs[0] at BACKEND_BSS_OBJ + 0xDDC00 (first short = 5 for rope lightingHandle)
        w.write(BACKEND_BSS_OBJ + 0xDDC00, struct.pack("<HHfff", 5, 0, 2.0, 3.0, 4.0))
        # markMeshes[0] and [1] at BACKEND_BSS_OBJ + 0x4B59C0
        mm0 = BACKEND_BSS_OBJ + 0x4B59C0
        mm1 = BACKEND_BSS_OBJ + 0x4B59C0 + 0x18
        model_idx = 5 if mark_type == 0xC0 else 0
        w.write(mm0, struct.pack("<IIQHB5s", 2, 0, 0x9500, model_idx, mark_type, b"\x00" * 5))
        w.write(mm1, struct.pack("<IIQHB5s", 4, 0, 0x950C, model_idx, mark_type, b"\x00" * 5))
        # clouds[0] at BACKEND_BSS_OBJ + 0xDEC00
        q = (0.0, 0.0, 0.0, 1.0)
        w.write(BACKEND_BSS_OBJ + 0xDEC00, struct.pack("<4f3ff3f4B2fHHBBBB",
            *q, 5.0, 6.0, 7.0, 1.0,
            0.0, 0.0, 1.0,
            255, 128, 64, 255,
            10.0, 10.0,
            12, 4, 1, 0, 0, 0))
        w.write(PARTICLE_VB_VA, struct.pack("<Q", 0xB700))
        w.write(PARTICLE_IB_VA, struct.pack("<Q", 0xB800))
        vm_bit = 0x10000 if viewmodel_flag else 0
        ds0 = 0x0100000000000000 | (1 << 25) | vm_bit | 0
        ds1 = 0x0100000000000000 | (1 << 25) | vm_bit | 1
        w.write(DRAWSURF_LIST_OBJ, struct.pack("<QQ", ds0, ds1))
        w.write(DRAWSURF_INFO_OBJ + 0x00, struct.pack("<QI", DRAWSURF_LIST_OBJ, 2))
    return run


def tess_bmodel_setup(base_tech=4):
    def run(w):
        tess_list_setup(base_tech, 1)(w)
        w.write(SCS_SRC_OBJ, b"\x00" * 0x78)
        w.write(SCS_SRC_OBJ + 0x70, struct.pack("<7BB", 10, 0, 0, 0, 0, 0, 0, 1))
        w.write(SCS_SRC_OBJ + 0x00, struct.pack("<4f", 1.5, 2.5, 3.5, 4.5))
        # Two BModelSurface entries at BACKEND_BSS_OBJ + 0x100 (low16=0x40) and + 0x200 (low16=0x80)
        w.write(BACKEND_BSS_OBJ + 0x100, struct.pack("<QQQ", PLACEMENT_OBJ, BSP_SURFACES_OBJ, SCS_SRC_OBJ))
        w.write(BACKEND_BSS_OBJ + 0x200, struct.pack("<QQQ", PLACEMENT_OBJ, BSP_SURFACES_OBJ + 0x60, SCS_SRC_OBJ))
        q = (0.25, -0.5, 0.75, 0.35355338)
        w.write(PLACEMENT_OBJ, struct.pack("<4f3ff", *q, 10.0, 20.0, 30.0, 1.0))
        ds0 = 0x0100000000000000 | (1 << 25) | (1 << 16) | 0x40
        ds1 = 0x0100000000000000 | (1 << 25) | (1 << 16) | 0x80
        w.write(DRAWSURF_LIST_OBJ, struct.pack("<QQ", ds0, ds1))
    return run


CASES += [
    {"name": "RB_SaveCurrentShaderConstantSetValues", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SCS_DEST_OBJ, SOURCE_STATE_OBJ, SCS_SRC_OBJ], "setup": scs_save_setup(m)}
                for m in (0, 0x15, 0x7F)]},
    {"name": "R_ResetModelLighting", "ret": "void", "builds": STORE,
     "inputs": [{"args": [], "setup": reset_model_lighting_setup(ac)} for ac in (0, 2)]},
    {"name": "R_SetParticleCloudConstants", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, CLOUD_OBJ, uv], "setup": particle_cloud_const_setup(bool(uv), dr)}
                for uv in (0, 1) for dr in (True, False)]},
    {"name": "R_DrawXModelSkinnedUncached", "ret": "void", "builds": STORE,
     "fakes": {"R_SetIndexDataIndexCount": lambda mu: 12, "R_SetVertexData": lambda mu: 64,
               "R_SetStreamSource": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [CMD_CTX_OBJ, XSURF_OBJ, 0x9200, 0, 4, 8], "setup": skinned_uncached_setup(hib, ovf)}
                for hib in (True, False) for ovf in (False, True)]},
    {"name": "R_DrawXModelSkinnedModelSurf", "ret": "void", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetStreamSource": lambda mu: None,
               "R_DrawIndexedPrimitive": lambda mu: None, "R_DrawXModelSkinnedUncached": lambda mu: None},
     "inputs": [{"args": [CMD_CTX_OBJ, BACKEND_BSS_OBJ + 0x100], "setup": skinned_modelsurf_setup(co)}
                for co in (64, -1)]},
    {"name": "R_TessXModelSkinnedDrawSurfList", "ret": "uint", "builds": STORE,
     "observe": {"R_SetVertexShaderConstantFromCode": "xq"},
     "fakes": {"R_SetVertexShaderConstantFromCode": lambda mu: None, "R_SetObjectPlacement": lambda mu: None, "R_TextureOverride": lambda mu: None,
               "R_UpdateMaterialTime": _tess_material_time_fake, "R_SetPassPixelShaderStableArguments": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_SetReflectionProbe": lambda mu: None,
               "R_DrawXModelSkinnedModelSurf": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_skinned_setup(bt, cv, True)}
                for bt in (1, 4) for cv in (0, 1)]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_skinned_setup(4, 1, True), **kw)}
                  for kw in TESS_EXTRA_INPUTS]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_skinned_setup(bt, cv, True), pass_args=shape)}
                  for bt, cv, shape in TESS_BASE_PASS]},
    {"name": "R_TessXModelRigidSkinnedDrawSurfList", "ret": "uint", "builds": STORE,
     "observe": {"R_SetVertexShaderConstantFromCode": "xq"},
     "fakes": {"R_SetVertexShaderConstantFromCode": lambda mu: None, "R_SetPassPixelShaderStableArguments": lambda mu: None, "R_UpdateVertexDecl": lambda mu: None,
               "R_UpdateMaterialTime": _tess_material_time_fake, "R_SetReflectionProbe": lambda mu: None,
               "R_SetObjectPlacement": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_DrawXModelSkinnedUncached": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_skinned_setup(bt, cv, False)}
                for bt in (1, 4) for cv in (0, 1)]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_skinned_setup(4, 1, False), **kw)}
                  for kw in TESS_EXTRA_INPUTS]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_skinned_setup(bt, cv, False), pass_args=shape)}
                  for bt, cv, shape in TESS_BASE_PASS]},
    {"name": "R_TessCodeMeshList", "ret": "uint", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetPassPixelShaderStableArguments": lambda mu: None,
               "R_SetObjectPlacement": lambda mu: None, "R_SetStreamSource": lambda mu: None,
               "R_DrawIndexedPrimitive": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_mesh_setup(1, vm)} for vm in (False, True)]},
    {"name": "R_TessRopeMeshList", "ret": "uint", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetPassPixelShaderStableArguments": lambda mu: None,
               "R_SetObjectPlacement": lambda mu: None, "R_ChangeDepthRange": lambda mu: None,
               "R_SetStreamSource": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None,
               "R_SetReflectionProbe": lambda mu: None, "R_SetupPassPerObjectArgs": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_mesh_setup(bt, False)} for bt in (1, 4)]},
    {"name": "R_TessGlassMeshList", "ret": "uint", "builds": STORE,
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "R_SetPassPixelShaderStableArguments": lambda mu: None,
               "R_SetObjectPlacement": lambda mu: None, "R_ChangeDepthRange": lambda mu: None,
               "R_SetStreamSource": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None,
               "R_SetReflectionProbe": lambda mu: None, "R_SetupPassPerObjectArgs": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_mesh_setup(4, False)}]},
    {"name": "R_TessParticleCloudList", "ret": "uint", "builds": STORE,
     "fakes": {"R_SetParticleCloudConstants": lambda mu: None, "R_SetPassPixelShaderStableArguments": lambda mu: None,
               "R_UpdateVertexDecl": lambda mu: None, "R_ChangeDepthRange": lambda mu: None,
               "R_SetStreamSource": lambda mu: None, "R_SetObjectPlacement": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_mesh_setup(1, False)}]},
    {"name": "R_TessMarkMeshList", "ret": "uint", "builds": STORE,
     "observe": {"R_SetVertexShaderConstantFromCode": "xq"},
     "fakes": {"R_SetVertexShaderConstantFromCode": lambda mu: None, "R_UpdateMaterialTime": _tess_material_time_fake,
               "R_SetPassPixelShaderStableArguments": lambda mu: None, "R_SetObjectPlacement": lambda mu: None,
               "R_UpdateVertexDecl": lambda mu: None, "R_ChangeDepthRange": lambda mu: None,
               "R_SetStreamSource": lambda mu: None, "R_SetupPassPerObjectArgs": lambda mu: None,
               "R_DrawIndexedPrimitive": lambda mu: None, "R_HW_ForceSamplerState": lambda mu: None,
               "R_SetReflectionProbe": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_mesh_setup(bt, False, mt)}
                for bt in (1, 4) for mt in (0x00, 0x40, 0xC0)]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_mesh_setup(bt, False, mt), **kw)}
                  for bt in (1, 4) for mt in (0x40, 0xC0)
                  for kw in [{"pass_args": shape} for shape in TESS_PASS_SHAPES]
                            + [{"pass_args": shape, "material_time_changed": True} for shape in TESS_PASS_SHAPES]
                            + [{"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2}, {"key2_bits": 1 << 40},
                               {"key2_bits": 1 << 62}, {"key2_bits": 1 << 31}]]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_mesh_setup(bt, False, mt), **kw)}
                  for bt in (1, 4) for mt in (0x00, 0x40)
                  for kw in ({"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2, "post": mesh_extras(0xB0B0)},
                             {"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2,
                              "post": mesh_extras(0xB0B0, sampler_state=(0x62, 0x62, 0xB0B0))},
                             {"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2,
                              "post": mesh_extras(0xB0B0, sampler_state=(0x10, 0x62, 0xB0B0))},
                             {"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2, "key_bits": 0x1F << 16},
                             {"pass_args": TESS_PASS_SHAPES[0], "post": mesh_extras(smodel_light=0)},
                             {"pass_args": TESS_PASS_SHAPES[0], "post": mesh_extras(smodel_light=0, third=0x0100000002000001)},
                             {"pass_args": TESS_PASS_SHAPES[0], "material_time_changed": True,
                              "post": mesh_extras(smodel_light=0, third=0x0100000002000000)},
                             {"pass_args": TESS_PASS_SHAPES[0], "key2_bits": 1 << 40,
                              "post": mesh_extras(smodel_light=0, third=0x0100000002000001)},
                             {"pass_args": TESS_PASS_SHAPES[0], "key2_bits": 1 << 20, "post": mesh_extras(smodel_light=0)},
                             {"pass_args": TESS_PASS_SHAPES[0], "post": mesh_extras(mesh1_type=0x00 if mt else 0x40)})]},
    {"name": "R_TessBModel", "ret": "uint", "builds": STORE,
     "observe": {"R_SetVertexShaderConstantFromCode": "xq"},
     "fakes": {"R_SetVertexShaderConstantFromCode": lambda mu: None, "R_UpdateMaterialTime": _tess_material_time_fake,
               "R_SetPassPixelShaderStableArguments": lambda mu: None, "R_ChangeDepthRange": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_HW_ForceSamplerState": lambda mu: None,
               "R_SetReflectionProbe": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None,
               "R_SetBModelPlacement": lambda mu: None, "R_UpdateVertexDecl": lambda mu: None,
               "R_SetStreamsForBspSurface": lambda mu: None},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": tess_bmodel_setup(bt)} for bt in (1, 4)]
               + [{"args": [LIST_ARGS_OBJ], "setup": tess_variant(tess_bmodel_setup(bt), **kw)}
                  for bt in (1, 4)
                  for kw in [{"pass_args": shape} for shape in TESS_PASS_SHAPES]
                            + [{"pass_args": shape, "material_time_changed": True} for shape in TESS_PASS_SHAPES]
                            + [{"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2, "post": mesh_extras(0xB0B0)},
                               {"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2,
                                "post": mesh_extras(0xB0B0, sampler_state=(0x62, 0x62, 0xB0B1))},
                               {"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2,
                                "post": mesh_extras(0xB0B0, sampler_state=(0x10, 0x62, 0xB0B1))},
                               {"pass_args": TESS_PASS_SHAPES[0], "pass_flags": 2, "key_bits": 0x1E << 16},
                               {"key2_bits": 1 << 20}, {"key2_bits": 1 << 40}, {"key2_bits": 1 << 62}, {"key2_bits": 1 << 31},
                               {"pass_args": TESS_PASS_SHAPES[0], "key2_bits": 1 << 20},
                               {"pass_args": TESS_PASS_SHAPES[0], "key2_bits": 1 << 40},
                               # BModelSurface +0x10: the shader constant set, absent or with an empty mask (+0x77)
                               {"pass_args": TESS_PASS_SHAPES[0],
                                "post": lambda w: w.write(BACKEND_BSS_OBJ + 0x110, struct.pack("<Q", 0))},
                               {"pass_args": TESS_PASS_SHAPES[0], "post": lambda w: w.write(SCS_SRC_OBJ + 0x77, b"\0")}]]},
]

# ---- Store gfx_d3d: Batch 6 (shader constant set mapping, UI3D/QRCode constants, tess surface, 2D/3D render cmds, R_DrawSurfs*) ----
SCRIPTABLE_ARR_VA = 0x140A58AB0
SCRIPTABLE_BUILT_VA = 0x1427E729D
DISSOLVE_DVAR_VA = 0x1427E70C0
GLOBAL_SOURCE_VA = 0x142C46840
GLOBAL_STATE_VA = 0x142C41420
TESS_VA = 0x14283E660
R_GLOB_VA = 0x1427E7330

CONST_NAME_OBJ = BUF_BASE + 0xEC00
UI3D_BACKEND_OBJ = BUF_BASE + 0xEC40
QRCODE_BACKEND_OBJ = BUF_BASE + 0xED80
EXEC_STATE_OBJ = BUF_BASE + 0xEE80
CMD_BUF_DATA_OBJ = BUF_BASE + 0xEEA0
DISSOLVE_DVAR_OBJ = BUF_BASE + 0xEF60
# prim.constants buffers: clear of DRAWSURF_INFO_OBJ (BUF_BASE +0xD400), which the constant copies used to overwrite
CB0_BUF_OBJ = BUF_BASE + 0x38000
CB3_BUF_OBJ = BUF_BASE + 0x38A00


def scriptable_const_setup(built=False, pre_mapped=False, name_str="scriptVector0"):
    def run(w):
        w.write(SCRIPTABLE_BUILT_VA, struct.pack("<B", 1 if built else 0))
        if built:
            # populate first 3 entries of g_scriptableConstantArray
            w.write(SCRIPTABLE_ARR_VA + 0 * 0x18, struct.pack("<B7sQII", 106, b"\x00" * 7, CONST_NAME_OBJ + 0x20, 0x3D1F08B7, 0))
            w.write(SCRIPTABLE_ARR_VA + 2 * 0x18, struct.pack("<B7sQII", 169, b"\x00" * 7, CONST_NAME_OBJ, 0x99F31AF9, 0))
        w.write(CONST_NAME_OBJ, name_str.encode("ascii") + b"\x00")
        w.write(SCS_DEST_OBJ, b"\x00" * 0x78)
        if pre_mapped:
            w.write(SCS_DEST_OBJ + 0x70, struct.pack("<7BB", 0, 169, 0, 0, 0, 0, 0, 2))
    return run


def ui3d_qrcode_const_setup(has_data=True):
    def run(w):
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        w.write(UI3D_BACKEND_OBJ, b"\x00" * 0xFC)
        for i in range(6):
            w.write(UI3D_BACKEND_OBJ + 0x60 + i * 16, struct.pack("<4f", 0.1 * (i + 1), 0.2 * (i + 1), 0.5, 0.75))
        w.write(QRCODE_BACKEND_OBJ, b"\x00" * 0xC0)
        for i in range(12):
            w.write(QRCODE_BACKEND_OBJ + i * 16, struct.pack("<4f", 1.0 + i, 2.0 + i, 0.25, 0.5))
    return run


def global_tess_cmd_setup(view_mode=0, index_count=0, vp_dirty=False, scissor_en=False, cmd_type="clear"):
    def run(w):
        model = setup_device(w, 0)
        dev = model.new("ID3D11DeviceContext")
        w.write(GLOBAL_SOURCE_VA, b"\x00" * 0x1B70)
        w.write(GLOBAL_SOURCE_VA + 0x1B10, struct.pack("<i", view_mode))
        w.write(GLOBAL_SOURCE_VA + 0x1B28, struct.pack("<4i", 10, 20, 640, 480))
        w.write(GLOBAL_SOURCE_VA + 0x1B38, struct.pack("<4i", -5, 10, 200, 150))
        w.write(GLOBAL_SOURCE_VA + 0x1B54, struct.pack("<ii", 1280, 720))
        w.write(GLOBAL_SOURCE_VA + 0x1B5C, struct.pack("<BB", 1 if vp_dirty else 0, 1 if scissor_en else 0))
        w.write(GLOBAL_STATE_VA, b"\x00" * 0x5420)
        w.write(GLOBAL_STATE_VA + 0xD0, struct.pack("<Q", dev))
        w.write(GLOBAL_STATE_VA + 0x11C0, struct.pack("<Q", MAT_OBJ))
        w.write(GLOBAL_STATE_VA + 0x11C8, struct.pack("<B", 2))
        w.write(GLOBAL_STATE_VA + 0x11D0, struct.pack("<Q", TECH_OBJ))
        w.write(GLOBAL_STATE_VA + 0x11D8, struct.pack("<Q", TECH_OBJ + 0x10))
        w.write(GLOBAL_STATE_VA + 0x11E8, struct.pack("<ff", 0.0, 1.0))
        w.write(GLOBAL_STATE_VA + 0x53F0, struct.pack("<4i", 0, 0, 100, 100))
        w.write(GLOBAL_STATE_VA + 0x5400, struct.pack("<iB", 1, 2))
        w.write(GLOBAL_STATE_VA + 0x5410, struct.pack("<Q", BACKEND_BSS_OBJ))
        w.write(BACKEND_BSS_OBJ + 0x4BE9D8, struct.pack("<Q", SKINNED_VB_STATE_OBJ))
        w.write(SKINNED_VB_STATE_OBJ, struct.pack("<iiQQ", 0x100, 0x2000, 0xB100, 0))
        w.write(MAT_OBJ + 0x60, struct.pack("<Q", TECH_SET_OBJ))
        w.write(TECH_SET_OBJ + 0x10 + 2 * 8, struct.pack("<Q", TECH_OBJ))
        w.write(TECH_OBJ + 0x0A, struct.pack("<H", 1))
        w.write(TECH_OBJ + 0x10 + 0x18, struct.pack("<BBBB", 0, 0, 0, 0))
        w.write(TARGETS_VA + 2 * 32 + 0x18, struct.pack("<HH", 1280, 720))
        w.write(TARGETS_VA + 0x19 * 32 + 0x00, struct.pack("<Q", 0xA999))
        w.write(R_GLOB_VA + 0x24, struct.pack("<B", 2))
        w.write(TESS_VA + 0x3FFFC8, struct.pack("<iiiiB3si", index_count, 4 if index_count else 0, 0, 0, 0, b"\x00" * 3, 4))
        w.write(DRAW_CB_STUB, b"\xc3")
        w.write(EXEC_STATE_OBJ, struct.pack("<Q", CMD_BUF_DATA_OBJ))
        w.write(CMD_BUF_DATA_OBJ, b"\x00" * 0x90)
        if cmd_type == "stretchpic":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQ9fI", 0x38, 1, 0, 0, MAT_OBJ, 10.0, 20.0, 1.0, 100.0, 50.0, 0.0, 0.0, 1.0, 1.0, 0xFFFFFFFF))
        elif cmd_type == "fullscreen_quad":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQ4fI", 0x24, 2, 0, 0, MAT_OBJ, 0.0, 0.0, 1.0, 1.0, 0xFF804020))
        elif cmd_type == "constset":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBB", 0x7C, 3, 0))
            w.write(CMD_BUF_DATA_OBJ + 4 + 0x00, struct.pack("<4f", 1.0, 2.0, 3.0, 4.0))
            w.write(CMD_BUF_DATA_OBJ + 4 + 0x70, struct.pack("<7BB", 12, 0, 0, 0, 0, 0, 0, 1))
        elif cmd_type == "clear":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBBB2sf4f", 0x1C, 4, 0, 7, 1, b"\x00\x00", 1.0, 0.1, 0.2, 0.3, 1.0))
        elif cmd_type == "custom_const":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBI4f", 0x18, 5, 0, 46, 0.5, 0.25, 0.75, 1.0))
        elif cmd_type == "mat_color":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBB4f", 0x14, 6, 0, 0.2, 0.4, 0.6, 0.8))
        elif cmd_type == "begin_view":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBif3fQ", 0x20, 7, 0, 100, 0.1, 1.0, 2.0, 3.0, VIEW_PARMS_OBJ))
        elif cmd_type == "viewport":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBB4i", 0x14, 8, 0, 0, 0, 1920, 1080))
        elif cmd_type == "scissor_on":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBi4i", 0x18, 9, 0, 1, 16, 32, 320, 240))
        elif cmd_type == "scissor_off":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBi4i", 0x18, 9, 0, 0, 0, 0, 0, 0))
        elif cmd_type == "resolve_comp":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQ", 0x10, 10, 0, 0, DRAW_CB_STUB))
        elif cmd_type == "proj_2d":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBi", 0x08, 11, 0, 0))
        elif cmd_type == "proj_3d":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBi", 0x08, 11, 0, 1))
    return run


def draw_surfs_batch6_setup(base_tech=4, surf_type=0, has_tech=True, has_scs=False, vp_dirty=False, depth_hack=0):
    def run(w):
        tess_list_setup(base_tech, 1)(w)
        w.write(SOURCE_STATE_OBJ + 0x1AE8, struct.pack("<I", depth_hack))
        w.write(SOURCE_STATE_OBJ + 0x1B10, struct.pack("<i", 3))  # VIEW_MODE_3D
        w.write(SOURCE_STATE_OBJ + 0x1B54, struct.pack("<ii", 1280, 720))
        w.write(SOURCE_STATE_OBJ + 0x1B5C, struct.pack("<B", 1 if vp_dirty else 0))
        # prim.constants[0..3] at CMD_STATE_OBJ + 0xD0 + 0x10C0 = CMD_STATE_OBJ + 0x1190
        w.write(CMD_STATE_OBJ + 0x1190, struct.pack("<4Q", CB0_BUF_OBJ, CB3_BUF_OBJ, CB3_BUF_OBJ, CB3_BUF_OBJ))
        w.write(CB0_BUF_OBJ, b"\x00" * 0x990)
        w.write(CB3_BUF_OBJ, b"\x00" * 0x200)
        w.write(DISSOLVE_DVAR_VA, struct.pack("<Q", DISSOLVE_DVAR_OBJ))
        w.write(DISSOLVE_DVAR_OBJ + 0x20, struct.pack("<4f", 0.25, 0.5, 0.75, 1.0))
        if not has_tech:
            for t in range(36):
                w.write(TECH_SET_OBJ + 0x10 + t * 8, struct.pack("<Q", 0))
        # ShaderConstantSet[1] at BACKEND_BSS_OBJ + 0x4A7DAC + 0x78
        scs1 = BACKEND_BSS_OBJ + 0x4A7DAC + 0x78
        w.write(scs1, b"\x00" * 0x78)
        if has_scs:
            w.write(scs1 + 0x00, struct.pack("<4f", 9.0, 8.0, 7.0, 6.0))
            w.write(scs1 + 0x70, struct.pack("<7BB", 169, 0, 0, 0, 0, 0, 0, 1))
        scs_bits = (1 << 18) if has_scs else 0
        ds0 = (surf_type << 52) | (1 << 32) | (1 << 25) | scs_bits | 0
        ds1 = (surf_type << 52) | (1 << 32) | (1 << 25) | scs_bits | 2
        w.write(DRAWSURF_LIST_OBJ, struct.pack("<QQ", ds0, ds1))
        w.write(DRAWSURF_INFO_OBJ + 0x00, struct.pack("<QI", DRAWSURF_LIST_OBJ, 2))
        w.write(DRAWSURF_INFO_OBJ + 0x0C, struct.pack("<B", base_tech))
        w.write(DRAWSURF_INFO_OBJ + 0x10, struct.pack("<Q", VIEW_INFO_OBJ))
        w.write(VIEW_INFO_OBJ + 0x7C4, b"\x00" * 0x1BC)
        w.write(WORLD_PTR_VA, struct.pack("<Q", WORLD_OBJ))
        w.write(WORLD_OBJ + 0x4D8, struct.pack("<Q", BSP_SURFACES_OBJ))
        w.write(SORTED_MATERIALS_VA + 8 * 1, struct.pack("<Q", MAT_OBJ))
    return run


DRAW_VIEWPORT_CTL = OBJECTS + 0xD500  # test control: the viewport the R_GetViewport fake returns


def _draw_get_viewport_fake(mu):
    """R_GetViewport(source, &viewport): the viewport from the control block (the real one reads the source)."""
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), bytes(mu.mem_read(DRAW_VIEWPORT_CTL, 16)))


DRAW_DEPTH_HACK_CTL = OBJECTS + 0xD510  # test control: the depth hack a faked draw call leaves in the source


def _draw_leaves_depth_hack_fake(mu):
    """A faked per-surface draw that, like the real ones can, leaves the source's depth hack (+0x1AE8) set."""
    hack = bytes(mu.mem_read(DRAW_DEPTH_HACK_CTL, 4))
    if hack != bytes(4):
        mu.mem_write(SOURCE_STATE_OBJ + 0x1AE8, hack)


def draw_surfs_extras(base, viewport=(0, 0, 1280, 720), state_viewport=None, sampler15=None, camera_view=None,
                      keys=None, count=None, pass_args=None, technique=True, depth_hack_after=0):
    """Extra state for the R_DrawSurfs* cases on top of base(): the viewport R_GetViewport returns, the state's
    current viewport (+0x53E0), the state's sampler 15 (+0x4C), the source's camera view (+0x1B0C), the draw
    surface keys and count, a current pass (see tess_variant), and with technique the sorted material's technique
    set (+0x60) holding TECH_OBJ for technique type 4 (what the faked R_GetTechType returns)."""
    def run(w):
        base(w)
        if technique:
            w.write(MAT_OBJ + 0x60, struct.pack("<Q", TECH_SET_OBJ))
            w.write(TECH_SET_OBJ + 0x10 + 4 * 8, struct.pack("<Q", TECH_OBJ))
        w.write(DRAW_VIEWPORT_CTL, struct.pack("<4i", *viewport))
        w.write(DRAW_DEPTH_HACK_CTL, struct.pack("<I", depth_hack_after))
        if state_viewport is not None:
            w.write(CMD_STATE_OBJ + 0x53E0, struct.pack("<4i", *state_viewport))
        if sampler15 is not None:
            w.write(CMD_STATE_OBJ + 0x4C, struct.pack("<I", sampler15))
        if camera_view is not None:
            w.write(SOURCE_STATE_OBJ + 0x1B0C, struct.pack("<i", camera_view))
        if keys is not None:
            w.write(DRAWSURF_LIST_OBJ, struct.pack("<%dQ" % len(keys), *keys))
            w.write(DRAWSURF_INFO_OBJ + 0x08, struct.pack("<I", len(keys)))
        if count is not None:
            w.write(DRAWSURF_INFO_OBJ + 0x08, struct.pack("<I", count))
        if pass_args is not None:
            tess_variant(lambda w_: None, pass_args=pass_args)(w)
    return run


CASES += [
    {"name": "R_InitScriptableConstantSources", "ret": "void", "builds": STORE,
     "inputs": [{"args": [], "setup": scriptable_const_setup(False)}]},
    {"name": "R_MapShaderConstantSet", "ret": "bool", "builds": STORE,
     "inputs": [{"args": [SCS_DEST_OBJ, idx, CONST_NAME_OBJ], "setup": scriptable_const_setup(b, False, nm)}
                for idx in (0, 7) for b in (True, False) for nm in ("scriptVector0", "unknownConst")]},
    {"name": "R_GetConstantIndex", "ret": "int", "builds": STORE,
     "inputs": [{"args": [SCS_DEST_OBJ, CONST_NAME_OBJ], "setup": scriptable_const_setup(True, pm, nm)}
                for pm in (True, False) for nm in ("scriptVector0", "unknownConst")]},
    {"name": "RB_UI3D_SetShaderConstants", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, UI3D_BACKEND_OBJ if hd else 0], "setup": ui3d_qrcode_const_setup(hd)}
                for hd in (True, False)]},
    {"name": "RB_QRCode_SetShaderConstants", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, QRCODE_BACKEND_OBJ if hd else 0], "setup": ui3d_qrcode_const_setup(hd)}
                for hd in (True, False)]},
    {"name": "RB_SetIdentity", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [], "setup": global_tess_cmd_setup(vm, ic)}
                for vm in (0, 3) for ic in (0, 6)]},
    {"name": "RB_SetTessTechnique", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, tt], "setup": global_tess_cmd_setup(0, ic)}
                for tt in (2, 4) for ic in (0, 6)]},
    {"name": "RB_EndTessSurface", "ret": "void", "builds": STORE,
     "fakes": {"R_GetViewport": lambda mu: None, "R_UpdateViewport": lambda mu: None,
               "R_SetIndexDataIndexCount": lambda mu: 0, "R_SetVertexData": lambda mu: 0,
               "R_SetupPass": lambda mu: None, "R_UpdateVertexDecl": lambda mu: None,
               "R_SetPassPixelShaderStableArguments": lambda mu: None, "R_SetStreamSource": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [], "setup": global_tess_cmd_setup(0, 6, vp, sc)}
                for vp, sc in ((False, False), (True, True))]},
    {"name": "TessQuad", "ret": "void", "builds": STORE,
     "inputs": [{"args": [1, 4, 5, 2], "setup": global_tess_cmd_setup(0, 6)}]},
    {"name": "RB_DrawStretchPic", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, 0x41200000, 0x41A00000, 0x42C80000, 0x42480000, 0, 0, 0x3F800000, 0x3F800000, 0xFFFFFFFF],
                 "setup": global_tess_cmd_setup(2, 0)}]},
    {"name": "RB_DrawStretchPicW", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, 0x41200000, 0x41A00000, 0x3F800000, 0x42C80000, 0x42480000, 0, 0, 0x3F800000, 0x3F800000, 0xFFFFFFFF],
                 "setup": global_tess_cmd_setup(2, 0)}]},
    {"name": "RB_DrawStretchPicFlipST", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, 0x41200000, 0x41A00000, 0x42C80000, 0x42480000, 0, 0, 0x3F800000, 0x3F800000, 0xFFFFFFFF],
                 "setup": global_tess_cmd_setup(2, 0)}]},
    {"name": "RB_DrawFullScreenColoredQuad", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "R_Set2D": lambda mu: None, "RB_DrawStretchPic": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, 0, 0, 0x3F800000, 0x3F800000, 0xFFFFFFFF],
                 "setup": global_tess_cmd_setup(2, ic)} for ic in (0, 6)]},
    {"name": "RB_FullScreenColoredFilter", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "R_Set2D": lambda mu: None, "RB_DrawStretchPic": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, 0xFFFFFFFF], "setup": global_tess_cmd_setup(2, ic)} for ic in (0, 6)]},
    {"name": "RB_FullScreenFilterWithFlag", "ret": "void", "builds": STORE,
     "fakes": {"RB_DrawFullScreenColoredQuad": lambda mu: None, "RB_FullScreenColoredFilter": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, fl], "setup": global_tess_cmd_setup(2, 0)} for fl in (0, 4)]},
    {"name": "RB_StretchPicCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_DrawStretchPicW": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, 0, False, False, "stretchpic")}]},
    {"name": "RB_StretchPicCmdFlipST", "ret": "void", "builds": STORE,
     "fakes": {"RB_DrawStretchPicFlipST": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, 0, False, False, "stretchpic")}]},
    {"name": "RB_DrawFullScreenColoredQuadCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_DrawFullScreenColoredQuad": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, 0, False, False, "fullscreen_quad")}]},
    {"name": "RB_ConstantSetCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, "constset")}
                for ic in (0, 6)]},
    {"name": "RB_ClearScreenCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "Store_ClearScreen": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, "clear")}
                for ic in (0, 6)]},
    {"name": "RB_SaveScreenCmd", "ret": "void", "builds": STORE,
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, 0, False, False, "clear")}]},
    {"name": "RB_SetCustomConstantCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, "custom_const")}
                for ic in (0, 6)]},
    {"name": "RB_SetMaterialColorCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, "mat_color")}
                for ic in (0, 6)]},
    {"name": "RB_BeginViewCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "R_BeginView": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, "begin_view")}
                for ic in (0, 6)]},
    {"name": "RB_SetViewportCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, "viewport")}
                for ic in (0, 6)]},
    {"name": "RB_SetScissorCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, ct)}
                for ic in (0, 6) for ct in ("scissor_on", "scissor_off")]},
    {"name": "RB_ResolveCompositeCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "R_SetRenderTarget": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, "resolve_comp")}
                for ic in (0, 6)]},
    {"name": "RB_ProjectionSetCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "R_Set2D": lambda mu: None, "Store_Set3DView": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": global_tess_cmd_setup(2, ic, False, False, ct)}
                for ic in (0, 6) for ct in ("proj_2d", "proj_3d")]},
    {"name": "R_RenderDrawSurfBspListMaterial", "ret": "uint", "builds": STORE,
     "fakes": {"R_GetTechType": lambda mu: 4, "R_SetShadowableLight": lambda mu: None,
               "R_SetupPass": lambda mu: None, "R_SetPassPixelShaderStableArguments": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_SetVertexShaderConstantFromCode": lambda mu: None,
               "R_DrawBspDrawSurfsLit": lambda mu: None},
     "inputs": [{"args": [CMD_CTX_OBJ, DRAWSURF_INFO_OBJ, 0], "setup": draw_surfs_batch6_setup(4, 0, ht)}
                for ht in (True, False)]},
    {"name": "R_RenderDrawSurfListMaterial", "ret": "uint", "builds": STORE,
     "fakes": {"R_SetMaterial": lambda mu: 1, "R_UpdateMaterialTime": lambda mu: 0,
               "R_SetupPass": lambda mu: None, "R_TessTrianglesList": lambda mu: 2,
               "R_TessXModelRigidDrawSurfList": lambda mu: 2},
     "inputs": [{"args": [LIST_ARGS_OBJ], "setup": draw_surfs_batch6_setup(bt, st, True, scs)}
                for bt in (4, 0xFF) for st, scs in ((0, False), (6, True))]},
    {"name": "R_DrawSurfs", "ret": "void", "builds": STORE,
     "fakes": {"Store_Set3DView": lambda mu: None, "R_GetViewport": lambda mu: None,
               "R_UpdateViewport": lambda mu: None, "RB_UI3D_SetShaderConstants": lambda mu: None,
               "RB_QRCode_SetShaderConstants": lambda mu: None, "R_RenderDrawSurfListMaterial": lambda mu: 2,
               "R_ChangeDepthRange": lambda mu: None},
     "inputs": [{"args": [CMD_CTX_OBJ, DRAWSURF_INFO_OBJ], "setup": draw_surfs_batch6_setup(4, 0, True, False, vp, dh)}
                for vp in (False, True) for dh in (0, 0x40000000)]},
    {"name": "R_DrawSurfsBsp", "ret": "void", "builds": STORE,
     "fakes": {"Store_Set3DView": lambda mu: None, "R_GetViewport": lambda mu: None,
               "R_UpdateViewport": lambda mu: None, "R_UpdateMaterialTime": lambda mu: 0,
               "R_SetObjectPlacement": lambda mu: None, "R_ChangeDepthRange": lambda mu: None,
               "R_HW_ForceSamplerState": lambda mu: None, "R_RenderDrawSurfBspListMaterial": lambda mu: 2},
     "inputs": [{"args": [CMD_CTX_OBJ, DRAWSURF_INFO_OBJ], "setup": draw_surfs_batch6_setup(4, 0, True, False, vp, dh)}
                for vp in (False, True) for dh in (0, 0x40000000)]},
    {"name": "R_DrawSurfsStaticModel", "ret": "void", "builds": STORE,
     "fakes": {"Store_Set3DView": lambda mu: None, "R_GetViewport": _draw_get_viewport_fake,
               "R_UpdateViewport": lambda mu: None, "R_UpdateMaterialTime": lambda mu: 0,
               "R_ChangeDepthRange": lambda mu: None, "R_HW_ForceSamplerState": lambda mu: None,
               "R_GetTechType": lambda mu: 4, "R_SetShadowableLight": lambda mu: None,
               "R_SetupPass": lambda mu: None, "R_SetPassPixelShaderStableArguments": lambda mu: None,
               "R_SetupPassPerObjectArgs": lambda mu: None, "R_DrawStaticModelsLit": _draw_leaves_depth_hack_fake,
               "R_DrawStaticModelsSkinnedDrawSurf": lambda mu: None},
     "inputs": [{"args": [CMD_CTX_OBJ, DRAWSURF_INFO_OBJ], "setup": draw_surfs_batch6_setup(4, st, ht, False, False, dh)}
                for st in (2, 4) for ht in (True, False) for dh in (0, 0x40000000)]
               + [{"args": [CMD_CTX_OBJ, DRAWSURF_INFO_OBJ],
                   "setup": draw_surfs_extras(draw_surfs_batch6_setup(4, st, ht, False, vd, 0), **kw)}
                  for st, ht, vd, kw in (
                      (2, True, True, {}), (2, True, True, {"state_viewport": (0, 0, 1280, 720)}),
                      (2, True, True, {"state_viewport": (0, 0, 1280, 700)}),
                      (2, True, True, {"state_viewport": (0, 0, 1000, 720)}),
                      (2, True, True, {"state_viewport": (0, 5, 1280, 720)}),
                      (2, True, False, {"sampler15": 0x72}), (2, True, False, {"camera_view": 0}),
                      (2, True, False, {"count": 0}),
                      (2, False, False, {"keys": (9007203583262720, 9007203583262721, 9007203583262722), "technique": False}),
                      (2, False, False, {"keys": (9007203583262720, 9007205730746368, 9007203583262722), "technique": False}),
                      (2, True, False, {"keys": (9007203583262720, 9007205730746368)}), (4, True, False, {"keys": (18014402838003712, 18014402838003713)}),
                      (2, True, False, {"pass_args": ((1, 1, 2), [3, 3, 3, 3])}),
                      (4, True, False, {"pass_args": ((1, 1, 2), [3, 3, 3, 3])}),
                      (2, True, False, {"depth_hack_after": 0x40000000}))]},
]

# ---- Store gfx_d3d: Batch 7 (R_HW_SetDepthStencilState, RB_DrawFullSceneTri, RB_DrawSW4Quads, RB_DrawStretchPicRotate, RB_Filter, RB_SplitScreenFilter, R_ResolveFloatZ, 2D/3D/UI draw commands) ----
BLEND_TREE_VA = 0x14324B3D0
DSS_TREE_VA = 0x14324B3E0
RGP_RESOLVE_Z1_VA = 0x142838380
RGP_COMPOSITE_VA = 0x142838640
RGP_WHITE_MAT_VA = 0x1428382D0
RGP_POINT_MAT_VA = 0x1428382E8
RGP_LINE_NODEPTH_VA = 0x1428382F0

BLEND_HEAD_OBJ = BUF_BASE + 0xCE00
BLEND_NODE_OBJ = BUF_BASE + 0xCE40
DSS_HEAD_OBJ = BUF_BASE + 0xCE80
DSS_NODE_OBJ = BUF_BASE + 0xCEC0
NEW_NODE_OBJ = BUF_BASE + 0xCF00
ORIG_SB_OUT_OBJ = BUF_BASE + 0xCF40
REPL_MAT_OBJ = BUF_BASE + 0xCF60
REPL_TEX_TABLE_OBJ = BUF_BASE + 0xCFE0


def setup_state_trees(w, pre_populate=False, key0=0x00000312, key1=0x000000FF600600C0):
    w.write(BLEND_TREE_VA, struct.pack("<QQ", BLEND_HEAD_OBJ, 1 if pre_populate else 0))
    w.write(DSS_TREE_VA, struct.pack("<QQ", DSS_HEAD_OBJ, 1 if pre_populate else 0))
    if pre_populate:
        w.write(BLEND_HEAD_OBJ, struct.pack("<QQQBBI6sIIQ", BLEND_NODE_OBJ, BLEND_NODE_OBJ, BLEND_NODE_OBJ, 1, 1, 0, b"\x00" * 6, 0, 0, 0)[:0x30])
        w.write(BLEND_NODE_OBJ, struct.pack("<QQQBB6sIIQ", BLEND_HEAD_OBJ, BLEND_HEAD_OBJ, BLEND_HEAD_OBJ, 1, 0, b"\x00" * 6, key0 & 0xFFFFFFFF, 0, 0xB1E0D001))
        w.write(DSS_HEAD_OBJ, struct.pack("<QQQBB6sQQ", DSS_NODE_OBJ, DSS_NODE_OBJ, DSS_NODE_OBJ, 1, 1, b"\x00" * 6, 0, 0))
        w.write(DSS_NODE_OBJ, struct.pack("<QQQBB6sQQ", DSS_HEAD_OBJ, DSS_HEAD_OBJ, DSS_HEAD_OBJ, 1, 0, b"\x00" * 6, key1 & 0xFFFFFFFFFFFFFFFF, 0xD5500001))
    else:
        w.write(BLEND_HEAD_OBJ, struct.pack("<QQQBB6sIIQ", BLEND_HEAD_OBJ, BLEND_HEAD_OBJ, BLEND_HEAD_OBJ, 1, 1, b"\x00" * 6, 0, 0, 0))
        w.write(DSS_HEAD_OBJ, struct.pack("<QQQBB6sQQ", DSS_HEAD_OBJ, DSS_HEAD_OBJ, DSS_HEAD_OBJ, 1, 1, b"\x00" * 6, 0, 0))
    w.write(NEW_NODE_OBJ, b"\x00" * 0x40)


def dss_cache_setup(hit=True, bits1=0x600600C5, stencil_ref=3, stencil_mask=0xFF):
    def run(w):
        global_tess_cmd_setup(0, 0)(w)
        key1 = (bits1 & 0xFFFFFFFF) | ((stencil_mask & 0xFF) << 32)
        setup_state_trees(w, pre_populate=hit, key1=key1)
        w.write(CMD_STATE_OBJ, b"\x00" * 0x5420)
        dev = struct.unpack("<Q", bytes(w.m.mu.mem_read(GLOBAL_STATE_VA + 0xD0, 8)))[0]
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", dev))
    return run


def batch7_draw_setup(cmd_type="fullscenetri", overflow=False, hit_tree=True, is_ui3d=False, stencil_write=False, stencil_val=0, coalesce=False, ms_type=2):
    def run(w):
        global_tess_cmd_setup(0, 12 if overflow else 0)(w)
        w.write(TARGETS_VA + 8 * 32 + 0x00, struct.pack("<Q", 0xF10A7208))
        w.write(TARGETS_VA + 8 * 32 + 0x18, struct.pack("<HH", 640, 360))
        w.write(0x14282E538, struct.pack("<I", ms_type))
        w.write(SLOT_COUNT_VA, struct.pack("<I", 2))
        for i in range(5):
            w.write(RGP_RESOLVE_Z1_VA + i * 8, struct.pack("<Q", MAT_OBJ))
        w.write(RGP_COMPOSITE_VA, struct.pack("<Q", MAT_OBJ))
        w.write(RGP_WHITE_MAT_VA, struct.pack("<Q", MAT_OBJ))
        w.write(RGP_POINT_MAT_VA, struct.pack("<Q", MAT_OBJ))
        w.write(RGP_LINE_NODEPTH_VA, struct.pack("<Q", MAT_OBJ))

        # Material stateBitsEntry[2] -> 0, stateBitsTable -> STATE_BITS_OBJ
        w.write(MAT_OBJ + 0x30 + 2, struct.pack("<B", 0))
        w.write(MAT_OBJ + 0x78, struct.pack("<Q", STATE_BITS_OBJ))
        w.write(STATE_BITS_OBJ, struct.pack("<IIQQQ", 0x18000312, 0x00000005, 0, 0, 0))

        # Replacement material for RB_DrawUIQuadsReplaceImageCmd
        w.write(REPL_MAT_OBJ + 0x68, struct.pack("<Q", REPL_TEX_TABLE_OBJ))
        w.write(REPL_TEX_TABLE_OBJ + 0x10, struct.pack("<Q", 0xBEEF1234))

        # ViewParms3D at GLOBAL_SOURCE_VA + 0x1AE0 -> VIEW_PARMS_OBJ
        w.write(GLOBAL_SOURCE_VA + 0x1AE0, struct.pack("<Q", VIEW_PARMS_OBJ))
        for r in range(4):
            for c in range(4):
                val = 1.0 if r == c else (0.25 * (r + 1) if r == 3 else 0.0)
                w.write(VIEW_PARMS_OBJ + 0x80 + (r * 4 + c) * 4, struct.pack("<f", val))

        # Source state pointer in CMD_CTX_OBJ
        dev = struct.unpack("<Q", bytes(w.m.mu.mem_read(GLOBAL_STATE_VA + 0xD0, 8)))[0]
        w.write(SOURCE_STATE_OBJ, b"\x00" * 0x1B70)
        w.write(CMD_STATE_OBJ, b"\x00" * 0x5420)
        w.write(CMD_STATE_OBJ + 0xD0, struct.pack("<Q", dev))
        w.write(CMD_CTX_OBJ, struct.pack("<QQ", SOURCE_STATE_OBJ, CMD_STATE_OBJ))

        # ViewInfo for RB_Filter / RB_SplitScreenFilter
        w.write(VIEW_INFO_OBJ, b"\x00" * 0x990)
        w.write(VIEW_INFO_OBJ + 0x160, struct.pack("<4i", 0, 0, 640, 360))
        w.write(VIEW_INFO_OBJ + 0x1A0, struct.pack("<i", 1 if is_ui3d else 0))
        w.write(VIEW_INFO_OBJ + 0x7BC, struct.pack("<I", 1 if stencil_write else 0))

        b0_mod = 0x18000312 & 0xE7FFFFFF
        b1_mod = (0x00000005 & 0x3F) | (0xE92E92C0 if stencil_write else 0x600600C0)
        mask = 0xFF if stencil_write else 0x00
        setup_state_trees(w, pre_populate=hit_tree, key0=b0_mod, key1=b1_mod | (mask << 32))
        w.write(ORIG_SB_OUT_OBJ, b"\x00" * 16)

        if overflow:
            w.write(TESS_VA + 0x3FFFC8, struct.pack("<iiiiB3si", 6, 0xFFFD, 0, 0, 0, b"\x00" * 3, 4))
        else:
            w.write(TESS_VA + 0x3FFFC8, struct.pack("<iiiiB3si", 0, 0, 0, 0, 0, b"\x00" * 3, 4))

        ui3d_byte = 0x82 if is_ui3d else 0x00
        bits_byte = 1 if stencil_write else 0
        w.write(EXEC_STATE_OBJ, struct.pack("<Q", CMD_BUF_DATA_OBJ))
        w.write(CMD_BUF_DATA_OBJ, b"\x00" * 0x200)

        if cmd_type == "rot_xy":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQ9fIf", 0x3C, 12, 0, 0, MAT_OBJ, 10.0, 20.0, 1.0, 100.0, 50.0, 0.0, 0.0, 1.0, 1.0, 0xFFAABBCC, 45.0))
        elif cmd_type == "rot_st":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQ9fIf", 0x3C, 13, 0, 0, MAT_OBJ, 10.0, 20.0, 100.0, 50.0, 0.5, 0.5, 0.707, 1.0, 1.0, 0xFF112233, 30.0))
        elif cmd_type == "quad_pic":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQ8ffI", 0x38, 14, 0, 0, MAT_OBJ, 0.0, 0.0, 64.0, 0.0, 64.0, 32.0, 0.0, 32.0, 1.0, 0xFFFFFFFF))
        elif cmd_type == "quad_list":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQii", 0x68, 15, 0, 0, MAT_OBJ, 1, 0))
            for v in range(4):
                w.write(CMD_BUF_DATA_OBJ + 0x18 + v * 0x14, struct.pack("<4fI", float(v * 10), float(v * 5), 0.25 * v, 0.5 * v, 0xFF00FF00 + v))
        elif cmd_type == "emblem":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQQffBBBB", 0x78, 16, ui3d_byte, 0, MAT_OBJ, 0x12345678, 0.2, 0.4, stencil_val, bits_byte, 0, 0))
            for v in range(4):
                w.write(CMD_BUF_DATA_OBJ + 0x24 + v * 12, struct.pack("<3f", float(v * 8), float(v * 4), 0.0))
                w.write(CMD_BUF_DATA_OBJ + 0x54 + v * 8, struct.pack("<2f", 0.5 * (v & 1), 0.5 * (v >> 1)))
            w.write(CMD_BUF_DATA_OBJ + 0x74, struct.pack("<I", 0xFFFFFFFF))
        elif cmd_type == "stretch_comp":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQ", 0x68, 17, ui3d_byte, 0, 0x87654321))
            for v in range(4):
                w.write(CMD_BUF_DATA_OBJ + 0x10 + v * 12, struct.pack("<3f", float(v * 16), float(v * 8), 0.0))
                w.write(CMD_BUF_DATA_OBJ + 0x40 + v * 8, struct.pack("<2f", float(v & 1), float(v >> 1)))
            w.write(CMD_BUF_DATA_OBJ + 0x60, struct.pack("<IBBBB", 0xFFCCBBAA, stencil_val, bits_byte, 0, 0))
        elif cmd_type == "framed":
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBB7fiIQ", 0x30, 18, 0, 10.0, 20.0, 100.0, 80.0, 8.0, 8.0, 0.25, stencil_val, 0xFFFFFFFF, MAT_OBJ))
        elif cmd_type == "points":
            dim = 2 if is_ui3d else 3
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBhBB", 0x28, 19, 0, 2, 4, dim))
            w.write(CMD_BUF_DATA_OBJ + 0x08, struct.pack("<3fI3fI", 10.0, 20.0, 0.5, 0xFF112233, 30.0, 40.0, 0.75, 0xFF445566))
        elif cmd_type == "lines":
            dim = 2 if is_ui3d else 3
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBhBB", 0x28, 20, 0, 1, 2, dim))
            w.write(CMD_BUF_DATA_OBJ + 0x08, struct.pack("<3fI3fI", 10.0, 20.0, 1.0, 0xFF112233, 50.0, 80.0, 2.0, 0xFF445566))
        elif cmd_type == "ui_quads":
            # 1 quad in GfxCmdDrawUIQuads: 0x18 header + 48 xyz + 32 st + 4 color = 0x6C
            def write_ui_quad_cmd(addr, next_id=21):
                w.write(addr, struct.pack("<HBBIQhBBi", 0x6C, next_id, ui3d_byte, 0, MAT_OBJ, 1, stencil_val, bits_byte, 0))
                for v in range(4):
                    w.write(addr + 0x18 + v * 12, struct.pack("<3f", float(v * 10), float(v * 5), 0.0))
                    w.write(addr + 0x48 + v * 8, struct.pack("<2f", float(v & 1), float(v >> 1)))
                w.write(addr + 0x68, struct.pack("<I", 0xFFAABBCC))
            write_ui_quad_cmd(CMD_BUF_DATA_OBJ, 21)
            write_ui_quad_cmd(CMD_BUF_DATA_OBJ + 0x6C, 21 if coalesce else 99)
            w.write(CMD_BUF_DATA_OBJ + 0xD8, struct.pack("<HBB", 4, 99, 0))
        elif cmd_type == "ui_quads_repl":
            # 1 quad in GfxCmdDrawUIQuadsReplaceImage: 0x20 header + 48 xyz + 32 st + 4 color = 0x74
            def write_ui_quad_repl_cmd(addr, next_id=22):
                w.write(addr, struct.pack("<HBBIQQhBBi", 0x74, next_id, ui3d_byte, 0, MAT_OBJ, REPL_MAT_OBJ, 1, stencil_val, bits_byte, 0))
                for v in range(4):
                    w.write(addr + 0x20 + v * 12, struct.pack("<3f", float(v * 12), float(v * 6), 0.0))
                    w.write(addr + 0x50 + v * 8, struct.pack("<2f", float(v & 1), float(v >> 1)))
                w.write(addr + 0x70, struct.pack("<I", 0xFFCCDDFF))
            write_ui_quad_repl_cmd(CMD_BUF_DATA_OBJ, 22)
            write_ui_quad_repl_cmd(CMD_BUF_DATA_OBJ + 0x74, 22 if coalesce else 99)
            w.write(CMD_BUF_DATA_OBJ + 0xE8, struct.pack("<HBB", 4, 99, 0))
        elif cmd_type == "ui_tris":
            # 1 tri in GfxCmdDrawUITriangles: 0x18 header + 36 xyz + 24 st + 4 color = 0x58
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQhBBi", 0x58, 23, ui3d_byte, 0, MAT_OBJ, 1, stencil_val, bits_byte, 0))
            for v in range(3):
                w.write(CMD_BUF_DATA_OBJ + 0x18 + v * 12, struct.pack("<3f", float(v * 10), float(v * 15), 0.0))
                w.write(CMD_BUF_DATA_OBJ + 0x3C + v * 8, struct.pack("<2f", 0.5 * v, 0.25 * v))
            w.write(CMD_BUF_DATA_OBJ + 0x54, struct.pack("<I", 0xFF123456))
        elif cmd_type == "tris":
            # 3 verts, 3 indices in GfxCmdDrawTriangles: 0x18 header + 48 xyzw + 36 normal + 12 color + 24 st + 6 indices = 0x96 -> 0x98
            w.write(CMD_BUF_DATA_OBJ, struct.pack("<HBBIQBBhhh", 0x98, 24, 0, 0, MAT_OBJ, 2, 0, 3, 3, 0))
            normals = [(1.0, 0.0, 0.0), (0.0, -1.0, 0.5), (-0.5, 0.25, 1.0)]
            for v in range(3):
                w.write(CMD_BUF_DATA_OBJ + 0x18 + v * 16, struct.pack("<4f", float(v * 4), float(v * 8), float(v * 2), 1.0))
                w.write(CMD_BUF_DATA_OBJ + 0x48 + v * 12, struct.pack("<3f", *normals[v]))
                w.write(CMD_BUF_DATA_OBJ + 0x6C + v * 4, struct.pack("<I", 0xFF001122 + v))
                w.write(CMD_BUF_DATA_OBJ + 0x78 + v * 8, struct.pack("<2f", 0.5 * v, 0.25 * v))
            w.write(CMD_BUF_DATA_OBJ + 0x90, struct.pack("<3H", 0, 1, 2))
    return run


CASES += [
    {"name": "R_HW_SetDepthStencilState", "ret": "void", "builds": STORE,
     "fakes": {"R_HW_CreateDepthStencilState": lambda mu: 0xD5500002,
               "??2@YAPEAX_K@Z": lambda mu: NEW_NODE_OBJ,
               "XCurlInsertNode": lambda mu: NEW_NODE_OBJ},
     "inputs": [{"args": [CMD_STATE_OBJ, 0x600600C5, 3, 0xFF], "setup": dss_cache_setup(hit, 0x600600C5, 3, 0xFF)}
                for hit in (True, False)]},
    {"name": "RB_DrawFullSceneTri", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ], "setup": batch7_draw_setup("fullscenetri", ov)} for ov in (False, True)]},
    {"name": "RB_DrawSW4Quads", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, qc], "setup": batch7_draw_setup("sw4", ov)} for qc, ov in ((0, False), (2, False), (1, True))]},
    {"name": "RB_DrawStretchPicRotate", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, ("f", 10.0), ("f", 20.0), ("f", 1.0), ("f", 64.0), ("f", 32.0), ("f", 0.0), ("f", 0.0), ("f", 1.0), ("f", 1.0), ("f", 0.6), ("f", 0.8), 0xFFAABBCC],
                 "setup": batch7_draw_setup("rot", ov)} for ov in (False, True)]},
    {"name": "RB_SplitScreenFilter", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "R_Set2D": lambda mu: None, "RB_DrawStretchPic": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, VIEW_INFO_OBJ], "setup": batch7_draw_setup("splitscreen", ov)} for ov in (False, True)]},
    {"name": "RB_Filter", "ret": "void", "builds": STORE,
     "fakes": {"RB_FullScreenColoredFilter": lambda mu: None, "RB_SplitScreenFilter": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, VIEW_INFO_OBJ], "setup": batch7_draw_setup("filter", False, True, fs, sw)}
                for fs, sw in ((True, False), (False, True), (False, False))]},
    {"name": "R_ResolveFloatZ", "ret": "void", "builds": STORE,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Set2D": lambda mu: None,
               "RB_DrawFullSceneTri": lambda mu: mu.mem_write(TESS_VA + 0x3FFFC8, struct.pack("<ii", 3, 3)), "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [CMD_CTX_OBJ], "setup": batch7_draw_setup("resolve_fz", False, True, False, False, 0, False, ms)}
                for ms in (1, 2, 4, 8, 16)]},
    {"name": "RB_StretchPicRotateXYCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("rot_xy", ov)} for ov in (False, True)]},
    {"name": "RB_StretchPicRotateSTCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("rot_st", ov)} for ov in (False, True)]},
    {"name": "RB_DrawQuadPicCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("quad_pic", ov)} for ov in (False, True)]},
    {"name": "RB_DrawQuadList2DCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("quad_list", ov)} for ov in (False, True)]},
    {"name": "RB_SetUIStencilState", "ret": "void", "builds": STORE,
     "fakes": {"R_HW_CreateBlendState": lambda mu: 0xB1E0D002,
               "R_HW_SetDepthStencilState": lambda mu: None,
               "??2@YAPEAX_K@Z": lambda mu: NEW_NODE_OBJ,
               "XCurlInsertNode": lambda mu: NEW_NODE_OBJ},
     "inputs": [{"args": [sw, sv, ORIG_SB_OUT_OBJ], "setup": batch7_draw_setup("stencil", False, hit, False, sw, sv)}
                for sw, sv, hit in ((True, 3, True), (True, 3, False), (False, 5, True), (False, 0, True))]},
    {"name": "RB_DrawUIQuadsInternal", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetUIStencilState": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [sw, sv, ui3d, 1, CMD_BUF_DATA_OBJ + 0x24, CMD_BUF_DATA_OBJ + 0x54, CMD_BUF_DATA_OBJ + 0x74],
                 "setup": batch7_draw_setup("emblem", ov, True, ui3d, sw, sv)}
                for ui3d, sw, sv, ov in ((False, True, 1, False), (True, False, 0, True))]},
    {"name": "RB_DrawEmblemLayer", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "R_SetupPass": lambda mu: None, "RB_DrawUIQuadsInternal": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("emblem", False, True, ui3d, sw, 2)}
                for ui3d, sw in ((False, False), (True, False), (True, True))]},
    {"name": "RB_StretchCompositeCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "R_SetupPass": lambda mu: None, "RB_DrawUIQuadsInternal": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("stretch_comp", False, True, ui3d, sw, 1)}
                for ui3d, sw in ((False, False), (True, False), (True, True))]},
    {"name": "RB_DrawFramedCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: mu.mem_write(TESS_VA + 0x3FFFC8, struct.pack("<ii", 0, 0))},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("framed", ov, True, False, False, sides)}
                for sides, ov in ((0xF, False), (0x0, False), (0x5, True))]},
    {"name": "RB_DrawPoints2D", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [CMD_BUF_DATA_OBJ], "setup": batch7_draw_setup("points", ov, True, True)} for ov in (False, True)]},
    {"name": "RB_DrawPoints3D", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_SetIdentity": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [CMD_BUF_DATA_OBJ], "setup": batch7_draw_setup("points", ov, True, False)} for ov in (False, True)]},
    {"name": "RB_DrawPointsCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_DrawPoints2D": lambda mu: None, "RB_DrawPoints3D": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("points", False, True, is2d)} for is2d in (True, False)]},
    {"name": "RB_DrawLines2D", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [1, 2, CMD_BUF_DATA_OBJ + 0x08], "setup": batch7_draw_setup("lines", ov, True, True)} for ov in (False, True)]},
    {"name": "RB_DrawLines3D", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_SetIdentity": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [1, 2, CMD_BUF_DATA_OBJ + 0x08, True], "setup": batch7_draw_setup("lines", ov, True, False)} for ov in (False, True)]},
    {"name": "RB_DrawLinesCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_DrawLines2D": lambda mu: None, "RB_DrawLines3D": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("lines", False, True, is2d)} for is2d in (True, False)]},
    {"name": "RB_DrawTriangles_Internal", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "Store_Set3DView": lambda mu: None, "RB_SetTessTechnique": lambda mu: None},
     "inputs": [{"args": [MAT_OBJ, 2, 3, CMD_BUF_DATA_OBJ + 0x90, 3, CMD_BUF_DATA_OBJ + 0x18, CMD_BUF_DATA_OBJ + 0x48, CMD_BUF_DATA_OBJ + 0x6C, CMD_BUF_DATA_OBJ + 0x78],
                 "setup": batch7_draw_setup("tris", ov)} for ov in (False, True)]},
    {"name": "RB_DrawUIQuadsCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "R_SetupPass": lambda mu: None,
               "RB_DrawUIQuadsInternal": lambda mu: None, "RB_SetUIStencilState": lambda mu: None,
               "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("ui_quads", ov, True, ui3d, sw, 1, coal)}
                for ui3d, sw, coal, ov in ((True, False, False, False), (True, True, False, False), (False, True, True, False), (False, False, False, True))]},
    {"name": "RB_DrawUIQuadsReplaceImageCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "R_SetupPass": lambda mu: None,
               "RB_DrawUIQuadsInternal": lambda mu: None, "RB_SetUIStencilState": lambda mu: None,
               "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("ui_quads_repl", ov, True, ui3d, sw, 1, coal)}
                for ui3d, sw, coal, ov in ((True, False, False, False), (True, True, False, False), (False, True, True, False), (False, False, False, True))]},
    {"name": "RB_DrawUITrianglesCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "R_SetupPass": lambda mu: None,
               "RB_SetUIStencilState": lambda mu: None, "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("ui_tris", ov, True, ui3d, sw, 1)}
                for ui3d, sw, ov in ((True, False, False), (True, True, False), (False, True, False), (False, False, True))]},
    {"name": "RB_DrawTrianglesCmd", "ret": "void", "builds": STORE,
     "fakes": {"RB_DrawTriangles_Internal": lambda mu: None},
     "inputs": [{"args": [EXEC_STATE_OBJ], "setup": batch7_draw_setup("tris", False)}]},
]

# ---- Store gfx_d3d: Batch 8 (40 Image, Builtin-Image, and Render-Target Boundary Functions) ----
IMG_TOTAL_MEM_VA = 0x14444D21C
IMG_LOADED_BYTES_VA = 0x142C64194
EXTRA_IMG_A_VA = 0x14444DBF0
EXTRA_IMG_B_VA = 0x14444D6A8
EXTRA_IMG_C_VA = 0x14444E138
RT_SHUTDOWN_STATE_VA = 0x14282E548
IMG_PROG_NAMES_VA = 0x14091D800
IMG_PROGS_VA = 0x14444D230
IMG_HASH_TABLE_VA = 0x144449210
EXTRACAM_SETTINGS_VA = 0x142C40090
DEPTH_TEX_FMT_VA = 0x1427F2210

IMG_SIGS = dict(PIPE_SIGS)
IMG_SIGS.update({
    ("ID3D11Device", 5 * 8): "ppp",
    ("ID3D11Device", 6 * 8): "ppp",
    ("ID3D11Device", 7 * 8): "ppp",
    ("ID3D11Device", 9 * 8): "ppp",
    ("ID3D11Device", 10 * 8): "ppp",
    ("ID3D11DeviceContext", 48 * 8): "pippii",
    ("ID3D11Resource", 10 * 8): "p",
})
IMG_DUMPS = dict(PIPE_DUMPS)
IMG_DUMPS.update({
    ("ID3D11Device", 5 * 8): {0: 44},
    ("ID3D11Device", 6 * 8): {0: 36},
    ("ID3D11Device", 7 * 8): {1: 24},
    ("ID3D11Device", 9 * 8): {1: 20},
    ("ID3D11Device", 10 * 8): {1: 20},
})

PROG_NAME_STR_OBJ = BUF_BASE + 0xB800
VOL_MAP_BUF_OBJ = BUF_BASE + 0xB900
PIXELS_SRC_OBJ = BUF_BASE + 0xBA00
RT_TARGET_OBJ = BUF_BASE + 0xBB00


def setup_img_device(w, busy=0, row_pitch=8, mip_levels=2):
    model = ComModel(IMG_SIGS, dumps=IMG_DUMPS)
    model.install(w.m)

    def create_out(slot_idx, kind):
        def fn(call):
            b = struct.unpack("<i", bytes(call.mu.mem_read(RETRY_VA, 4)))[0]
            call.write(RETRY_VA, struct.pack("<i", max(b - 1, 0)))
            call.out_object(slot_idx, kind)
            return 0
        return fn

    model.results[("ID3D11Device", 5 * 8)] = create_out(2, "ID3D11Resource")
    model.results[("ID3D11Device", 6 * 8)] = create_out(2, "ID3D11Resource")
    model.results[("ID3D11Device", 7 * 8)] = create_out(2, "ID3D11View")
    model.results[("ID3D11Device", 9 * 8)] = create_out(2, "ID3D11View")
    model.results[("ID3D11Device", 10 * 8)] = create_out(2, "ID3D11View")

    res_obj = model.new("ID3D11Resource")
    view_obj = model.new("ID3D11View")

    def view_get_res(call):
        call.write(call.arg(0), struct.pack("<Q", res_obj))
        return 0

    def res_get_desc(call):
        call.write(call.arg(0), struct.pack("<11I", 4, 4, mip_levels, 1, 28, 1, 0, 0, 8, 0, 0))
        return 0

    def ctx_map(call):
        call.write(call.arg(4), struct.pack("<QII", VOL_MAP_BUF_OBJ, row_pitch, row_pitch * 4))
        return 0

    model.results[("ID3D11View", 7 * 8)] = view_get_res
    model.results[("ID3D11Resource", 10 * 8)] = res_get_desc
    model.results[("ID3D11DeviceContext", 14 * 8)] = ctx_map

    dev = model.new("ID3D11Device")
    ctx = model.new("ID3D11DeviceContext")
    w.write(DX_VA + 0x08, struct.pack("<Q", dev))
    w.write(DX_VA + 0x10, struct.pack("<Q", ctx))
    w.write(DX_VA + 0x3C7B8, struct.pack("<II", 1, 0))
    w.write(RETRY_VA, struct.pack("<i", busy))
    return model, view_obj, res_obj


def image_release_setup(has_view=True, cat=3):
    def run(w):
        model, view_obj, _ = setup_img_device(w)
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1)
        w.write(IMG_TOTAL_MEM_VA, struct.pack("<II", 10000, 20000))
        w.write(IMG_LOADED_BYTES_VA, struct.pack("<I", 5000))
        w.write(IMAGE_OBJ, b"\x00" * 0x68)
        if has_view:
            w.write(IMAGE_OBJ + 0x00, struct.pack("<Q", view_obj))
        w.write(IMAGE_OBJ + 0x08, struct.pack("<BBBBBBBB", 3, 0, 5, 1, 0, 0, 0, cat))
        w.write(IMAGE_OBJ + 0x10, struct.pack("<II", 1024, 2048))
        w.write(IMAGE_OBJ + 0x4C, struct.pack("<I", 512))
    return run


def render_release_all_setup():
    def run(w):
        model, view_obj, _ = setup_img_device(w)
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1)
        w.write(IMG_TOTAL_MEM_VA, struct.pack("<II", 50000, 50000))
        w.write(IMG_LOADED_BYTES_VA, struct.pack("<I", 10000))
        w.write(RT_SHUTDOWN_STATE_VA, struct.pack("<Q", 1))
        w.write(TARGETS_VA, b"\x00" * (72 * 32))
        w.write(TARGETS_VA + 0x00, struct.pack("<QQQ", IMAGE_OBJ, model.new("ID3D11View"), model.new("ID3D11View")))
        w.write(IMAGE_OBJ, b"\x00" * 0x68)
        w.write(IMAGE_OBJ + 0x00, struct.pack("<Q", view_obj))
        w.write(EXTRA_IMG_A_VA, b"\x00" * 0x68)
        w.write(EXTRA_IMG_A_VA + 0x0B, b"\x01")
        w.write(EXTRA_IMG_B_VA, b"\x00" * 0x68)
        w.write(EXTRA_IMG_B_VA + 0x0B, b"\x01")
        w.write(EXTRA_IMG_C_VA, b"\x00" * 0x68)
        w.write(EXTRA_IMG_C_VA + 0x0B, b"\x01")
    return run


def image_alloc_prog_setup(idx=4, collide=False):
    def run(w):
        w.write(PROG_NAME_STR_OBJ, b"$scene\x00")
        w.write(IMG_PROG_NAMES_VA + idx * 8, struct.pack("<Q", PROG_NAME_STR_OBJ))
        w.write(IMG_PROGS_VA + idx * 0x68, b"\x00" * 0x68)
        w.write(IMG_HASH_TABLE_VA, b"\x00" * (2048 * 8))
        if collide:
            # prefill all slots with non-zero dummy or specific slot
            for s in range(2048):
                if s % 64 == 0:
                    w.write(IMG_HASH_TABLE_VA + s * 8, struct.pack("<Q", IMAGE_OBJ))
    return run


def image_create_setup(dvar_on=True, ms_samples=1):
    def run(w):
        setup_img_device(w)
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1 if dvar_on else 0)
        w.write(DX_VA + 0x3C7B8, struct.pack("<II", ms_samples, 0))
        w.write(IMAGE_OBJ, b"\x00" * 0x68)
        w.write(IMAGE_OBJ + 0x0C, struct.pack("<BB", 1, 2))
    return run


def image_upload_setup(is_vol=False, w_dim=2, h_dim=2, d_dim=2, row_pitch=8):
    def run(w):
        _, view_obj, _ = setup_img_device(w, 0, row_pitch=row_pitch, mip_levels=2)
        w.write(IMAGE_OBJ, b"\x00" * 0x68)
        w.write(IMAGE_OBJ + 0x00, struct.pack("<Q", view_obj))
        w.write(IMAGE_OBJ + 0x08, struct.pack("<B", 4 if is_vol else 3))
        w.write(IMAGE_OBJ + 0x18, struct.pack("<HHHB", w_dim, h_dim, d_dim, 2))
        w.write(VOL_MAP_BUF_OBJ, b"\x00" * 0x100)
        w.write(PIXELS_SRC_OBJ, bytes((i & 0xFF) for i in range(0x100)))
    return run


def render_target_create_setup(prog_name="$scene", ms_samples=1, is_target4=False):
    def run(w):
        _, view_obj, _ = setup_img_device(w)
        write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1)
        w.write(DX_VA + 0x3C7B8, struct.pack("<II", ms_samples, 0))
        w.write(DEPTH_TEX_FMT_VA, struct.pack("<I", 45))
        w.write(PROG_NAME_STR_OBJ, prog_name.encode("ascii") + b"\x00")
        for idx in range(40):
            w.write(IMG_PROG_NAMES_VA + idx * 8, struct.pack("<Q", PROG_NAME_STR_OBJ))
            w.write(IMG_PROGS_VA + idx * 0x68, b"\x00" * 0x68)
            w.write(IMG_PROGS_VA + idx * 0x68 + 0x00, struct.pack("<Q", view_obj))
            w.write(IMG_PROGS_VA + idx * 0x68 + 0x58, struct.pack("<Q", PROG_NAME_STR_OBJ))
        w.write(IMG_HASH_TABLE_VA, b"\x00" * (2048 * 8))
        w.write(TARGETS_VA, b"\x00" * (72 * 32))
        w.write(RT_TARGET_OBJ, b"\x00" * 32)
        w.write(EXTRACAM_SETTINGS_VA, b"\x00" * 24)
    return run


def extracam_shutdown_setup():
    def run(w):
        model, view_obj, _ = setup_img_device(w)
        w.write(EXTRACAM_SETTINGS_VA, struct.pack("<6I", 1, 512, 512, 256, 256, 1))
        w.write(TARGETS_VA, b"\x00" * (72 * 32))
        for i in range(19, 25):
            img_va = IMG_PROGS_VA + i * 0x68
            w.write(img_va, b"\x00" * 0x68)
            w.write(img_va + 0x0B, b"\x01")
            w.write(TARGETS_VA + i * 32, struct.pack("<QQQHH4x", img_va, model.new("ID3D11View"), model.new("ID3D11View"), 256, 256))
    return run


CASES += [
    {"name": "Image_Release", "ret": "void", "builds": STORE,
     "inputs": [{"args": [IMAGE_OBJ], "setup": image_release_setup(hv, cat)}
                for hv, cat in ((True, 3), (False, 0), (False, 4))]},
    {"name": "R_ShutdownRenderTargets", "ret": "void", "builds": STORE,
     "fakes": {"Image_Release": lambda mu: None},
     "inputs": [{"args": [], "setup": render_release_all_setup()}]},
    {"name": "Image_AllocProg", "ret": "uint64", "builds": STORE,
     "inputs": [{"args": [4, 5, 0], "setup": image_alloc_prog_setup(4, col)} for col in (False, True)]},
    {"name": "Image_Create2DTexture_PC", "ret": "void", "builds": STORE,
     "inputs": [{"args": [IMAGE_OBJ, 64, 32, 1, fl, fmt, 0], "setup": image_create_setup(True, ms)}
                for fl, fmt, ms in ((3, 28, 1), (0x60003, 27, 4), (0x20003, 45, 1))]},
    {"name": "Image_Create3DTexture_PC", "ret": "void", "builds": STORE,
     "inputs": [{"args": [IMAGE_OBJ, 16, 16, 8, 1, 0, 28, 0], "setup": image_create_setup(True, 1)}]},
    {"name": "Image_CreateCubeTexture_PC", "ret": "void", "builds": STORE,
     "inputs": [{"args": [IMAGE_OBJ, 32, 1, 28, 0], "setup": image_create_setup(True, 1)}]},
    {"name": "Store_ImageMipBytes", "ret": "int", "builds": STORE,
     "inputs": [{"args": [fmt, 16, 8, 2]} for fmt in (10, 28, 55, 65, 71, 77, 999)]},
    {"name": "Store_ImageTrackMemory", "ret": "void", "builds": STORE,
     "inputs": [{"args": [IMAGE_OBJ, fl, 28, 16, 8, 1], "setup": image_create_setup(True, 1)}
                for fl in (0, 1, 2, 4, 7)]},
    {"name": "Store_ImageSetup", "ret": "void", "builds": STORE,
     "fakes": {"Image_Create2DTexture_PC": lambda mu: None,
               "Image_Create3DTexture_PC": lambda mu: None,
               "Image_CreateCubeTexture_PC": lambda mu: None,
               "Store_ImageTrackMemory": lambda mu: None},
     "inputs": [{"args": [IMAGE_OBJ, 32, 32, 4, fl, 28, 0], "setup": image_create_setup(dv, 1)}
                for dv in (False, True) for fl in (3, 7, 11)]},
    {"name": "Store_ImageUploadVolume", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [IMAGE_OBJ, 28, 0, PIXELS_SRC_OBJ], "setup": image_upload_setup(True, 2, 2, 2, rp)}
                for rp in (8, 16)]},
    {"name": "Store_ImageUploadData", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"Store_ImageUploadVolume": lambda mu: None},
     "inputs": [{"args": [IMAGE_OBJ, fmt, 0, 0, PIXELS_SRC_OBJ], "setup": image_upload_setup(iv, 2, 2, 2, 8)}
                for iv, fmt in ((False, 28), (False, 999), (True, 28))]},
    {"name": "Store_ImageSetupRenderTarget", "ret": "void", "builds": STORE,
     "fakes": {"Image_AllocProg": lambda mu: IMG_PROGS_VA + 4 * 0x68,
               "Store_ImageSetup": lambda mu: None},
     "inputs": [{"args": [4, 1280, 720, fmt, ct, TARGETS_VA + 4 * 32 if t4 else RT_TARGET_OBJ],
                 "setup": render_target_create_setup(pn, ms, t4)}
                for pn, fmt, ct, ms, t4 in (("$scene", 27, 1, 4, True), ("$ssao_csz", 28, 1, 1, False), ("$depth", 45, 0, 1, False))]},
    {"name": "Store_InitSizedTargetWithDepth", "ret": "void", "builds": STORE,
     "fakes": {"Store_ImageSetupRenderTarget": lambda mu: None},
     "inputs": [{"args": [0x1D, 512, 512, 0, 28, 0, RT_TARGET_OBJ], "setup": render_target_create_setup()}]},
    {"name": "R_InitExtraCamRenderTargets", "ret": "void", "builds": STORE,
     "fakes": {"Store_InitSizedTargetWithDepth": lambda mu: None},
     "inputs": [{"args": [512, 512, 256, 256, 1], "setup": render_target_create_setup()}]},
    {"name": "R_ShutdownExtraCamRenderTargets", "ret": "void", "builds": STORE,
     "fakes": {"Image_Release": lambda mu: None},
     "inputs": [{"args": [], "setup": extracam_shutdown_setup()}]},
    {"name": "Image_Generate2D", "ret": "void", "builds": STORE,
     "fakes": {"Store_ImageSetup": lambda mu: None, "Store_ImageUploadData": lambda mu: None},
     "inputs": [{"args": [IMAGE_OBJ, 255, 128, 64, 32], "setup": image_create_setup()}]},
]

for _fn_name in (
    "Image_LoadWhite",
    "Image_LoadBlack",
    "Image_LoadBlank",
    "Image_LoadGray",
    "Image_LoadLinearGray",
    "Image_LoadIdentityNormalMap",
    "Image_LoadWhiteTransparent",
):
    CASES.append({
        "name": _fn_name, "ret": "void", "builds": STORE,
        "fakes": {"Image_Generate2D": lambda mu: None},
        "inputs": [{"args": [IMAGE_OBJ], "setup": image_create_setup()}],
    })

_LM_NAMES = {1: '?$Image_LoadLightmapIntensity@$00', 2: '?$Image_LoadLightmapIntensity@$01', 3: '?$Image_LoadLightmapIntensity@$02', 4: '?$Image_LoadLightmapIntensity@$03', 5: '?$Image_LoadLightmapIntensity@$04', 6: '?$Image_LoadLightmapIntensity@$05', 7: '?$Image_LoadLightmapIntensity@$06', 8: '?$Image_LoadLightmapIntensity@$07', 9: '?$Image_LoadLightmapIntensity@$08', 10: '?$Image_LoadLightmapIntensity@$09', 11: '?$Image_LoadLightmapIntensity@$0L', 12: '?$Image_LoadLightmapIntensity@$0M', 13: '?$Image_LoadLightmapIntensity@$0N', 14: '?$Image_LoadLightmapIntensity@$0O', 15: '?$Image_LoadLightmapIntensity@$0P', 17: '?$Image_LoadLightmapIntensity@$0BB', 18: '?$Image_LoadLightmapIntensity@$0BC', 19: '?$Image_LoadLightmapIntensity@$0BD', 21: '?$Image_LoadLightmapIntensity@$0BF', 23: '?$Image_LoadLightmapIntensity@$0BH', 25: '?$Image_LoadLightmapIntensity@$0BJ', 28: '?$Image_LoadLightmapIntensity@$0BM', 31: '?$Image_LoadLightmapIntensity@$0BP'}
for _lm_n, _lm_sym in _LM_NAMES.items():
    CASES.append({
        "name": _lm_sym, "ret": "void", "builds": STORE,
        "fakes": {"Store_ImageSetup": lambda mu: None, "Store_ImageUploadData": lambda mu: None},
        "inputs": [{"args": [IMAGE_OBJ], "setup": image_create_setup()}],
    })


# --- Batch 9: r_state release, r_draw_lit, rb_draw3d emissive, Image_GetPicmip, r_material_consts, Material_Compare ---

B9_CTX_OBJ = CMD_CTX_OBJ
B9_SRC_OBJ = OBJECTS + 0x1000
B9_STATE_OBJ = CMD_STATE_OBJ
B9_VIEWINFO_OBJ = OBJECTS + 0x5000
B9_CMDBUF_OBJ = OBJECTS + 0x6000
B9_INPUT_OBJ = OBJECTS + 0x7000
B9_BACKEND_OBJ = OBJECTS + 0x8000
TREE_HEAD_OBJ = OBJECTS + 0xB000
TREE_NODE1_OBJ = OBJECTS + 0xB040
TREE_NODE2_OBJ = OBJECTS + 0xB080
TREE_DUMMY_OBJ = OBJECTS + 0xB0C0
DRAWLIST_ARR_OBJ = OBJECTS + 0xB100
WORKER_DATA_OBJ = OBJECTS + 0xB800
WORKER_CMD_OBJ = OBJECTS + 0xBC00
PICMIP_OUT_OBJ = OBJECTS + 0xBC40
CONST_BLOCK_OBJ = OBJECTS + 0xBC80
MTL0_OBJ = OBJECTS + 0xBE00
MTL1_OBJ = OBJECTS + 0xBF00
TS0_OBJ = OBJECTS + 0xC000
TS1_OBJ = OBJECTS + 0xC180
TECH0_OBJ = OBJECTS + 0xC300
TECH1_OBJ = OBJECTS + 0xC380
PS0_OBJ = OBJECTS + 0xC400
PS1_OBJ = OBJECTS + 0xC440
VS0_OBJ = OBJECTS + 0xC480
VS1_OBJ = OBJECTS + 0xC4C0
ARGS0_OBJ = OBJECTS + 0xC500
ARGS1_OBJ = OBJECTS + 0xC580
CDEF0_OBJ = OBJECTS + 0xC600
CDEF1_OBJ = OBJECTS + 0xC680
STR_POOL_OBJ = OBJECTS + 0xC700
MTL_PAIR_OBJ = OBJECTS + 0xC800
PASS_PAIR_OBJ = OBJECTS + 0xC820
OUT_TS_PAIR_OBJ = OBJECTS + 0xC840
OUT_LIT_PAIR_OBJ = OBJECTS + 0xC860
OUT_EM_PAIR_OBJ = OBJECTS + 0xC880


def state_tree_erase_setup(has_nodes=True):
    def setup(w):
        # Head sentinel (isNil = 1)
        w.write(TREE_HEAD_OBJ, struct.pack("<QQQBB6xQQ", TREE_HEAD_OBJ, TREE_HEAD_OBJ, TREE_HEAD_OBJ, 1, 1, 0, 0))
        if has_nodes:
            # Node1 with right child Node2 and left child Head
            w.write(TREE_NODE2_OBJ, struct.pack("<QQQBB6xQQ", TREE_HEAD_OBJ, TREE_NODE1_OBJ, TREE_HEAD_OBJ, 0, 0, 20, 0))
            w.write(TREE_NODE1_OBJ, struct.pack("<QQQBB6xQQ", TREE_HEAD_OBJ, TREE_HEAD_OBJ, TREE_NODE2_OBJ, 1, 0, 10, 0))
        else:
            w.write(TREE_NODE1_OBJ, struct.pack("<QQQBB6xQQ", TREE_HEAD_OBJ, TREE_HEAD_OBJ, TREE_HEAD_OBJ, 1, 1, 0, 0))
    return setup


PIPE_SIGS[("ID3D11DeviceContext", 114 * 8)] = "iq"

def release_state_objects_setup():
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        s0 = model.new("ID3D11Resource")
        s5 = model.new("ID3D11Resource")
        b_obj = model.new("ID3D11Resource")
        ds_obj = model.new("ID3D11Resource")
        w.u64(0x142C48470 + 0 * 8, s0)
        w.u64(0x142C48470 + 5 * 8, s5)
        # s_blendStates (14324B3D0)
        b_head = TREE_HEAD_OBJ
        b_node = TREE_NODE1_OBJ
        w.write(b_head, struct.pack("<QQQBB6xQQ", b_node, b_node, b_node, 1, 1, 0, 0))
        w.write(b_node, struct.pack("<QQQBB6xQQ", b_head, b_head, b_head, 1, 0, 0x111, b_obj))
        w.u64(0x14324B3D0, b_head)
        w.u64(0x14324B3D8, 1)
        # s_depthStencilStates (14324B3E0)
        ds_head = TREE_NODE2_OBJ
        ds_node = TREE_DUMMY_OBJ
        w.write(ds_head, struct.pack("<QQQBB6xQQ", ds_node, ds_node, ds_node, 1, 1, 0, 0))
        w.write(ds_node, struct.pack("<QQQBB6xQQ", ds_head, ds_head, ds_head, 1, 0, 0x222, ds_obj))
        w.u64(0x14324B3E0, ds_head)
        w.u64(0x14324B3E8, 1)
    return setup


def draw_lit_callback_setup(need_resolve=1, sonar_in_use=False, is_extra_cam=False, rt_id=4):
    def setup(w):
        w.u64(B9_CTX_OBJ, B9_SRC_OBJ)
        w.u64(B9_CTX_OBJ + 8, B9_STATE_OBJ)
        w.u64(0x14091DEF0, B9_SRC_OBJ)
        w.u64(0x14091DEF8, B9_STATE_OBJ)
        w.u64(B9_VIEWINFO_OBJ + 0x7A0, DRAWLIST_ARR_OBJ)
        w.u64(B9_VIEWINFO_OBJ + 0x7A8, B9_INPUT_OBJ)
        w.u8(B9_VIEWINFO_OBJ + 0x7B4, rt_id)
        w.u8(B9_VIEWINFO_OBJ + 0x980, 1 if is_extra_cam else 0)
        w.u8(B9_VIEWINFO_OBJ + 0xAF0, 1 if sonar_in_use else 0)
        w.write(B9_VIEWINFO_OBJ + 0x150, struct.pack("<iiii", 0, 0, 1280, 720))
        for i in range(29):
            base = DRAWLIST_ARR_OBJ + i * 0x38
            w.u64(base + 0x00, OBJECTS + 0x4000)
            w.u32(base + 0x08, 12)
            w.u32(base + 0x34, need_resolve)
        for rtid in (4, 6, 7, 21, 22, 23, 24, 0x39):
            rt_va = TARGETS_VA + rtid * 32
            w.u64(rt_va + 0x00, IMG_PROGS_VA + rtid * 0x68)
            w.write(rt_va + 0x18, struct.pack("<H", 1280))
            w.write(rt_va + 0x1A, struct.pack("<H", 720))
        # userData at TREE_DUMMY_OBJ
        w.write(TREE_DUMMY_OBJ, struct.pack("<BB2xi", rt_id, 0, 18))
    return setup


def draw_lit_cmd_setup(draw_list_type=2, part_index=0, part_count=1):
    def setup(w):
        draw_lit_callback_setup(1, False, False, 4)(w)
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11DeviceContext")
        # GfxCmdBuf at WORKER_DATA_OBJ + 0x88 + 2 * 0x18
        cmd_buf_va = WORKER_DATA_OBJ + 0x88 + 2 * 0x18
        w.u64(cmd_buf_va + 0x00, dev)
        w.u64(cmd_buf_va + 0x08, WORKER_DATA_OBJ + 0x400)
        w.write(cmd_buf_va + 0x10, struct.pack("<H", 1))  # viewIndex = 1
        w.write(cmd_buf_va + 0x12, struct.pack("<H", 2))  # deviceIndex = 2
        # dx.cmdBuf[1].context[2] at 0x1427F1D80 + 0x520 + (1 * 0x53 + 2) * 8
        idx = 1 * 0x53 + 2
        w.u64(0x1427F1D80 + 0x520 + idx * 8, dev)
        # DrawLitWorkerCmd
        w.u64(WORKER_CMD_OBJ + 0x00, B9_BACKEND_OBJ)
        w.u64(WORKER_CMD_OBJ + 0x08, WORKER_DATA_OBJ)
        w.u64(WORKER_CMD_OBJ + 0x10, B9_VIEWINFO_OBJ)
        w.u64(WORKER_CMD_OBJ + 0x18, DRAWLIST_ARR_OBJ)
        w.u8(WORKER_CMD_OBJ + 0x20, part_index)
        w.u8(WORKER_CMD_OBJ + 0x21, part_count)
        w.u8(WORKER_CMD_OBJ + 0x22, 2)  # cmdBufType = 2
        w.u8(WORKER_CMD_OBJ + 0x23, draw_list_type)
    return setup


def picmip_setup(no_picmip=0, semantic=2, picmip_val=2, bump_val=1, spec_val=3):
    def setup(w):
        w.u8(IMAGE_OBJ + 0x9, semantic)
        w.u8(IMAGE_OBJ + 0xE, no_picmip)
        w.u32(0x14444D210, picmip_val & 0xFFFFFFFF)
        w.u32(0x14444D214, bump_val & 0xFFFFFFFF)
        w.u32(0x14444D218, spec_val & 0xFFFFFFFF)
    return setup


def material_consts_setup(diff_mode=0, post=None):
    """post(w): further writes on top (Material_Compare's inputs change one field each)."""
    def setup(w):
        # Strings
        w.write(STR_POOL_OBJ + 0x00, b"ps_lit_main\0")
        w.write(STR_POOL_OBJ + 0x20, b"ps_lit_alt\0")
        w.write(STR_POOL_OBJ + 0x40, b"vs_lit_main\0")
        w.write(STR_POOL_OBJ + 0x60, b"ts_world_lit\0")
        w.write(STR_POOL_OBJ + 0x80, b"flag_cloth\0")
        w.write(STR_POOL_OBJ + 0xA0, b"mtl_alpha\0")
        w.write(STR_POOL_OBJ + 0xC0, b"mtl_beta\0")
        # Literal float vec4s
        w.write(STR_POOL_OBJ + 0x100, struct.pack("<ffff", 1.0, 2.0, 3.0, 4.0))
        w.write(STR_POOL_OBJ + 0x110, struct.pack("<ffff", 1.0, 2.0, 3.0, 5.0 if diff_mode == 1 else 4.0))
        # Constant defs (0x20 each)
        w.write(CDEF0_OBJ + 0x00, struct.pack("<I12sffff", 0x1111, b"c0\0", 0.5, 0.5, 0.5, 1.0))
        w.write(CDEF0_OBJ + 0x20, struct.pack("<I12sffff", 0x2222, b"c1\0", 0.25, 0.5, 0.75, 1.0))
        w.write(CDEF1_OBJ + 0x00, struct.pack("<I12sffff", 0x1111, b"c0\0", 0.5, 0.5, 0.5, 1.0))
        w.write(CDEF1_OBJ + 0x20, struct.pack("<I12sffff", 0x2222, b"c1\0", 0.25, 0.5, 0.75, 2.0 if diff_mode == 2 else 1.0))
        # Shader arguments (4 args: type 3, type 5, type 6, type 7)
        w.write(ARGS0_OBJ + 0x00, struct.pack("<HHHHQ", 3, 0, 1, 0, 0))
        w.write(ARGS0_OBJ + 0x10, struct.pack("<HHHHHBB4x", 5, 16, 1, 0, 42, 0, 1))
        w.write(ARGS0_OBJ + 0x20, struct.pack("<HHHHQ", 6, 32, 1, 0, 0x2222))
        w.write(ARGS0_OBJ + 0x30, struct.pack("<HHHHQ", 7, 16, 1, 0, STR_POOL_OBJ + 0x100))

        w.write(ARGS1_OBJ + 0x00, struct.pack("<HHHHQ", 3, 0, 1, 0, 0))
        w.write(ARGS1_OBJ + 0x10, struct.pack("<HHHHHBB4x", 5, 16, 1, 0, 43 if diff_mode == 3 else 42, 0, 1))
        w.write(ARGS1_OBJ + 0x20, struct.pack("<HHHHQ", 6, 32, 1, 0, 0x2222))
        w.write(ARGS1_OBJ + 0x30, struct.pack("<HHHHQ", 7, 16, 1, 0, STR_POOL_OBJ + 0x110))

        w.u64(PS0_OBJ, STR_POOL_OBJ + 0x00)
        w.u64(PS1_OBJ, STR_POOL_OBJ + (0x20 if diff_mode == 4 else 0x00))
        w.u64(VS0_OBJ, STR_POOL_OBJ + 0x40)
        w.u64(VS1_OBJ, STR_POOL_OBJ + 0x40)

        # MaterialTechnique (passArray at +0x10)
        for tech_va, ps_va, vs_va, args_va in ((TECH0_OBJ, PS0_OBJ, VS0_OBJ, ARGS0_OBJ), (TECH1_OBJ, PS1_OBJ, VS1_OBJ, ARGS1_OBJ)):
            w.u64(tech_va + 0x00, STR_POOL_OBJ + 0x60)
            w.write(tech_va + 0x08, struct.pack("<H", 0x04))  # flags
            w.write(tech_va + 0x0A, struct.pack("<H", 1))     # passCount
            # passArray[0] at +0x10
            w.u64(tech_va + 0x10 + 0x08, vs_va)
            w.u64(tech_va + 0x10 + 0x10, ps_va)
            w.u8(tech_va + 0x10 + 0x18, 0)  # perPrimArgCount
            w.u8(tech_va + 0x10 + 0x19, 1)  # perObjArgCount (skips arg[0])
            w.u8(tech_va + 0x10 + 0x1A, 3)  # stableArgCount (args[1..3])
            w.u64(tech_va + 0x10 + 0x20, args_va)

        # MaterialTechniqueSet
        for ts_va, tech_va in ((TS0_OBJ, TECH0_OBJ), (TS1_OBJ, TECH1_OBJ)):
            w.u64(ts_va + 0x00, STR_POOL_OBJ + (0x80 if diff_mode == 5 else 0x60))
            w.u64(ts_va + 0x10 + 0 * 8, tech_va)  # techniques[0] (prepass)
            w.u64(ts_va + 0x10 + 3 * 8, 0)        # techniques[3] (emissive)
            w.u64(ts_va + 0x10 + 4 * 8, tech_va)  # techniques[4] (lit)

        # Material
        for mtl_va, name_va, ts_va, cdef_va, sk in (
            (MTL0_OBJ, STR_POOL_OBJ + 0xA0, TS0_OBJ, CDEF0_OBJ, 4),
            (MTL1_OBJ, STR_POOL_OBJ + 0xC0, TS1_OBJ, CDEF1_OBJ, 5 if diff_mode == 6 else 4),
        ):
            w.u64(mtl_va + 0x00, name_va)
            w.u32(mtl_va + 0x08, 0x02)     # gameFlags
            w.u8(mtl_va + 0x0D, sk)        # sortKey
            w.u8(mtl_va + 0x57, 0x09)      # stateFlags (bit 0 and bit 3 set)
            w.u64(mtl_va + 0x60, ts_va)    # techniqueSet
            w.u64(mtl_va + 0x70, cdef_va)  # constantTable

        w.u64(MTL_PAIR_OBJ + 0, MTL0_OBJ)
        w.u64(MTL_PAIR_OBJ + 8, MTL1_OBJ)
        w.u64(PASS_PAIR_OBJ + 0, TECH0_OBJ + 0x10)
        w.u64(PASS_PAIR_OBJ + 8, TECH1_OBJ + 0x10)
        if post:
            post(w)
    return setup


MC_PREPASS_OBJ = OBJECTS + 0xD000  # a prepass technique of its own (the base shares the lit one)
MC_STR_OBJ = OBJECTS + 0xD100      # longer strings


def _mc_same_consts(w):
    """Both sides read the same constant table and arguments, so the pixel-constant comparison finds them equal
    (with the base's separate copies it compares their addresses' targets and decides before the vertex shaders)."""
    w.u64(MTL1_OBJ + 0x70, CDEF0_OBJ)
    w.u64(TECH1_OBJ + 0x10 + 0x20, ARGS0_OBJ)


def _mc(*steps):
    def post(w):
        for step in steps:
            step(w)
    return post


def _mc_long_names(w):
    name = b"vs_" + b"x" * 200 + b"\0"
    w.write(MC_STR_OBJ, name)
    w.u64(VS0_OBJ, MC_STR_OBJ)
    w.u64(VS1_OBJ, MC_STR_OBJ)


def _mc_prepass_flags(w):
    w.write(MC_PREPASS_OBJ + 0x08, struct.pack("<H", 0x404))
    w.u64(TS0_OBJ + 0x10, MC_PREPASS_OBJ)


def _mc_emissive_only(ps_alt=False, same_consts=False, vs=None):
    def post(w):
        if same_consts:
            _mc_same_consts(w)
        if vs is not None:
            vs(w)
        for ts, tech in ((TS0_OBJ, TECH0_OBJ), (TS1_OBJ, TECH1_OBJ)):
            w.u64(ts + 0x10 + 4 * 8, 0)
            w.u64(ts + 0x10 + 3 * 8, tech)
        if ps_alt:
            w.u64(PS1_OBJ, STR_POOL_OBJ + 0x20)
    return post


# Material_Compare: on top of two materials that compare equal up to their names, each input changes one field, so
# every stage of the comparison is reached and decides, both ways
MATERIAL_COMPARE_POSTS = [
    lambda w: w.u32(MTL0_OBJ + 0x08, 0x0A),                            # gameFlags bit 3
    lambda w: w.u32(MTL1_OBJ + 0x08, 0x0A),
    lambda w: w.u64(TS0_OBJ + 0x10 + 4 * 8, 0),                        # a lit technique on one side only
    lambda w: w.u64(TS1_OBJ + 0x10 + 3 * 8, TECH1_OBJ),                # an emissive technique on one side only
    lambda w: w.u8(MTL0_OBJ + 0x57, 0x0D),                             # stateFlags bit 2
    lambda w: w.u8(MTL0_OBJ + 0x0D, 5),                                # sortKey, the other way
    lambda w: (w.u64(TS0_OBJ + 0x30, 0), w.u64(TS1_OBJ + 0x30, 0), w.u32(MTL0_OBJ + 0x08, 0x102)),  # unlit: bit 8
    lambda w: (w.u64(TS0_OBJ + 0x30, 0), w.u64(TS1_OBJ + 0x30, 0)),   # unlit and no emissive: names decide
    lambda w: w.u32(MTL1_OBJ + 0x08, 0x00),                            # gameFlags bit 1
    lambda w: w.u64(TS1_OBJ + 0x10, 0),                                # a prepass technique on one side only
    _mc_prepass_flags,                                                 # prepass sort keys differ (flags 0x400)
    lambda w: w.u8(MTL1_OBJ + 0x57, 0x01),                             # stateFlags bit 3
    lambda w: (w.u8(MTL0_OBJ + 0x57, 0x01), w.u8(MTL1_OBJ + 0x57, 0x01)),  # no pixel-constant compare
    lambda w: w.u64(PS0_OBJ, STR_POOL_OBJ + 0x20),                     # pixel shader names, the other way
    _mc_same_consts,                                                   # equal pixel constants: on to the vertex shaders
    _mc(_mc_same_consts, lambda w: w.u64(VS1_OBJ, STR_POOL_OBJ + 0x60)),  # vertex shader names differ
    _mc(_mc_same_consts, lambda w: w.u64(VS0_OBJ, STR_POOL_OBJ + 0x60)),
    _mc(_mc_same_consts, lambda w: w.u64(VS0_OBJ, 0)),                 # a vertex shader with no name
    _mc(_mc_same_consts, lambda w: w.u64(VS1_OBJ, 0)),
    _mc(_mc_same_consts, _mc_long_names),                              # names past the 128-byte copy
    _mc_emissive_only(),                                               # the emissive comparison
    _mc_emissive_only(ps_alt=True),
    _mc_emissive_only(same_consts=True),
    _mc_emissive_only(same_consts=True, vs=lambda w: w.u64(VS1_OBJ, STR_POOL_OBJ + 0x60)),
    _mc_emissive_only(same_consts=True, vs=lambda w: w.u64(VS0_OBJ, 0)),
    _mc_emissive_only(same_consts=True, vs=lambda w: w.u64(VS1_OBJ, 0)),
    _mc_emissive_only(same_consts=True, vs=_mc_long_names),
    _mc(_mc_same_consts, lambda w: w.u64(TS1_OBJ, STR_POOL_OBJ + 0x80)),  # technique set names
    _mc(_mc_same_consts, lambda w: w.u64(TS0_OBJ, STR_POOL_OBJ + 0x80)),
    _mc(_mc_same_consts, lambda w: (w.u64(MTL0_OBJ, STR_POOL_OBJ + 0xC0), w.u64(MTL1_OBJ, STR_POOL_OBJ + 0xA0))),
    _mc(_mc_same_consts, lambda w: w.u64(MTL1_OBJ, STR_POOL_OBJ + 0xA0)),  # equal names
]


from unicorn.x86_const import UC_X86_REG_RCX, UC_X86_REG_RDX
def _strstr_import(m, mu):
    hay_va = mu.reg_read(UC_X86_REG_RCX)
    needle_va = mu.reg_read(UC_X86_REG_RDX)
    hay = m.read_cstr(hay_va)
    needle = m.read_cstr(needle_va)
    idx = hay.find(needle)
    return (hay_va + idx) if idx != -1 else 0


STRSTR_IMPORTS = {"vcruntime140.dll!strstr": (_strstr_import, 2)}

CASES.extend([
    {"name": "Store_StateTreeErase", "ret": "void", "builds": STORE,
     "fakes": {"??3@YAXPEAX_K@Z": lambda mu: None},
     "observe": {"??3@YAXPEAX_K@Z": "qq"},
     "inputs": [{"args": [0x14324B3D0, 0x14324B3D0, TREE_NODE1_OBJ], "setup": state_tree_erase_setup(hn)}
                for hn in (False, True)]},
    {"name": "Store_ReleaseStateObjects", "ret": "void", "builds": STORE,
     "fakes": {"Store_StateTreeErase": lambda mu: None, "??3@YAXPEAX_K@Z": lambda mu: None},
     "inputs": [{"args": [], "setup": release_state_objects_setup()}]},
    {"name": "R_DrawSonarCallback", "ret": "void", "builds": STORE,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_DrawSurfs": lambda mu: None},
     "inputs": [{"args": [0, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawLitQuasiOpaqueCallback", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Resolve": lambda mu: None, "R_DrawSurfs": lambda mu: None},
     "inputs": [{"args": [0, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(nr)} for nr in (0, 1)]},
    {"name": "R_DrawTransCallback", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Resolve": lambda mu: None, "R_DrawSurfs": lambda mu: None},
     "inputs": [{"args": [TREE_DUMMY_OBJ, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(nr, False, False, af)}
                for nr, af in ((0, 0), (1, 1))]},
    {"name": "R_DrawViewModelTransCallback", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Resolve": lambda mu: None, "R_DrawSurfs": lambda mu: None},
     "inputs": [{"args": [0, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(nr, sn)}
                for nr, sn in ((0, False), (1, True))]},
    {"name": "R_PostBlurCallback", "ret": "void", "builds": STORE,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_DrawSurfs": lambda mu: None},
     "inputs": [{"args": [TREE_DUMMY_OBJ, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(0, sn)}
                for sn in (False, True)]},
    {"name": "R_DrawEmissiveOpaqueCallback", "ret": "void", "builds": STORE,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_DrawSurfs": lambda mu: None},
     "inputs": [{"args": [0, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(0, sn)}
                for sn in (False, True)]},
    {"name": "R_DrawEmissiveFXCallback", "ret": "void", "builds": STORE,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Resolve": lambda mu: None, "R_DrawSurfs": lambda mu: None},
     "inputs": [{"args": [TREE_DUMMY_OBJ, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(nr, False, ec, rt)}
                for nr, ec, rt in ((0, False, 4), (1, False, 5), (1, True, 4))]},
    {"name": "R_DrawLit", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ, dt], "setup": draw_lit_callback_setup()} for dt in (2, 5, 9, 12, 13, 99)]},
    {"name": "R_DrawLitBsp", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ, dt], "setup": draw_lit_callback_setup()} for dt in (0, 3, 7, 10, 99)]},
    {"name": "R_DrawLitStaticModel", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ, dt], "setup": draw_lit_callback_setup()} for dt in (1, 4, 8, 11, 99)]},
    {"name": "R_DrawSonar", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawLitQuasiOpaque", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawTransInternal", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ, af], "setup": draw_lit_callback_setup()} for af in (0, 1)]},
    {"name": "R_DrawTrans", "ret": "void", "builds": STORE,
     "fakes": {"R_DrawTransInternal": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawTransPostFX", "ret": "void", "builds": STORE,
     "fakes": {"R_DrawTransInternal": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawViewModelTrans", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawPostBlur", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ, 4], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawEmissiveOpaque", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "?R_DrawEmissiveFX@@YAXPEBUGfxViewInfo@@PEAUGfxCmdBuf@@HHE@Z", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_SetDebugShaderFeatures": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ, 18, 2, 4], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawEmissiveFX", "ret": "void", "builds": STORE,
     "fakes": {"?R_DrawEmissiveFX@@YAXPEBUGfxViewInfo@@PEAUGfxCmdBuf@@HHE@Z": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawViewmodelFX", "ret": "void", "builds": STORE,
     "fakes": {"?R_DrawEmissiveFX@@YAXPEBUGfxViewInfo@@PEAUGfxCmdBuf@@HHE@Z": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": draw_lit_callback_setup()}]},
    {"name": "R_DrawLitCmd", "ret": "void", "builds": STORE,
     "fakes": {"R_DrawLit": lambda mu: None, "R_DrawSonar": lambda mu: None, "R_DrawTrans": lambda mu: None,
               "R_DrawTransPostFX": lambda mu: None, "R_DrawLitQuasiOpaque": lambda mu: None,
               "R_DrawEmissiveOpaque": lambda mu: None, "?R_DrawEmissiveFX@@YAXPEBUGfxViewInfo@@PEAUGfxCmdBuf@@@Z": lambda mu: None,
               "R_DrawViewmodelFX": lambda mu: None, "R_DrawViewModelTrans": lambda mu: None},
     "inputs": [{"args": [WORKER_CMD_OBJ], "setup": draw_lit_cmd_setup(dt, pi, pc)}
                for dt, pi, pc in ((2, 0, 1), (6, 0, 2), (14, 1, 2), (16, 0, 1), (17, 0, 1), (18, 0, 1), (20, 0, 1), (21, 0, 1))]},
    {"name": "R_DrawLitBspCmd", "ret": "void", "builds": STORE,
     "fakes": {"R_DrawLitBsp": lambda mu: None},
     "inputs": [{"args": [WORKER_CMD_OBJ], "setup": draw_lit_cmd_setup(dt, pi, pc)}
                for dt, pi, pc in ((0, 0, 1), (3, 0, 2), (7, 1, 2), (10, 0, 1))]},
    {"name": "Image_GetPicmip", "ret": "void", "builds": STORE,
     "inputs": [{"args": [IMAGE_OBJ, PICMIP_OUT_OBJ], "setup": picmip_setup(np, sem, pv, 1, 3)}
                for np, sem, pv in ((1, 2, 2), (0, 0, 2), (0, 2, 2), (0, 2, -1), (0, 2, 5), (0, 5, 2), (0, 8, 2), (0, 15, 2), (0, 30, 2))]},
    {"name": "R_GetPixelLiteralConsts", "ret": "void", "builds": STORE,
     "inputs": [{"args": [MTL0_OBJ, TECH0_OBJ + 0x10, CONST_BLOCK_OBJ], "setup": material_consts_setup()}]},
    {"name": "R_ComparePixelConsts", "ret": "int", "builds": STORE,
     "inputs": [{"args": [MTL_PAIR_OBJ, PASS_PAIR_OBJ], "setup": material_consts_setup(dm)} for dm in (0, 1, 2, 3)]},
    {"name": "R_DrawSurfStandardPrepassSortKey", "ret": "uint", "builds": STORE, "imports": STRSTR_IMPORTS,
     "inputs": [{"args": [MTL0_OBJ], "setup": material_consts_setup(dm)} for dm in (0, 5)]},
    {"name": "Material_CompareBySortKeyAndTechnique", "ret": "int", "builds": STORE,
     "inputs": [{"args": [MTL0_OBJ, MTL1_OBJ, OUT_TS_PAIR_OBJ, OUT_LIT_PAIR_OBJ, OUT_EM_PAIR_OBJ],
                 "setup": material_consts_setup(dm)} for dm in (0, 6)] +
               [{"args": [MTL0_OBJ, MTL1_OBJ, OUT_TS_PAIR_OBJ, OUT_LIT_PAIR_OBJ, OUT_EM_PAIR_OBJ],
                 "setup": material_consts_setup(0, post)} for post in MATERIAL_COMPARE_POSTS[:12]]},
    {"name": "Material_Compare", "ret": "bool", "builds": STORE, "imports": STRSTR_IMPORTS,
     "inputs": [{"args": [MTL0_OBJ, MTL1_OBJ], "setup": material_consts_setup(dm)} for dm in (0, 1, 3, 4, 6)] +
               [{"args": [MTL0_OBJ, MTL1_OBJ], "setup": material_consts_setup(0, post)}
                for post in MATERIAL_COMPARE_POSTS]},
])

for _cb_sym in (
    "?$R_DrawLitCallback@$01$0A@$03",
    "?$R_DrawLitCallback@$04$00$03",
    "?$R_DrawLitCallback@$08$0A@$07",
    "?$R_DrawLitCallback@$0M@$00$07",
    "?$R_DrawLitCallback@$0N@$00$06",
):
    CASES.append({
        "name": _cb_sym, "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
        "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Resolve": lambda mu: None, "R_DrawSurfs": lambda mu: None},
        "inputs": [{"args": [0, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(nr)} for nr in (0, 1)],
    })

for _cb_sym in (
    "?$R_DrawLitBspCallback@$0A@$0A@$03",
    "?$R_DrawLitBspCallback@$02$00$03",
    "?$R_DrawLitBspCallback@$06$0A@$07",
    "?$R_DrawLitBspCallback@$09$00$07",
):
    CASES.append({
        "name": _cb_sym, "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
        "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Resolve": lambda mu: None, "R_DrawSurfsBsp": lambda mu: None},
        "inputs": [{"args": [0, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(nr)} for nr in (0, 1)],
    })

for _cb_sym in (
    "?$R_DrawLitStaticModelCallback@$00$0A@$03",
    "?$R_DrawLitStaticModelCallback@$03$00$03",
    "?$R_DrawLitStaticModelCallback@$07$0A@$07",
    "?$R_DrawLitStaticModelCallback@$0L@$00$07",
):
    CASES.append({
        "name": _cb_sym, "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
        "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Resolve": lambda mu: None, "R_DrawSurfsStaticModel": lambda mu: None},
        "inputs": [{"args": [0, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": draw_lit_callback_setup(nr)} for nr in (0, 1)],
    })


# --- Batch 10: 40 gfx_d3d shadows, filters, drawsurf, staticmodel, sky, fog, and command-buffer functions ---
PIPE_SIGS.update({
    ("ID3D11DeviceContext", 7 * 8): "iip",
    ("ID3D11DeviceContext", 16 * 8): "iip",
    ("ID3D11DeviceContext", 24 * 8): "i",
    ("ID3D11DeviceContext", 50 * 8): "pp",
    ("ID3D11DeviceContext", 58 * 8): "pi",
})
PIPE_DUMPS[("ID3D11DeviceContext", 50 * 8)] = {1: 16}

B10_DVAR_SF_LIST = BUF_BASE + 0xC000
B10_DVAR_SF_DRAW = BUF_BASE + 0xC080
B10_DVAR_SORT_SM = BUF_BASE + 0xC100
B10_DVAR_FULL_PP = BUF_BASE + 0xC180
B10_CMDLIST_SLOT_OBJ = BUF_BASE + 0xC200
B10_VEC_OBJ = BUF_BASE + 0xC280
B10_SORT_IDX_OBJ = BUF_BASE + 0xC300
B10_SORT_DIST_OBJ = BUF_BASE + 0xC380
B10_WORLD_OBJ = BUF_BASE + 0xC400
B10_SMODEL_INST_OBJ = BUF_BASE + 0xCA00
B10_XMODEL_OBJ = BUF_BASE + 0xCC00
B10_XSURF_OBJ = BUF_BASE + 0xCE00
B10_QRCODE_OBJ = BUF_BASE + 0xD000
B10_IMG_SRC_OBJ = BUF_BASE + 0xD100
B10_IMG_DST_OBJ = BUF_BASE + 0xD300
B10_INDICES_OBJ = BUF_BASE + 0xD500
B10_DRAWSURF_POOL_OBJ = BUF_BASE + 0xD600
B10_RET_DS_OBJ = BUF_BASE + 0xD700
B10_JQ_BATCH_OBJ = BUF_BASE + 0xD800
B10_JQ_WCMD_OBJ = BUF_BASE + 0xD980
B10_CLIP_OBJ = BUF_BASE + 0xDA00
B10_CB_USERDATA_OBJ = BUF_BASE + 0xDC00
B10_SUNFLARE_DYN_OBJ = BUF_BASE + 0xDC80
B10_TINT_OBJ = BUF_BASE + 0xDD00
B10_BLIND_OUT_OBJ = BUF_BASE + 0xDD20
B10_GLARE_OUT_OBJ = BUF_BASE + 0xDD40
B10_TAP_OFF_OBJ = BUF_BASE + 0xDD80
B10_TAP_W_OBJ = BUF_BASE + 0xDE00
B10_FILTER_PASS_OBJ = BUF_BASE + 0xDE80
B10_FILTER_OBJ = BUF_BASE + 0xE000
B10_BACKEND_LARGE_OBJ = 0x143300000


def b10_cmdbuf_setup(surf_count=4, cmd_valid=1, sf_mode=1, sf_draw=True, sonar_in_use=True, sonar_blur=2.0, post_bloom=False, extra_cam=False, wp_count=2):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11DeviceContext")
        cmd_list = model.new("ID3D11Resource")
        rtv = model.new("ID3D11View")
        dsv = model.new("ID3D11View")
        w.u64(DX_VA + 0x10, dev)
        w.u64(0x14283E658, B10_BACKEND_LARGE_OBJ)
        w.u64(GLOBAL_STATE_VA + 0xD0, dev)
        w.u8(GLOBAL_STATE_VA + 0x5404, 0x39)
        w.u64(0x14091DEF0, GLOBAL_SOURCE_VA)
        w.u64(0x14091DEF8, GLOBAL_STATE_VA)

        write_dvar(w, 0x1427E7010, B10_DVAR_SF_LIST, True, 6, sf_mode)
        write_dvar(w, 0x1427E7248, B10_DVAR_SF_DRAW, True, 1, 1 if sf_draw else 0)

        for rtid in (4, 0x39, 0x3A):
            rt_va = TARGETS_VA + rtid * 32
            w.u64(rt_va + 0x00, IMG_PROGS_VA + rtid * 0x68)
            w.u64(rt_va + 0x08, rtv)
            w.u64(rt_va + 0x10, dsv)
            w.write(rt_va + 0x18, struct.pack("<HH", 640, 360))

        w.write(B9_VIEWINFO_OBJ + 0x150, struct.pack("<iiii", 0, 0, 1280, 720))
        w.u32(B9_VIEWINFO_OBJ + 0x198, 0)
        w.u32(B9_VIEWINFO_OBJ + 0x19C, 0)
        w.u64(B9_VIEWINFO_OBJ + 0x7A0, DRAWLIST_ARR_OBJ)
        w.u64(B9_VIEWINFO_OBJ + 0x7A8, B9_INPUT_OBJ)
        w.u8(B9_VIEWINFO_OBJ + 0x7B4, 4)
        w.u8(B9_VIEWINFO_OBJ + 0x980, 1 if extra_cam else 0)
        w.u8(B9_VIEWINFO_OBJ + 0xAF0, 1 if sonar_in_use else 0)
        w.write(B9_VIEWINFO_OBJ + 0xAF4, struct.pack("<f", sonar_blur))
        w.u8(B9_VIEWINFO_OBJ + 0xC54, 1 if post_bloom else 0)

        w.u32(0x143BFB094, wp_count)

        for i in range(29):
            base = DRAWLIST_ARR_OBJ + i * 0x38
            w.u64(base + 0x00, B10_DRAWSURF_POOL_OBJ)
            w.u32(base + 0x08, surf_count)

        wdata_va = B10_BACKEND_LARGE_OBJ + 0x4BEA60
        for idx in (0, 1, 2, 6, 17, 19, 22):
            w.u32(wdata_va + idx * 4, cmd_valid)
            slot_va = B10_CMDLIST_SLOT_OBJ + idx * 8
            w.u64(slot_va, cmd_list)
            w.u64(wdata_va + 0x88 + idx * 0x18 + 0x00, dev)
            w.u64(wdata_va + 0x88 + idx * 0x18 + 0x08, slot_va)
    return setup


def b10_fog_setup(cur_density=0.5):
    def setup(w):
        fog_base = 0x1427F1138
        w.write(fog_base, bytes((i & 0xFF) for i in range(0x1E4 * 2)))
        w.write(fog_base + 2 * 0x50 + 0x1C, struct.pack("<f", cur_density))
    return setup


def b10_lod_setup(valid_bits=0x5):
    def setup(w):
        w.write(0x1427F18E0, struct.pack("<3f", 100.0, 200.0, 300.0))
        w.write(0x1427F18E0 + 0x3C + 0 * 12, struct.pack("<3f", 10.0, 20.0, 30.0))
        w.write(0x1427F18E0 + 0x3C + 2 * 12, struct.pack("<3f", 50.0, 60.0, 70.0))
        w.u32(0x1427F18E0 + 0x6C, valid_bits)
        w.write(B10_VEC_OBJ, struct.pack("<3f", 12.0, 24.0, 36.0))
    return setup


def b10_smodel_sort_setup():
    def setup(w):
        indices = [10, 20, 30, 40, 50, 60]
        dists = [15.0, 80.0, 25.0, 90.0, 5.0, 60.0]
        w.write(B10_SORT_IDX_OBJ, struct.pack("<6H", *indices))
        w.write(B10_SORT_DIST_OBJ, struct.pack("<6f", *dists))
    return setup


def b10_smodel_world_setup(surf_flags=0x80, scale=0.5):
    def setup(w):
        w.u64(0x1428383F8, B10_WORLD_OBJ)
        w.u32(B10_WORLD_OBJ + 0x458, 2)
        w.u64(B10_WORLD_OBJ + 0x4E0, B10_SMODEL_INST_OBJ)
        for i in range(2):
            inst = B10_SMODEL_INST_OBJ + i * 0xD0
            w.write(inst + 0x34, struct.pack("<f", scale * (i + 1)))
            w.u64(inst + 0x38, B10_XMODEL_OBJ)
        w.u8(B10_XMODEL_OBJ + 0x0A, 2)
        w.u64(B10_XMODEL_OBJ + 0x40, B10_XSURF_OBJ)
        w.write(B10_XMODEL_OBJ + 0x50 + 0x04, struct.pack("<HH", 2, 0))
        w.write(B10_XSURF_OBJ + 0 * 0x70 + 0x02, struct.pack("<H", 0))
        w.write(B10_XSURF_OBJ + 1 * 0x70 + 0x02, struct.pack("<H", surf_flags))
    return setup


def b10_drawsurf_setup(sort_on=True, sf_list=1, has_tech=True, game_flags=0, sort_key=24, overflow=False):
    def setup(w):
        write_dvar(w, 0x1427E7068, B10_DVAR_SORT_SM, True, 1, 1 if sort_on else 0)
        write_dvar(w, 0x1427E7010, B10_DVAR_SF_LIST, True, 6, sf_list)
        w.u8(0x142C402F0 + 5, 3)  # emissiveTechType = 3
        w.u64(0x1427E7320, B10_BACKEND_LARGE_OBJ)
        w.u32(B10_BACKEND_LARGE_OBJ + 0x4B59B4, 0)

        w.u8(MTL0_OBJ + 0x08, game_flags)
        w.u8(MTL0_OBJ + 0x0D, sort_key)
        w.u64(MTL0_OBJ + 0x10, 0x1122334455667788)
        w.u64(MTL0_OBJ + 0x60, TS0_OBJ)
        w.u64(TS0_OBJ + 0x10 + 3 * 8, TECH0_OBJ if has_tech else 0)

        keys = [90, 10, 70, 30, 50, 20, 80, 40, 60, 15, 85, 25]
        w.write(B10_DRAWSURF_POOL_OBJ, struct.pack(f"<{len(keys)}Q", *keys))

        scene_va = 0x14266D500
        for reg in (1, 4, 8, 10, 15, 17, 20, 22, 24, 25, 26, 27, 28):
            w.u32(scene_va + 0xDFD10 + reg * 4, 1 if overflow else 16)
            w.u32(scene_va + 0xDFDD8 + reg * 4, 1 if overflow else 2)
            w.u64(scene_va + 0xDFEA0 + reg * 8, B10_DRAWSURF_POOL_OBJ)
    return setup


def b10_qrcode_setup():
    def setup(w):
        for i in range(12):
            w.write(0x142C3EDA0 + i * 4, struct.pack("<f", float(i + 1) * 0.5))
        w.write(B10_QRCODE_OBJ, b"\x00" * 0xC0)
    return setup


def b10_resample_setup():
    def setup(w):
        src_bytes = bytes(((i * 37 + 13) & 0xFF) for i in range(64 * 3))
        w.write(B10_IMG_SRC_OBJ, src_bytes)
        w.write(B10_IMG_DST_OBJ, b"\x00" * (64 * 3))
    return setup


def b10_depth_cb_setup(cmd_type=26, data_size=0x20):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11DeviceContext")
        for i in range(4):
            w.u64(DX_VA + 0x18 + i * 8, 0xCB00 + i)
        cmd_buf_va = WORKER_DATA_OBJ + 0x88 + cmd_type * 0x18
        w.u64(cmd_buf_va + 0x00, dev)
        w.u64(cmd_buf_va + 0x08, B10_CMDLIST_SLOT_OBJ)
        w.write(cmd_buf_va + 0x10, struct.pack("<HH", 1, 2))
        idx = 1 * 0x53 + 2
        w.u64(DX_VA + 0x520 + idx * 8, dev)

        w.u32(B10_JQ_WCMD_OBJ + 0x08, data_size)
        w.u64(B10_JQ_BATCH_OBJ + 0x08, WORKER_CMD_OBJ)
        w.write(B10_JQ_BATCH_OBJ + 0x34, struct.pack("<Q", B10_JQ_WCMD_OBJ))
        for dst in (WORKER_CMD_OBJ, B10_JQ_BATCH_OBJ + 0x40):
            w.u64(dst + 0x00, B10_BACKEND_LARGE_OBJ)
            w.u64(dst + 0x08, WORKER_DATA_OBJ)
            w.u64(dst + 0x10, B9_VIEWINFO_OBJ)
            w.u8(dst + 0x18, cmd_type)
    return setup


def b10_cull_box_setup(culled=False):
    def setup(w):
        w.write(B10_VEC_OBJ + 0x00, struct.pack("<3f", -10.0, -10.0, -10.0))
        w.write(B10_VEC_OBJ + 0x10, struct.pack("<3f", 10.0, 10.0, 10.0))
        w.u32(B10_CLIP_OBJ + 0x140, 2)
        w.write(B10_CLIP_OBJ + 0x00, struct.pack("<4fI", 1.0, 0.0, 0.0, 20.0, 0))
        w.write(B10_CLIP_OBJ + 0x14, struct.pack("<4fI", 0.0, 1.0, 0.0, -25.0 if culled else 25.0, 0))
    return setup


def b10_shadow_prepass_setup(clear_screen=1, part_idx=0, full_prepass=False):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11DeviceContext")
        rtv = model.new("ID3D11View")
        dsv = model.new("ID3D11View")
        w.u64(B9_CTX_OBJ, B9_SRC_OBJ)
        w.u64(B9_CTX_OBJ + 8, B9_STATE_OBJ)
        w.u64(B9_STATE_OBJ + 0xD0, dev)
        w.u8(B9_STATE_OBJ + 0x5404, 15)
        w.write(DX_VA + 0x3C7C0, struct.pack("<HH", 1024, 512))

        write_dvar(w, SCALE_DVAR_VA, DVAR_SCALE, True, 2, struct.unpack("<I", struct.pack("<f", 2.0))[0])
        write_dvar(w, BIAS_DVAR_VA, DVAR_BIAS, True, 6, 4)
        write_dvar(w, 0x1427E6F78, B10_DVAR_FULL_PP, True, 1, 1 if full_prepass else 0)

        for rtid in (4, 5, 15, 16):
            rt_va = TARGETS_VA + rtid * 32
            w.u64(rt_va + 0x08, rtv)
            w.u64(rt_va + 0x10, dsv)
            w.write(rt_va + 0x18, struct.pack("<HH", 1024, 1024))

        w.u64(B9_VIEWINFO_OBJ + 0x7A0, DRAWLIST_ARR_OBJ)
        w.u64(B9_VIEWINFO_OBJ + 0x7A8, B9_INPUT_OBJ)
        w.u8(B9_VIEWINFO_OBJ + 0x7B4, 4)
        w.write(B9_VIEWINFO_OBJ + 0x150, struct.pack("<4i", 0, 0, 1280, 720))
        w.u64(B9_INPUT_OBJ + 0xF20, B10_BACKEND_LARGE_OBJ)

        for i in range(30):
            base = DRAWLIST_ARR_OBJ + i * 0x38
            w.u64(base + 0x00, B10_DRAWSURF_POOL_OBJ)
            w.u32(base + 0x08, 3 if (i % 2 == 0) else 0)
            w.u8(base + 0x0C, 5)
            w.u32(base + 0x28, 2)

        spot_va = B10_BACKEND_LARGE_OBJ + 0x4D6510
        w.u8(spot_va + 0x1B0, 16)
        w.write(spot_va + 0x1B4, struct.pack("<4i", 0, 0, 512, 512))
        w.u32(spot_va + 0x1E0, clear_screen)

        sun_va = B10_BACKEND_LARGE_OBJ + 0x4D6140 + part_idx * 0x1E0
        w.write(sun_va + 0x68, struct.pack("<f", 0.5))
        w.u32(sun_va + 0x150, part_idx)
        w.write(sun_va + 0x154, struct.pack("<4i", 16, 32, 512, 512))

        w.u64(B10_CB_USERDATA_OBJ + 0x00, spot_va if clear_screen >= 0 else sun_va)
        w.u64(B10_CB_USERDATA_OBJ + 0x08, DRAWLIST_ARR_OBJ)
    return setup


B10_SHADOW_CONST_CTL = OBJECTS + 0xD300  # test control: the consts[16] the faked R_InitCmdBufSourceState leaves
GFX_CMD_BUF_SOURCE_STATE_SIZE = 0x1B70


def _b10_init_source_fake(mu):
    """R_InitCmdBufSourceState(source, input, flags): a cleared source whose consts[16] (+0x900) holds the preset."""
    source = mu.reg_read(X.UC_X86_REG_RCX)
    mu.mem_write(source, bytes(GFX_CMD_BUF_SOURCE_STATE_SIZE))
    mu.mem_write(source + 0x900, bytes(mu.mem_read(B10_SHADOW_CONST_CTL, 16)))


def shadow_offset_setup(scale=("float", 2.0), bias=("int", 4), preset=(0.0, 0.0, 0.0, 0.0), **kw):
    """b10_shadow_prepass_setup, then sm_polygonOffsetScale (142161668) and sm_polygonOffsetBias (1427E6E90) as
    (type, value), "string" values parsed by atof/atoi, or None for no dvar; preset is the incoming consts[16]."""
    types = {"bool": 1, "float": 2, "int": 6, "enum": 7, "string": 8}
    base = b10_shadow_prepass_setup(**kw)
    def setup(w):
        base(w)
        for va, obj, spec in ((SCALE_DVAR_VA, DVAR_SCALE, scale), (BIAS_DVAR_VA, DVAR_BIAS, bias)):
            if spec is None:
                write_dvar(w, va, obj, False)
                continue
            kind, v = spec
            if kind == "string":
                w.write(obj + 0x40, str(v).encode() + b"\0")
                write_dvar(w, va, obj, True, 8, obj + 0x40)
            elif kind == "float":
                write_dvar(w, va, obj, True, 2, v)
            else:
                write_dvar(w, va, obj, True, types[kind], int(v))
        w.write(B10_SHADOW_CONST_CTL, struct.pack("<4f", *preset))
    return setup


SHADOW_OFFSET_INPUTS = ({}, {"scale": None}, {"scale": ("int", 3)}, {"scale": ("string", "1.5")},
                        {"bias": None}, {"bias": ("enum", 2)}, {"bias": ("bool", 1)}, {"bias": ("float", 2.5)},
                        {"bias": ("string", "7")},
                        {"scale": ("float", 0.0), "bias": ("int", 0)},
                        {"scale": ("float", 0.0), "bias": ("int", 0), "preset": (0.0, 1.0, 0.0, 0.0)},
                        {"scale": ("float", 0.0), "bias": ("int", 0), "preset": (0.0, 0.0, 1.0, 0.0)},
                        {"scale": ("float", 0.0), "bias": ("int", 0), "preset": (0.0, 0.0, 0.0, 1.0)})


def b10_sky_setup(stereo=False, dot=0.9, frame_time=50):
    def setup(w):
        w.u8(DX_VA + 0x51, 1 if stereo else 0)
        w.u64(0x1428383F8, B10_WORLD_OBJ)
        w.u64(GLOBAL_SOURCE_VA + 0x1AE0, VIEW_PARMS_OBJ)
        for r in range(4):
            for c in range(4):
                w.write(VIEW_PARMS_OBJ + 0x80 + (r * 4 + c) * 4, struct.pack("<f", 1.0 if r == c else 0.1 * (r + c + 1)))
        w.write(VIEW_PARMS_OBJ + 0x110, struct.pack("<3f", 0.6, 0.8, 0.0))

        sun_va = B10_WORLD_OBJ + 0x350
        w.u64(sun_va + 0x10, MTL0_OBJ)
        w.write(sun_va + 0x1C, struct.pack("<5fii", 10.0, 0.5, 40.0, 0.95, 0.8, 200, 400))
        w.write(sun_va + 0x38, struct.pack("<3fii", 0.4, 0.9, 0.75, 100, 200))
        w.write(sun_va + 0x4C, struct.pack("<3fii", 0.3, 0.85, 0.6, 150, 300))
        w.write(sun_va + 0x60, struct.pack("<3f", 0.6, 0.8, 0.0))

        w.write(TESS_VA + 0x2205A8, struct.pack("<ii", 0, 0))
        w.write(B10_TINT_OBJ, struct.pack("<3f", 0.0, 0.0, 0.0))
        w.write(B10_SUNFLARE_DYN_OBJ, struct.pack("<4fi2fH2x", 0.2, 1.0, 0.1, 0.1, 0, 0.8, dot, 0xFFFF))
    return setup


def b10_filter_setup(gpu_cnt=2, pass_cnt=2):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11DeviceContext")
        rtv = model.new("ID3D11View")
        w.u64(GLOBAL_STATE_VA + 0xD0, dev)
        w.u64(0x14091DEF0, GLOBAL_SOURCE_VA)
        w.u64(0x14091DEF8, GLOBAL_STATE_VA)
        w.u32(DX_VA + 0x3C7AC, gpu_cnt)
        w.u32(0x14282E5C4, 720)
        w.write(0x14282E5EC, struct.pack("<f", 1.0))
        w.write(TESS_VA + 0x2205A8, struct.pack("<ii", 6, 4))

        for i in range(8):
            w.u64(0x1428384C0 + i * 8, MTL0_OBJ + i * 0x10)
        for rtid in (4, 9, 10, 13):
            rt_va = TARGETS_VA + rtid * 32
            w.u64(rt_va + 0x00, IMG_PROGS_VA + rtid * 0x68)
            w.u64(rt_va + 0x08, rtv)
            w.write(rt_va + 0x18, struct.pack("<HHB", 320, 180, 0))

        w.u32(B10_FILTER_OBJ + 0x00, pass_cnt)
        for p in range(pass_cnt):
            p_va = B10_FILTER_OBJ + 0x08 + p * 0xA0
            w.u64(p_va + 0x00, MTL0_OBJ)
            w.write(p_va + 0x08, struct.pack("<ffiii", 1.0, 1.0, 320, 180, 4))
            for k in range(8):
                w.write(p_va + 0x1C + k * 16, struct.pack("<4f", 0.01 * k, -0.01 * k, 0.0, 0.125))
        w.u64(B10_FILTER_OBJ + 0x1408, IMAGE_OBJ)
        w.u8(B10_FILTER_OBJ + 0x1410, 13)
    return setup


CASES.extend([
    {"name": "?R_DrawPostBlur@@YAXPEBUGfxViewInfo@@E@Z", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"?R_DrawPostBlur@@YAXPEBUGfxViewInfo@@PEAUGfxCmdBuf@@E@Z": lambda mu: None, "R_InitCmdBufState": lambda mu: None, "R_SetRenderTarget": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, 4], "setup": b10_cmdbuf_setup(sc)} for sc in (0, 3)]},
    {"name": "R_DrawSuperflare", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"?R_DrawEmissiveFX@@YAXPEBUGfxViewInfo@@PEAUGfxCmdBuf@@HHE@Z": lambda mu: None, "R_InitCmdBufState": lambda mu: None, "R_SetRenderTarget": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, 4, 1], "setup": b10_cmdbuf_setup(sc, 1, sfm, sfd)}
                for sc, sfm, sfd in ((0, 1, True), (3, 0, True), (3, 1, False), (3, 1, True))]},
    {"name": "RB_SonarRenderToTexture", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_InitCmdBufState": lambda mu: None,
               "R_SetRenderTarget": lambda mu: None, "Sys_AssistAndWaitWorkerCmdInternal": lambda mu: None,
               "R_DrawSonar": lambda mu: None, "RB_GaussianFilter": lambda mu: None, "R_ShutdownCmdBufState": lambda mu: None},
     "inputs": [{"args": [B10_BACKEND_LARGE_OBJ, B9_VIEWINFO_OBJ], "setup": b10_cmdbuf_setup(sc, cv, 1, True, siu, sb)}
                for sc, cv, siu, sb in ((0, 0, False, 0.0), (2, 1, True, 2.0), (2, 0, True, 0.0))]},
    {"name": "RB_DrawLitCommandBuffer", "ret": "int", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"?va@@YAPEADPEBDZZ": lambda mu: STR_POOL_OBJ,
               "Sys_AssistAndWaitWorkerCmdInternal": lambda mu: None, "R_DrawLit": lambda mu: None},
     "inputs": [{"args": [B10_BACKEND_LARGE_OBJ, B9_VIEWINFO_OBJ, 2, 1, 0x1407671F0, 2, STR_POOL_OBJ, 2, 0],
                 "setup": b10_cmdbuf_setup(sc, cv)} for sc, cv in ((0, 0), (4, 1), (4, 0))]},
    {"name": "RB_DrawMiscCommandBuffer", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"?va@@YAPEADPEBDZZ": lambda mu: STR_POOL_OBJ,
               "Sys_AssistAndWaitWorkerCmdInternal": lambda mu: None, "R_DrawSonar": lambda mu: None},
     "inputs": [{"args": [B10_BACKEND_LARGE_OBJ, B9_VIEWINFO_OBJ, 6, 0x140767610, STR_POOL_OBJ, 6, 0],
                 "setup": b10_cmdbuf_setup(sc, cv)} for sc, cv in ((0, 0), (4, 1), (4, 0))]},
    {"name": "RB_DrawWaypoints", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_InitCmdBufState": lambda mu: None,
               "R_SetRenderTarget": lambda mu: None, "R_BeginView": lambda mu: None,
               "RB_DrawWaypoints_Client": lambda mu: None, "R_ShutdownCmdBufState": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, 4], "setup": b10_cmdbuf_setup(2, 0, 1, True, False, 0.0, pb, ec, wpc)}
                for pb, ec, wpc in ((False, True, 2), (False, False, 0), (True, False, 2), (False, False, 2))]},
    {"name": "R_SetFogFromServer", "ret": "void", "builds": STORE,
     "inputs": [{"args": [0, ("f", 10.0), ("f", 0.2), ("f", 0.4), ("f", 0.6), ("f", 0.05), ("f", 0.1), ("f", 50.0),
                          ("f", 1.0), ("f", 0.8), ("f", 0.7), ("f", 0.5), ("f", 0.0), ("f", 1.0), ("f", 0.0),
                          ("f", 15.0), ("f", 45.0), ("f", 0.9)],
                 "setup": b10_fog_setup()}]},
    {"name": "R_SwitchFog", "ret": "void", "builds": STORE,
     "inputs": [{"args": [0, 1, 1000, tt], "setup": b10_fog_setup(cd)}
                for cd, tt in ((0.5, 250), (0.5, 0), (0.0, 250))]},
    {"name": "R_GetBaseLodDist", "ret": "float", "builds": STORE,
     "inputs": [{"args": [B10_VEC_OBJ], "setup": b10_lod_setup(vb)} for vb in (0, 1, 5)]},
    {"name": "R_StaticModelCameraDistSort", "ret": "void", "builds": STORE,
     "inputs": [{"args": [B10_SORT_IDX_OBJ, B10_SORT_DIST_OBJ, cnt], "setup": b10_smodel_sort_setup()} for cnt in (0, 3, 6)]},
    {"name": "R_GetStaticModelId", "ret": "uint", "builds": STORE,
     "inputs": [{"args": [0, 0], "setup": b10_smodel_world_setup(fl)} for fl in (0x00, 0x80)]},
    {"name": "R_SortAllStaticModelSurfacesCamera", "ret": "void", "builds": STORE,
     "fakes": {"R_SortDrawSurfs": lambda mu: None},
     "inputs": [{"args": [], "setup": b10_drawsurf_setup(so)} for so in (False, True)]},
    {"name": "R_FixupSmodelCullOutDists", "ret": "void", "builds": STORE,
     "fakes": {"XModelGetLodOutDist": lambda mu: mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", 500.0))[0])},
     "inputs": [{"args": [], "setup": b10_smodel_world_setup(0, sc)} for sc in (0.5, 2.0)]},
    {"name": "Image_Register_FastFile", "ret": "uint64", "builds": STORE,
     "fakes": {"DB_FindXAssetHeader": lambda mu: IMAGE_OBJ},
     "inputs": [{"args": [STR_POOL_OBJ, 0], "setup": b10_drawsurf_setup()}]},
    {"name": "Image_Register", "ret": "uint64", "builds": STORE,
     "fakes": {"Image_Register_FastFile": lambda mu: IMAGE_OBJ},
     "inputs": [{"args": [STR_POOL_OBJ, 0], "setup": b10_drawsurf_setup()}]},
    {"name": "R_QRCode_SetupBackendData", "ret": "void", "builds": STORE,
     "inputs": [{"args": [B10_QRCODE_OBJ], "setup": b10_qrcode_setup()}]},
    {"name": "R_ResampleImageDown1D", "ret": "void", "builds": STORE,
     "inputs": [{"args": [8, 4, 1, 3, B10_IMG_SRC_OBJ, B10_IMG_DST_OBJ], "setup": b10_resample_setup()}]},
    {"name": "R_UpsampleImage1D", "ret": "void", "builds": STORE,
     "inputs": [{"args": [4, 8, 1, 3, B10_IMG_SRC_OBJ, B10_IMG_DST_OBJ], "setup": b10_resample_setup()}]},
    {"name": "R_ResampleImage", "ret": "void", "builds": STORE,
     "inputs": [{"args": [ow, oh, nw, nh, 3, B10_IMG_SRC_OBJ], "setup": b10_resample_setup()}
                for ow, oh, nw, nh in ((4, 4, 2, 2), (2, 2, 4, 4))]},
    {"name": "R_AddCodeMeshDrawSurf", "ret": "void", "builds": STORE,
     "inputs": [{"args": [MTL0_OBJ, B10_INDICES_OBJ, 12, 4, 2, STR_POOL_OBJ, 24, dh],
                 "setup": b10_drawsurf_setup(True, 1, ht, gf, sk, ov)}
                for dh, ht, gf, sk, ov in ((False, False, 0, 24, False), (False, True, 0, 24, False), (True, True, 0, 48, False), (False, True, 0, 24, True))]},
    {"name": "R_AddCodeMeshDrawSurf_UseIndices", "ret": "void", "builds": STORE,
     "inputs": [{"args": [MTL0_OBJ, B10_INDICES_OBJ, 12, 0, 0, STR_POOL_OBJ, 24, dh, sf],
                 "setup": b10_drawsurf_setup(True, 1, True, 0, 24, ov)}
                for dh, sf, ov in ((False, False, False), (True, False, False), (False, True, False), (False, False, True))]},
    {"name": "R_AddGlassDrawSurf", "ret": "uint64", "builds": STORE,
     "inputs": [{"args": [MTL0_OBJ, B10_INDICES_OBJ, 9, B10_RET_DS_OBJ],
                 "setup": b10_drawsurf_setup(True, 1, True, 0, 24, ov)} for ov in (False, True)]},
    {"name": "R_AddParticleCloudDrawSurf", "ret": "bool", "builds": STORE,
     "inputs": [{"args": [3, MTL0_OBJ], "setup": b10_drawsurf_setup(True, 1, ht, 0, sk, ov)}
                for ht, sk, ov in ((False, 24, False), (True, 24, False), (True, 48, False), (True, 24, True))]},
    {"name": "R_SortDrawSurfs", "ret": "void", "builds": STORE,
     "inputs": [{"args": [B10_DRAWSURF_POOL_OBJ, cnt], "setup": b10_drawsurf_setup()} for cnt in (1, 5, 12)]},
    {"name": "r_draw_depthCallback", "ret": "int", "builds": STORE,
     "fakes": {"R_DrawSunShadowMap": lambda mu: None, "R_DrawSpotShadowMap": lambda mu: None,
               "R_DepthPrepass": lambda mu: None, "jqFreeBatchData": lambda mu: None},
     "inputs": [{"args": [B10_JQ_BATCH_OBJ], "setup": b10_depth_cb_setup(ct, ds)}
                for ct, ds in ((26, 0x20), (28, 0x20), (32, 0x100))]},
    {"name": "R_CullBoxLeaf", "ret": "int", "builds": STORE,
     "inputs": [{"args": [B10_VEC_OBJ, B10_VEC_OBJ + 0x10, B10_CLIP_OBJ], "setup": b10_cull_box_setup(c)}
                for c in (False, True)]},
    {"name": "R_DrawSpotShadowMapCallback", "ret": "void", "builds": STORE,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_DrawSurfsDepthOnly": lambda mu: None},
     "inputs": [{"args": [B10_CB_USERDATA_OBJ, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": b10_shadow_prepass_setup(cs)}
                for cs in (0, 1)]},
    {"name": "R_DrawSpotShadowMap", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "fakes": {"R_InitCmdBufSourceState": _b10_init_source_fake, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, 0, B9_CMDBUF_OBJ], "setup": shadow_offset_setup(**kw)}
                for kw in SHADOW_OFFSET_INPUTS]},
    {"name": "SunFlareDynamic_ctor", "ret": "uint64", "builds": STORE,
     "inputs": [{"args": [B10_SUNFLARE_DYN_OBJ], "setup": b10_sky_setup()}]},
    {"name": "RB_SunBillboard", "ret": "void", "builds": STORE,
     "inputs": [{"args": [("f", 0.05), ("f", 0.08), 0xFFAABBCC], "setup": b10_sky_setup()}]},
    {"name": "RB_DrawSunFlare", "ret": "void", "builds": STORE,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_SetIdentity": lambda mu: None, "RB_SunBillboard": lambda mu: None},
     "inputs": [{"args": [B10_TINT_OBJ, B10_SUNFLARE_DYN_OBJ, ft], "setup": b10_sky_setup(st, dt, ft)}
                for st, dt, ft in ((True, 0.9, 50), (False, 0.2, 50), (False, 0.8, 50), (False, 0.99, 0))]},
    {"name": "RB_CalcSunBlind", "ret": "void", "builds": STORE,
     "inputs": [{"args": [B10_SUNFLARE_DYN_OBJ, ft, B10_BLIND_OUT_OBJ, B10_GLARE_OUT_OBJ], "setup": b10_sky_setup(False, 0.9, ft)}
                for ft in (0, 50)]},
    {"name": "R_DepthPrepassCallback", "ret": "void", "builds": STORE,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_DrawSurfsDepthOnly": lambda mu: None},
     "inputs": [{"args": [0, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": b10_shadow_prepass_setup(1, 0, fp)}
                for fp in (False, True)]},
    {"name": "R_DepthPrepass", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, B9_CMDBUF_OBJ], "setup": b10_shadow_prepass_setup()}]},
    {"name": "RB_GaussianFilterPoints1D", "ret": "int", "builds": STORE,
     "imports": {"api-ms-win-crt-math-l1-1-0.dll!expf": (
         lambda m, mu: mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", 0.5))[0]), 0)},
     "inputs": [{"args": [("f", 2.0), sr, 320, tl, B10_TAP_OFF_OBJ, B10_TAP_W_OBJ], "setup": b10_filter_setup()}
                for sr, tl in ((320, 0), (320, 2), (640, 4))]},
    {"name": "RB_GenerateGaussianFilter2D", "ret": "void", "builds": STORE,
     "imports": {"api-ms-win-crt-math-l1-1-0.dll!expf": (
         lambda m, mu: mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", 0.5))[0]), 0)},
     "inputs": [{"args": [("f", 1.5), 640, 360, 320, 180, B10_FILTER_PASS_OBJ], "setup": b10_filter_setup()}]},
    {"name": "RB_FilterImage", "ret": "void", "builds": STORE,
     "fakes": {"RB_EndTessSurface": lambda mu: None, "R_SetRenderTarget": lambda mu: None,
               "R_Set2D": lambda mu: None, "RB_DrawStretchPic": lambda mu: None},
     "inputs": [{"args": [B10_FILTER_OBJ], "setup": b10_filter_setup(gc, 2)} for gc in (1, 2)]},
    {"name": "RB_GaussianFilterImage", "ret": "void", "builds": STORE,
     "fakes": {"RB_GenerateGaussianFilterChain": lambda mu: 1, "RB_FilterImage": lambda mu: None},
     "inputs": [{"args": [("f", 2.5), 4, 13], "setup": b10_filter_setup()}]},
    {"name": "R_DrawSunShadowMapCallback", "ret": "void", "builds": STORE,
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_DrawSurfsDepthOnly": lambda mu: None},
     "inputs": [{"args": [B10_CB_USERDATA_OBJ, B9_CTX_OBJ, B9_VIEWINFO_OBJ], "setup": b10_shadow_prepass_setup(-1, pi)}
                for pi in (0, 1)]},
    {"name": "R_DrawSunShadowMap", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "fakes": {"R_InitCmdBufSourceState": _b10_init_source_fake, "R_DrawCall": lambda mu: None},
     "inputs": [{"args": [B9_VIEWINFO_OBJ, pi, B9_CMDBUF_OBJ], "setup": shadow_offset_setup(clear_screen=-1, part_idx=pi, **kw)}
                for pi in (0, 1) for kw in (SHADOW_OFFSET_INPUTS if pi == 0 else ({},))]},
])


# --- Batch 11: 42 gfx_d3d hardware-boundary functions (init, display/DXGI, UI3D, corona queries, render targets, Bink, DirectDraw) ---
import math

PIPE_SIGS.update({
    ("ID3D11Device", 0 * 8): "pp",
    ("ID3D11Device", 5 * 8): "ppp",
    ("ID3D11Device", 7 * 8): "ppp",
    ("ID3D11Device", 9 * 8): "ppp",
    ("ID3D11Device", 10 * 8): "ppp",
    ("ID3D11Device", 24 * 8): "pp",
    ("ID3D11DeviceContext", 27 * 8): "p",
    ("ID3D11DeviceContext", 28 * 8): "p",
    ("ID3D11DeviceContext", 29 * 8): "ppii",
    ("ID3D11DeviceContext", 46 * 8): "piiiipip",
    ("ID3D11DeviceContext", 54 * 8): "p",
    ("ID3D11View", 1 * 8): "",
    ("ID3D11View", 2 * 8): "",
    ("ID3D11Query", 2 * 8): "",
    ("IDXGIFactory", 2 * 8): "",
    ("IDXGIFactory", 6 * 8): "pp",
    ("IDXGIAdapter", 2 * 8): "",
    ("IDXGIAdapter", 7 * 8): "ip",
    ("IDXGIOutput", 2 * 8): "",
    ("IDXGIOutput", 7 * 8): "p",
    ("IDXGIOutput", 13 * 8): "p",
    ("IDXGIOutput", 14 * 8): "p",
    ("IDXGISwapChain", 9 * 8): "ipp",
    ("IDXGISwapChain", 10 * 8): "ip",
    ("IDXGISwapChain", 15 * 8): "p",
    ("ID3D11Resource", 7 * 8): "p",
    ("ID3D11Resource", 10 * 8): "p",
    ("IUnknown", 2 * 8): "",
    ("IUnknown", 20 * 8): "pi",
    ("IUnknown", 23 * 8): "ppp",
})
PIPE_DUMPS.update({
    ("ID3D11Device", 5 * 8): {0: 44},
    ("ID3D11Device", 24 * 8): {0: 8},
    ("IUnknown", 23 * 8): {0: 16},
})

B11_BASE = BUF_BASE + 0x30000
B11_DVAR_A = B11_BASE + 0x000
B11_DVAR_B = B11_BASE + 0x080
B11_DVAR_C = B11_BASE + 0x100
B11_DVAR_D = B11_BASE + 0x180
B11_WND_PARMS_OBJ = B11_BASE + 0x200
B11_MON_OUT_OBJ = B11_BASE + 0x280
B11_RES_STR0_OBJ = B11_BASE + 0x300
B11_RES_STR1_OBJ = B11_BASE + 0x340
B11_ENUM_ARR_OBJ = B11_BASE + 0x380
B11_UI3D_RB_OBJ = B11_BASE + 0x400
B11_CORONA_OBJ = B11_BASE + 0x500
B11_GENMIP_CMD_OBJ = B11_BASE + 0x600
B11_EXEC_STATE_OBJ = B11_BASE + 0x680
B11_BB_BUF_OBJ = B11_BASE + 0x700
B11_MAP_BUF_OBJ = B11_BASE + 0x900
B11_SCREENSHOT_BUF_OBJ = B11_BASE + 0xB00
B11_SKIN_ALLOC_OBJ = B11_BASE + 0xD00
B11_TEMP_INIT_OBJ = B11_BASE + 0xE00
B11_PATCH_LIST_OBJ = B11_BASE + 0xF00
B11_ML_BUF_OBJ = B11_BASE + 0x1000
B11_QUAD_INDICES_OBJ = B11_BASE + 0x1500
B11_QUAD_VERTS_OBJ = B11_BASE + 0x1580
B11_BINK_OUT_TEX_OBJ = B11_BASE + 0x1700
B11_BINK_OUT_PTR_OBJ = B11_BASE + 0x1720
B11_BINK_OUT_PITCH_OBJ = B11_BASE + 0x1740
B11_BINK_OUT_SIZE_OBJ = B11_BASE + 0x1760
B11_GUID_OBJ = B11_BASE + 0x1780

B11_STATE = {}


def _b11_strcmp_import(m, mu):
    s1 = m.read_cstr(mu.reg_read(X.UC_X86_REG_RCX))
    s2 = m.read_cstr(mu.reg_read(X.UC_X86_REG_RDX))
    return 0 if s1 == s2 else (-1 if s1 < s2 else 1)


def _b11_powf_import(m, mu):
    x = struct.unpack("<f", struct.pack("<I", mu.reg_read(X.UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
    y = struct.unpack("<f", struct.pack("<I", mu.reg_read(X.UC_X86_REG_XMM1) & 0xFFFFFFFF))[0]
    res = math.pow(max(0.0, x), y)
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", res))[0])


def _b11_get_monitor_info(m, mu):
    lpmi = mu.reg_read(X.UC_X86_REG_RDX)
    m.program_write(lpmi + 4, struct.pack("<4i4iI", 10, 20, 1930, 1100, 10, 20, 1930, 1060, 1))
    return 1


def _crt_vsscanf(m, mu):
    """__stdio_common_vsscanf(options, buffer, count, format, locale, arglist) for numeric conversions: %f %g %e
    (float), %lf (double), %d %i %u (int), with whitespace and literal characters matched as the CRT does. Returns
    the number of fields assigned, or -1 if the input ends before the first conversion."""
    import re as _re
    text = m.read_cstr(mu.reg_read(X.UC_X86_REG_RDX)).decode("latin-1")
    fmt = m.read_cstr(mu.reg_read(X.UC_X86_REG_R9)).decode("latin-1")
    sp = mu.reg_read(X.UC_X86_REG_RSP)
    arglist = struct.unpack("<Q", bytes(mu.mem_read(sp + 0x30, 8)))[0]
    pos, assigned, slot = 0, 0, 0
    number = {"f": r"[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?", "d": r"[+-]?\d+", "u": r"[+-]?\d+"}
    i = 0
    while i < len(fmt):
        c = fmt[i]
        if c.isspace():
            while pos < len(text) and text[pos].isspace():
                pos += 1
            i += 1
            continue
        if c != "%":
            if pos >= len(text) or text[pos] != c:
                break
            pos += 1; i += 1
            continue
        i += 1
        wide = fmt[i] == "l"
        i += wide
        conv = fmt[i]; i += 1
        while pos < len(text) and text[pos].isspace():
            pos += 1
        if pos >= len(text):
            return 0xFFFFFFFF if assigned == 0 else assigned
        kind = "f" if conv in "fge" else "d" if conv in "di" else "u"
        hit = _re.match(number[kind], text[pos:])
        if not hit:
            break
        pos += hit.end()
        dest = struct.unpack("<Q", bytes(mu.mem_read(arglist + 8 * slot, 8)))[0]; slot += 1
        value = hit.group(0)
        data = (struct.pack("<d" if wide else "<f", float(value)) if kind == "f"
                else struct.pack("<I", int(value) & 0xFFFFFFFF))
        mu.mem_write(dest, data)
        assigned += 1
    return assigned


def _b11_snprintf_fake(mu):
    dest = mu.reg_read(X.UC_X86_REG_RCX)
    w_val = mu.reg_read(X.UC_X86_REG_R9) & 0xFFFFFFFF
    sp = mu.reg_read(X.UC_X86_REG_RSP)
    h_val = struct.unpack("<I", bytes(mu.mem_read(sp + 0x28, 4)))[0]
    s = f"{w_val}x{h_val}\x00".encode()
    mu.mem_write(dest, s)
    return len(s) - 1


def _b11_ddraw_create_import(m, mu):
    if B11_STATE.get("dd_hr", 0) < 0:
        return B11_STATE["dd_hr"] & 0xFFFFFFFF
    lplp_dd = mu.reg_read(X.UC_X86_REG_RDX)
    m.program_write(lplp_dd, struct.pack("<Q", B11_STATE["dd_obj"]))
    return 0


def _returns(fn):
    """An import model that returns its result: the harness ignores what a model returns (run.py wraps it as
    f(m, mu)), so the value has to go in RAX the way the real import's would."""
    def model(m, mu):
        value = fn(m, mu)
        if value is not None:
            mu.reg_write(X.UC_X86_REG_RAX, value & 0xFFFFFFFFFFFFFFFF)
    return model


def _returning(imports):
    return {name: (_returns(fn), nargs) for name, (fn, nargs) in imports.items()}


B11_STRCMP_IMPORTS = {"api-ms-win-crt-string-l1-1-0.dll!strcmp": (_b11_strcmp_import, 2)}
B11_GAMMA_IMPORTS = {"api-ms-win-crt-math-l1-1-0.dll!powf": (_b11_powf_import, 0)}
B11_VFREE_IMPORTS = {"kernel32.dll!VirtualFree": (lambda m, mu: 1, 3)}
B11_SLEEP_IMPORTS = dict(CRIT_IMPORTS, **{"kernel32.dll!Sleep": (lambda m, mu: 0, 1)})
def _b11_time_get_time(m, mu):
    """timeGetTime: a clock that moves 7 ms per call, from the value the case's setup puts in B11_STATE."""
    B11_STATE["time"] = B11_STATE.get("time", 1000) + 7
    return B11_STATE["time"]


def _b11_atoi(m, mu):
    text = m.read_cstr(mu.reg_read(X.UC_X86_REG_RCX))
    text = (text.decode("latin-1") if isinstance(text, bytes) else text).lstrip()
    digits = len(text) - len(text.lstrip("+-"))
    digits += len(text[digits:]) - len(text[digits:].lstrip("0123456789"))
    try:
        return int(text[:digits]) & 0xFFFFFFFF
    except ValueError:
        return 0


B11_RTFRAME_IMPORTS = dict(CRIT_IMPORTS, **{"kernel32.dll!SetEvent": (lambda m, mu: 1, 1),
                                            "winmm.dll!timeGetTime": (_b11_time_get_time, 0),
                                            "api-ms-win-crt-convert-l1-1-0.dll!atoi": (_b11_atoi, 1)})
B11_MON_IMPORTS = {
    "user32.dll!GetSystemMetrics": (lambda m, mu: 1920 if mu.reg_read(X.UC_X86_REG_RCX) == 0 else 1080, 1),
    "user32.dll!GetMonitorInfoA": (_b11_get_monitor_info, 2),
}
B11_SCREENSHOT_IMPORTS = {
    "api-ms-win-crt-heap-l1-1-0.dll!malloc": (lambda m, mu: B11_SCREENSHOT_BUF_OBJ, 1),
    "api-ms-win-crt-heap-l1-1-0.dll!free": (lambda m, mu: 0, 1),
}
B11_BINK_IMPORTS = dict(CRIT_IMPORTS, **{
    "binkw64.dll!BinkGetRects": (lambda m, mu: B11_STATE.get("bink_rects", 1), 2),
})
B11_DDRAW_IMPORTS = {
    "ddraw.dll!DirectDrawCreateEx": (_b11_ddraw_create_import, 4),
    "user32.dll!GetDesktopWindow": (lambda m, mu: 0x1111, 0),
    "user32.dll!CreateWindowExA": (lambda m, mu: B11_STATE.get("hwnd", 0x2222), 12),
    "user32.dll!DestroyWindow": (lambda m, mu: 1, 1),
    "kernel32.dll!GetModuleHandleA": (lambda m, mu: 0x140000000, 1),  # NULL: the exe's own base
}

B11_STRCMP_IMPORTS = _returning(B11_STRCMP_IMPORTS)
B11_GAMMA_IMPORTS = _returning(B11_GAMMA_IMPORTS)
B11_VFREE_IMPORTS = _returning(B11_VFREE_IMPORTS)
B11_SLEEP_IMPORTS = _returning(B11_SLEEP_IMPORTS)
B11_RTFRAME_IMPORTS = _returning(B11_RTFRAME_IMPORTS)
B11_MON_IMPORTS = _returning(B11_MON_IMPORTS)
B11_SCREENSHOT_IMPORTS = _returning(B11_SCREENSHOT_IMPORTS)
B11_BINK_IMPORTS = _returning(B11_BINK_IMPORTS)
B11_DDRAW_IMPORTS = _returning(B11_DDRAW_IMPORTS)


def b11_scene_target_setup(extra_cam=False, color_type=4):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11DeviceContext")
        rtv = model.new("ID3D11View")
        dsv = model.new("ID3D11View")
        w.u64(GLOBAL_STATE_VA + 0xD0, dev)
        w.u8(GLOBAL_STATE_VA + 0x5404, 3)
        w.u64(0x14091DEF0, GLOBAL_SOURCE_VA)
        w.u64(0x14091DEF8, GLOBAL_STATE_VA)
        w.u64(0x14283E658, B10_BACKEND_LARGE_OBJ)
        rt_va = TARGETS_VA + 3 * 32
        w.u64(rt_va + 0x08, rtv)
        w.u64(rt_va + 0x10, dsv)
        w.write(rt_va + 0x18, struct.pack("<HH", 1280, 720))
        w.u8(B9_VIEWINFO_OBJ + 0x7AE, 3)
        w.u8(B9_VIEWINFO_OBJ + 0x980, 1 if extra_cam else 0)
        write_dvar(w, 0x1427E6FE0, B11_DVAR_A, True, color_type, 0xFF4080C0 if color_type == 4 else STR_POOL_OBJ)
        write_dvar(w, 0x1427E71E8, B11_DVAR_B, True, color_type, 0xFF204060 if color_type == 4 else STR_POOL_OBJ)
    return setup


# GfxBackEndData (Store): viewInfoCount +0x4BEA54, viewInfo (pointer) +0x4BEA58. GfxViewInfo (0xC70 bytes):
# viewParms +0x0, displayViewport +0x160, sceneDef +0x180, input +0x7A8, cmds +0x788, rbUI3D +0x7C4,
# rbQRCode +0x8C0, isExtraCamera +0x980, sonarRenderTargetInUse +0xAF0
GFX_VIEW_INFO_SIZE = 0xC70
B11_COMPOSITE_VIEWS = B10_BACKEND_LARGE_OBJ + 0x4A8D30  # spare room in the backend object for the view array
B11_COMPOSITE_COLOR_STR = B10_BACKEND_LARGE_OBJ + 0x4A8C00


def b11_composite_scene_setup(view_count=1, sub_vp=True, extra=(False, False), sonar=(True, False),
                              cmds=(True, True), images=(17, 19), clear_view=True, color="dvar"):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11DeviceContext")
        rtv = model.new("ID3D11View")
        w.u64(GLOBAL_STATE_VA + 0xD0, dev)
        w.u8(GLOBAL_STATE_VA + 0x5404, 2)
        w.u64(0x14091DEF0, GLOBAL_SOURCE_VA)
        w.u64(0x14091DEF8, GLOBAL_STATE_VA)
        w.u64(0x14283E658, B10_BACKEND_LARGE_OBJ)
        w.u64(0x142C3FD90, MTL0_OBJ)
        if color == "dvar":  # r_viewportBackingColor (1427E7198): a colour dvar (type 9) or a string to parse
            write_dvar(w, 0x1427E7198, B11_DVAR_A, True, 9, 0xFF102030)
        else:
            w.write(B11_COMPOSITE_COLOR_STR, b"0.25 0.5 0.75 1\0")
            write_dvar(w, 0x1427E7198, B11_DVAR_A, True, 8, B11_COMPOSITE_COLOR_STR)
        for rtid in (2, 3, 7, 17, 19):
            rt_va = TARGETS_VA + rtid * 32
            w.u64(rt_va + 0x00, IMG_PROGS_VA + rtid * 0x68 if rtid not in (17, 19) or rtid in images else 0)
            w.u64(rt_va + 0x08, rtv if clear_view else 0)
            w.write(rt_va + 0x18, struct.pack("<HH", 1280 + rtid, 720 + rtid))  # distinct per target
        w.u32(B10_BACKEND_LARGE_OBJ + 0x4BEA54, view_count)
        w.u64(B10_BACKEND_LARGE_OBJ + 0x4BEA58, B11_COMPOSITE_VIEWS)
        for i in range(max(view_count, 1)):
            v = B11_COMPOSITE_VIEWS + i * GFX_VIEW_INFO_SIZE
            w.write(v, b"\x00" * GFX_VIEW_INFO_SIZE)
            vp = sub_vp if isinstance(sub_vp, tuple) else (10, 20, 640, 360) if sub_vp else (0, 0, 1282, 722)
            w.write(v + 0x160, struct.pack("<4i", *vp))
            w.u64(v + 0x7A8, B9_INPUT_OBJ)
            w.u64(v + 0x788, B11_GENMIP_CMD_OBJ if cmds[i % 2] else 0)
            w.u8(v + 0x980, 1 if extra[i % 2] else 0)
            w.u8(v + 0xAF0, 1 if sonar[i % 2] else 0)
    return setup


B11_SETVARIANT_LOG = OBJECTS + 0xD200  # what the Dvar_SetVariant fake saw: dvar, source, value (bool or text)


def _b11_set_variant_fake(mu):
    """Dvar_SetVariant(dvar, &value, source): log the dvar, the source and the value as the dvar's type reads it, so
    the comparison sees what was set rather than where the caller kept its temporary."""
    dvar, value, source = (mu.reg_read(r) for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8))
    dtype = struct.unpack("<i", bytes(mu.mem_read(dvar + 0x18, 4)))[0]
    raw = struct.unpack("<Q", bytes(mu.mem_read(value, 8)))[0]
    text = bytes(mu.mem_read(raw, 16)).split(b"\0")[0] if dtype != 1 and raw else b""
    mu.mem_write(B11_SETVARIANT_LOG, struct.pack("<QIi", dvar, source & 0xFFFFFFFF, dtype)
                 + (bytes([raw & 0xFF]) if dtype == 1 else text.ljust(16, b"\0")))


def b11_warm_shaders_setup(per_frame=("int", 5), carried=0, start=0, count=2, passes=(1, 2), warm="bool"):
    """r_shaderWarmingPerFrame (1427E71B0): ("int"|"bool"|"float"|"string", value) or None; store_materialWarmPerFrame
    (14449ED04) carried in; DX lastMaterialWarmed (1427F220C) = start; store_materialCount (142838204) = count, every
    entry of store_sortedMaterials (14282E600) pointing at MTL0. TECH0 has passes[0] passes, TECH1 passes[1].
    r_warmShaders (1427E7228): "bool", "string", "noname" or None. Pass (0x28 each, from technique +0x10): the
    pixel shader at +0x10, its ID3D11PixelShader at +0x8."""
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        ctx = model.new("ID3D11DeviceContext")
        w.u64(DX_VA + 0x10, ctx)
        w.u32(0x1427F220C, start)
        w.u32(0x14449ED04, carried)
        w.u32(0x142838204, count)
        if per_frame is None:
            write_dvar(w, 0x1427E71B0, B11_DVAR_A, False)
        else:
            kind, v = per_frame
            if kind == "string":
                w.write(B11_DVAR_A + 0x40, str(v).encode() + b"\0")
                write_dvar(w, 0x1427E71B0, B11_DVAR_A, True, 8, B11_DVAR_A + 0x40)
            else:
                write_dvar(w, 0x1427E71B0, B11_DVAR_A, True, {"int": 6, "bool": 1, "float": 2}[kind], v)
        w.write(B11_SETVARIANT_LOG, b"\0" * 0x20)
        if warm is None:
            write_dvar(w, 0x1427E7228, B11_DVAR_B, False)
        else:
            write_dvar(w, 0x1427E7228, B11_DVAR_B, True, 1 if warm != "string" else 8, 1 if warm != "string" else B11_DVAR_B + 0x40)
            w.write(B11_DVAR_B + 0x40, b"1\0")
            w.u64(B11_DVAR_B, 0 if warm == "noname" else B11_DVAR_B + 0x48)
            w.write(B11_DVAR_B + 0x48, b"r_warmShaders\0")
        for ps_obj in (PS0_OBJ, PS1_OBJ):
            w.u64(ps_obj + 0x08, model.new("ID3D11Shader"))
        for tech, n in ((TECH0_OBJ, passes[0]), (TECH1_OBJ, passes[1])):
            w.write(tech, b"\0" * 0x10)
            w.write(tech + 0x0A, struct.pack("<H", n))
            for k in range(n):
                w.u64(tech + 0x10 + 0x28 * k + 0x10, PS0_OBJ if k % 2 == 0 else PS1_OBJ)
        for t in range(36):
            w.u64(TS0_OBJ + 0x10 + t * 8, TECH0_OBJ if t == 0 else TECH1_OBJ if t == 7 else 0)
        w.u64(MTL0_OBJ + 0x60, TS0_OBJ)
        for i in range(64):
            w.u64(0x14282E600 + 8 * i, MTL0_OBJ)
    return setup


def b11_render_buffers_setup(init=True, buffers=True):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        w.u32(RETRY_VA, 0)
        w.write(0x142C63F90, struct.pack("<6I", 1280, 720, 60, 1280, 720, 1))
        if init:
            for i in range(2):
                gm = 0x142FC1580 + i * 0x4C0080 + 0x4C0010
                w.u32(gm + 0x38, 32)
                w.u32(gm + 0x24, 0x10000)
        else:
            meshes = [0x1427E72A0 + 0x40 * i for i in range(2)]                                   # g_codeMesh
            meshes += [0x14324B400 + 0x4D6E00 * i + o for i in range(2) for o in (0x122C10, 0x122C50)]  # mark, glass
            meshes += [0x142C403C0 + 0x50 * i for i in range(4)]                                  # gfxMeshGlob
            for m in meshes:  # GfxMeshData: ib, indices, vb.buffer, vb.verts
                w.u64(m + 0x10, model.new("ID3D11Resource"))
                w.u64(m + 0x18, B11_SKIN_ALLOC_OBJ)
                w.u64(m + 0x28, model.new("ID3D11Resource") if buffers else 0)
                w.u64(m + 0x30, B11_SKIN_ALLOC_OBJ)
    return setup


def b11_store_wnd_setup(aspect_mode=0, fullscreen=1, native_valid=True, mode_type="int", display=(1280, 720),
                        native=(1920, 1080), previous=1.25, wide="bool"):
    """r_aspectRatio (1427E6F90) as mode_type ("int", "enum", "bool", "float", "string") or None; the adapter's
    native size: DX +0x3C valid, +0x40 width, +0x44 height (1427F1DBC); vidConfig.aspectRatioWindow (14282E5E8)
    carried in as previous; com_wideScreen (141F037D8) "bool", "string", "noname" or None."""
    def setup(w):
        if mode_type is None:
            write_dvar(w, 0x1427E6F90, B11_DVAR_A, False)
        elif mode_type == "string":
            w.write(B11_DVAR_A + 0x40, str(aspect_mode).encode() + b"\0")
            write_dvar(w, 0x1427E6F90, B11_DVAR_A, True, 8, B11_DVAR_A + 0x40)
        else:
            write_dvar(w, 0x1427E6F90, B11_DVAR_A, True, {"int": 6, "enum": 7, "bool": 1, "float": 2}[mode_type],
                       aspect_mode)
        write_dvar(w, 0x1427E7100, B11_DVAR_B, True, 2, 1.0)
        w.write(B11_SETVARIANT_LOG, b"\0" * 0x20)
        if wide is None:
            write_dvar(w, 0x141F037D8, B11_DVAR_C, False)
        else:
            write_dvar(w, 0x141F037D8, B11_DVAR_C, True, 8 if wide == "string" else 1, B11_DVAR_C + 0x40 if wide == "string" else 1)
            w.write(B11_DVAR_C + 0x40, b"1\0")
            w.u64(B11_DVAR_C, 0 if wide == "noname" else B11_DVAR_C + 0x48)
            w.write(B11_DVAR_C + 0x48, b"com_wideScreen\0")
        w.u8(DX_VA + 0x3C, 1 if native_valid else 0)
        w.write(DX_VA + 0x40, struct.pack("<ii", *native))
        w.write(0x14282E5E8, struct.pack("<f", previous))
        w.write(B11_WND_PARMS_OBJ, struct.pack("<QiB3x6i", 0x1234, 60, fullscreen, 0, 0, 1920, 1080, *display))
    return setup


def b11_release_dx_setup(windows=1, minimal=False, present=True, views=2, occlusion=(0, 5, 0xFFFF, 39)):
    """Everything R_ReleaseDxResources gives back, set (present) or null. occlusion: the sun flares' query handles."""
    def setup(w):
        model = ComModel({**PIPE_SIGS, ("IDXGISwapChain", 2 * 8): ""}, dumps=PIPE_DUMPS); model.install(w.m)

        def put(va, kind="ID3D11Resource"):
            w.u64(va, model.new(kind) if present else 0)
        w.u32(RETRY_VA, 0)
        w.u32(0x14282E554, windows)                      # dx.windowCount
        for i in range(windows):                         # dx.windows[i]: hwnd, swapChain, view, width, height
            w.u64(0x14282E558 + 0x20 * i, 0x5000 + i)
            w.u64(0x14282E560 + 0x20 * i, model.new("IDXGISwapChain"))
            w.u64(0x14282E568 + 0x20 * i, model.new("ID3D11View"))
        put(0x14282E580)                                 # dx.backBuffer
        w.u64(0x14444EA58, IMAGE_OBJ if present else 0)  # modelLightGlob.image
        for i in range(2):
            put(0x142C3E768 + 24 * i + 8)                # store_dynamicVertexBufferPool[i].buffer
        put(0x142C3E798)                                 # store_particleCloudVertexBuffer, store_particleCloudIndexBuffer
        put(0x142C3E7A0)
        w.u8(0x1427E729C, 1 if minimal else 0)           # g_allocateMinimalResources
        put(0x14282E588, "ID3D11Query")
        for i in range(8):
            put(0x14282E4E8 + 8 * i, "ID3D11Query")
        for i, handle in enumerate(occlusion):           # sunFlareArray[i].occlusionQueryHandle
            w.write(0x143BF901C + 0x20 * i, struct.pack("<H", handle))
        w.u32(0x1427E73A8, views)                        # gfxCfg.maxClientViews
        for i in range(40):                              # s_occlusionQueries[i].query[2], enabled
            w.write(0x142C3EDD0 + 0x38 * i, b"\1" * 0x38)
            for j in range(2):
                put(0x142C3EDD0 + 0x38 * i + 0x28 + 8 * j, "ID3D11Query")
        for i in range(4):
            put(0x1427E7388 + 8 * i, "ID3D11Query")      # store_pixelCountQueries
    return setup


def b11_dxgi_display_setup(has_dev=True, has_out=True, mon_idx=1, def_enum=True):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11Device") if has_dev else 0
        swap = model.new("IDXGISwapChain")
        dxgi_dev = model.new("IDXGIFactory")
        adapter = model.new("IDXGIAdapter")
        output = model.new("IDXGIOutput")

        model.results[("ID3D11Device", 0 * 8)] = lambda call: (call.write(call.arg(1), struct.pack("<Q", dxgi_dev)), 0)[1]
        model.results[("IDXGIFactory", 6 * 8)] = lambda call: (call.write(call.arg(1), struct.pack("<Q", adapter)), 0)[1]

        def enum_outputs(call):
            idx = call.arg(0)
            if has_out and idx == 0:
                call.write(call.arg(1), struct.pack("<Q", output))
                return 0
            call.write(call.arg(1), struct.pack("<Q", 0))
            return 0x887A0002

        model.results[("IDXGIAdapter", 7 * 8)] = enum_outputs
        model.results[("IDXGIOutput", 7 * 8)] = lambda call: (call.write(call.arg(0) + 0x58, struct.pack("<Q", 0x7777)), 0)[1]
        model.results[("IDXGISwapChain", 15 * 8)] = lambda call: (call.write(call.arg(0), struct.pack("<Q", output)), 0)[1]

        w.u64(DX_VA + 0x08, dev)
        w.u64(DX_VA + 0x3C7F8, swap)  # DxGlobals.swapChain (r_dx.h)
        w.write(DX_VA + 0x1CF18, struct.pack("<ii", 1280, 720))

        w.write(B11_RES_STR0_OBJ, b"1280x720\x00")
        w.write(B11_RES_STR1_OBJ, b"1920x1080\x00")
        w.u64(DX_VA + 0x1CF20 + 0, B11_RES_STR0_OBJ)
        w.u64(DX_VA + 0x1CF20 + 8, B11_RES_STR1_OBJ)
        w.u64(DX_VA + 0x1CF20 + 16, 0)

        write_dvar(w, 0x1427E6FF8, B11_DVAR_A, True, 6, mon_idx)
        write_dvar(w, 0x1427E6FF0, B11_DVAR_B, True, 6, 0)
        write_dvar(w, 0x1427E6F98, B11_DVAR_C, True, 6, 0)
        if def_enum:
            w.u64(B11_ENUM_ARR_OBJ, B11_RES_STR1_OBJ)
            write_dvar(w, 0x1427E6FC8, B11_DVAR_D, True, 6, 0)
            w.u32(B11_DVAR_D + 0x40, 1)
            w.u64(B11_DVAR_D + 0x48, B11_ENUM_ARR_OBJ)
        else:
            write_dvar(w, 0x1427E6FC8, B11_DVAR_D, True, 7, B11_RES_STR0_OBJ)
    return setup


def validate_mode_setup(mode, names=("800x600", "1280x720", "1920x1080"), kind="enum"):
    """mode: r_mode's current value (None: no dvar), an enum over other strings, a string, or an enum without names;
    names: the display modes' names (dx.resolutionNameTable, 14280ECA0)."""
    def setup(w):
        w.u64(0x1427E7120, 0 if mode is None else B11_DVAR_A)
        w.write(B11_DVAR_A, bytes(0x70))
        text = w.alloc((mode or "").encode() + b"\0")
        if kind == "string":
            w.u32(B11_DVAR_A + 0x18, 8)
            w.u64(B11_DVAR_A + 0x20, text)
        else:
            w.u32(B11_DVAR_A + 0x18, 7)
            w.u32(B11_DVAR_A + 0x20, 1)
            w.u32(B11_DVAR_A + 0x50, 0 if kind == "no names" else 2)
            w.u64(B11_DVAR_A + 0x58, w.alloc(struct.pack("<QQ", 0, text)))
        for i, name in enumerate(names):
            w.u64(0x14280ECA0 + 8 * i, w.alloc(name.encode() + b"\0"))
        w.u64(0x14280ECA0 + 8 * len(names), 0)
        w.u64(0x1427E6F98, 0x0D0A)                       # r_mode's external one, handed to the faked setter
        w.write(0x1427F1DC8, struct.pack("<ii", 1600, 900))
    return setup


def b11_vid_restart_setup(diff=True, hires=0, disabled=False):
    def setup(w):
        for idx, slot in enumerate((0x1427E6F98, 0x1427E7230, 0x1427E7158, 0x1427E6FF8)):
            dv = B11_DVAR_A + idx * 0x80
            write_dvar(w, slot, dv, True, 6, 1)
            w.u32(dv + 0x30, 2 if (diff and idx == 0) else 1)
        w.u32(0x14444D69C, hires)
        w.u8(0x1427E5B4C, 1 if disabled else 0)
        w.u8(DX_VA + 0x484, 0)
    return setup


G_UI3D_STATUS_VA = 0x1430443F8  # g_ui3dStatus: initialized, rendering, width, height, pmemLocation, hasPingPongBuffer, blurRadius
UI3D_ONE_WINDOW = ((2, 1, (0, 0, 256, 256)),)


G_UI3D_CONST85_VA = 0x142C47590  # gfxCmdBufSourceState.input.consts[85]
UI3D_SIX_WINDOWS = tuple((1 + i, 1, (16 * i, 0, 32 + i, 24 + i)) for i in range(6))


def b11_ui3d_setup(init=True, ping_pong=True, blur=0.5, windows=UI3D_ONE_WINDOW, totals=(2, 1), const85=None):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11DeviceContext")
        w.u64(GLOBAL_STATE_VA + 0xD0, dev)
        w.u8(GLOBAL_STATE_VA + 0x5404, 17)
        w.u64(0x14091DEF0, GLOBAL_SOURCE_VA)
        w.u64(0x14091DEF8, GLOBAL_STATE_VA)
        w.u64(0x14283E658, B10_BACKEND_LARGE_OBJ)
        w.u64(0x142838200, IMAGE_OBJ)
        w.u64(0x142838208, IMAGE_OBJ)
        w.write(G_UI3D_STATUS_VA, struct.pack("<BBxxiiiBxxxf", 1 if init else 0, 0, 512, 512, 0, 1 if ping_pong else 0, blur))
        for rtid in (9, 10, 11, 17, 18):
            rt_va = TARGETS_VA + rtid * 32
            w.u64(rt_va + 0x00, IMG_PROGS_VA + rtid * 0x68)
            w.u64(rt_va + 0x08, model.new("ID3D11View"))
            w.u64(rt_va + 0x10, model.new("ID3D11View"))
            w.write(rt_va + 0x18, struct.pack("<HH", 512, 512))
        # GfxUI3DBackend: viewport[6] (x, y, width, height), uvSetup[6], renderCmdCount[6] at 0xC0,
        # renderCmdThatDrawsSomethingCount[6] at 0xD8, the two totals at 0xF0 and 0xF4, blurRadius at 0xF8
        for i, (cmds_, draws, vp) in enumerate(windows):
            w.write(B11_UI3D_RB_OBJ + 0x10 * i, struct.pack("<4i", *vp))
            w.write(B11_UI3D_RB_OBJ + 0x60 + 0x10 * i, struct.pack("<4f", 0.0, 0.0, 1.0, 1.0))
            w.u32(B11_UI3D_RB_OBJ + 0xC0 + 4 * i, cmds_)
            w.u32(B11_UI3D_RB_OBJ + 0xD8 + 4 * i, draws)
        w.u32(B11_UI3D_RB_OBJ + 0xF0, totals[0])
        w.u32(B11_UI3D_RB_OBJ + 0xF4, totals[1])
        w.write(B11_UI3D_RB_OBJ + 0xF8, struct.pack("<f", blur))
        if const85 is not None:
            w.write(G_UI3D_CONST85_VA, struct.pack("<4f", *const85))
    return setup


def b11_corona_query_setup(issued=True, has_queries=True):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11Device")
        ctx = model.new("ID3D11DeviceContext")
        w.u64(DX_VA + 0x08, dev)
        w.u64(DX_VA + 0x10, ctx)
        w.u32(DX_VA + 0x3C7B8, 1)
        w.u32(0x1427F1CB8 + 0x0C, 0)
        w.u32(0x14444D69C, 0)
        w.u32(RETRY_VA, 0)
        model.results[("ID3D11Device", 24 * 8)] = lambda call: (call.out_object(1, "ID3D11Query"), 0)[1]
        model.results[("ID3D11DeviceContext", 29 * 8)] = lambda call: (call.write(call.arg(1), struct.pack("<Q", 50)), 0)[1]
        q0 = model.new("ID3D11Query") if has_queries else 0
        q1 = model.new("ID3D11Query") if has_queries else 0
        B11_STATE["q0"] = q0
        w.write(B11_CORONA_OBJ, b"\x00" * 0x90)
        for i in range(5):
            w.u64(B11_CORONA_OBJ + 0x20 + i * 8, q0 if i == 0 else 0)
            w.u64(B11_CORONA_OBJ + 0x58 + i * 8, q1 if i == 0 else 0)
        w.u8(B11_CORONA_OBJ + 0x80, 1 if issued else 0)
    return setup


def _b11_occlusion_fake(mu):
    """RB_HW_ReadOcclusionQuery: the next of the results the case's setup queued (occluded, then max)."""
    queue = B11_STATE.setdefault("occlusion", [])
    return queue.pop(0) if queue else 0


def b11_sun_flare_setup(issued=True, query=True, query_max=True, frame=0, gpus=0, hires=False, results=(25, 50)):
    """Corona (Store, 0x78 bytes): targetVisibility +0x18, queryIssued[5] +0x21, query[5] +0x28, queryMax[5] +0x50.
    The slot is r_glob.backEndFrameCount (1427E7350) % (gpu count (14282E52C) + 1)."""
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11Device")
        ctx = model.new("ID3D11DeviceContext")
        w.u64(DX_VA + 0x08, dev)
        w.u64(DX_VA + 0x10, ctx)
        w.u32(0x14282E52C, gpus)
        w.u32(0x1427E7350, frame)
        w.u32(0x1427F1B60, 1 if hires else 0)  # s_hiResShot.active
        model.results[("ID3D11Device", 24 * 8)] = lambda call: (call.out_object(1, "ID3D11Query"), 0)[1]
        B11_STATE["occlusion"] = list(results)
        slot = frame % (gpus + 1)
        w.write(B11_CORONA_OBJ, b"\x00" * 0x78)
        w.write(B11_CORONA_OBJ + 0x18, struct.pack("<f", 0.625))
        for i in range(5):
            w.u8(B11_CORONA_OBJ + 0x21 + i, 1 if issued and i == slot else 0)
            w.u64(B11_CORONA_OBJ + 0x28 + i * 8, model.new("ID3D11Query") if query and i <= gpus else 0)
            w.u64(B11_CORONA_OBJ + 0x50 + i * 8, model.new("ID3D11Query") if query_max and i <= gpus else 0)
    return setup


def b11_gamma_setup(caps_hr=0):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        swap = model.new("IDXGISwapChain")
        out = model.new("IDXGIOutput")
        w.u64(DX_VA + 0x3C7F8, swap)  # DxGlobals.swapChain (r_dx.h)
        write_dvar(w, 0x1427E6EB0, B11_DVAR_A, True, 2, 0.5)
        model.results[("IDXGISwapChain", 15 * 8)] = lambda call: (call.write(call.arg(0), struct.pack("<Q", out)), 0)[1]

        def get_caps(call):
            if caps_hr < 0:
                return caps_hr & 0xFFFFFFFF
            call.write(call.arg(0), struct.pack("<iffI", 1, 1.0, 0.0, 4))
            return 0

        model.results[("IDXGIOutput", 13 * 8)] = get_caps
    return setup


def b11_genmip_setup(recreate=True):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11Device")
        ctx = model.new("ID3D11DeviceContext")
        srv = model.new("ID3D11View")
        rtv = model.new("ID3D11View")
        res = model.new("ID3D11Resource")
        w.u64(DX_VA + 0x08, dev)
        w.u64(DX_VA + 0x10, ctx)
        w.u32(RETRY_VA, 0)
        model.results[("ID3D11View", 7 * 8)] = lambda call: (call.write(call.arg(0), struct.pack("<Q", res)), 0)[1]
        model.results[("ID3D11Resource", 10 * 8)] = lambda call: (
            call.write(call.arg(0), struct.pack("<11I", 128 if recreate else 256, 256, 1, 1, 28, 1, 0, 0, 8, 0, 0)), 0
        )[1]
        model.results[("ID3D11Device", 5 * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), 0)[1]
        model.results[("ID3D11Device", 7 * 8)] = lambda call: (call.out_object(2, "ID3D11View"), 0)[1]
        w.u64(IMAGE_OBJ, srv)
        w.u64(TARGETS_VA + 25 * 32 + 0x08, rtv)
        cb_stub = symbols.resolve("t6mp_msstore", "jqFreeBatchData")[0]
        # header, pad, callback, image, job
        w.write(B11_GENMIP_CMD_OBJ, struct.pack("<HBBIQQQ", 32, 1, 0, 0, cb_stub, IMAGE_OBJ, 0x9999))
        w.u64(B11_EXEC_STATE_OBJ, B11_GENMIP_CMD_OBJ)
    return setup


def b11_exec_render_cmds_setup(draw_type=2, has_comp=True, need_gamma=True, views=1, draw_scene=1, cmds=True,
                                rt17=False, arrow=False, tess_open=False,
                                timer_started=True, ignore_hw_gamma="off", gamma_flag=False):
    """GfxBackEndData (Store): viewInfoCount +0x4BEA54, cmds +0x4BFEC0, compositingCmds +0x4BFEC8, drawType +0x4C0054."""
    def setup(w):
        B11_STATE["time"] = 1000
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        ctx = model.new("ID3D11DeviceContext")
        fence = model.new("ID3D11Query")
        ib = model.new("ID3D11Resource")
        w.u64(DX_VA + 0x10, ctx)
        w.u64(DX_VA + 0x3C768, fence)
        w.u32(DX_VA + 0x3C7A8, 0)
        w.u64(GLOBAL_STATE_VA + 0xD0, ctx)
        w.u64(GLOBAL_STATE_VA + 0xD8, ib)
        w.u64(0x14091DEF0, GLOBAL_SOURCE_VA)
        w.u64(0x14091DEF8, GLOBAL_STATE_VA)
        w.u64(0x14283E658, B10_BACKEND_LARGE_OBJ)
        w.u64(0x14449ED18, B10_BACKEND_LARGE_OBJ)
        w.u32(0x142C402F0, draw_scene)  # gfxDrawMethod.drawScene
        w.u8(0x1427F1CB8 + 0x20, 2)
        w.write(0x142C63F90, struct.pack("<6I", 1280, 720, 60, 1280, 720, 1))
        w.u32(0x142C63F90 + 0x2C, 1)
        w.u32(B10_BACKEND_LARGE_OBJ + 0x4BEA54, views)
        w.u32(B10_BACKEND_LARGE_OBJ + 0x4C0054, draw_type)
        w.u64(B10_BACKEND_LARGE_OBJ + 0x4BFEC0, B11_GENMIP_CMD_OBJ if cmds else 0)
        w.u64(B10_BACKEND_LARGE_OBJ + 0x4BFEC8, B11_GENMIP_CMD_OBJ if has_comp else 0)
        w.u32(0x142C3E628, 3 if tess_open else 0)  # tess.indexCount
        w.u64(TARGETS_VA + 17 * 32, IMG_PROGS_VA + 17 * 0x68 if rt17 else 0)
        w.u64(0x142838250, IMG_PROGS_VA + 40 * 0x68 if arrow else 0)  # store_ui3dArrowImage
        w.u64(0x142838208, IMG_PROGS_VA + 41 * 0x68)  # store_whiteImage
        w.u8(0x1427F1D66, 1 if need_gamma else 0)
        if ignore_hw_gamma in ("on", "off"):  # r_ignorehwgamma: bool, or a string read through atoi
            write_dvar(w, 0x1427E7118, B11_DVAR_A, True, 1, 1 if ignore_hw_gamma == "on" else 0)
        else:
            w.write(B11_DVAR_A + 0x40, (b"1" if ignore_hw_gamma == "str1" else b"0") + b"\0")
            write_dvar(w, 0x1427E7118, B11_DVAR_A, True, 8, B11_DVAR_A + 0x40)
        w.u32(0x14449E974, 1 if timer_started else 0)  # Sys_Milliseconds' initialized (inlined)
        w.u8(0x14282E5FC, 1 if gamma_flag else 0)
        w.u64(0x14406FBE0, 0xE0E0)
        w.u64(0x14406FC50, 0xBE00)
    return setup


S_STREAM_LOCK_VA = 0x14444EA28       # s_streamLock
S_STREAM_LOCK_COUNT_VA = 0x14444EA2C  # s_streamLockCount
B11_RELEASE_KEPT_CTL = IMAGE_OBJ + 0x100  # test control: what the Image_ReleaseStreamedResources fake returns
B11_RELEASE_STR = IMAGE_OBJ + 0x110       # a string dvar value


def _b11_release_sleep(m, mu):
    """Sleep: the other thread lets go of the stream lock, so a contended loop ends after one wait."""
    mu.mem_write(S_STREAM_LOCK_VA, bytes(8))
    return 0


B11_RELEASE_IMPORTS = _returning(dict(CRIT_IMPORTS, **{
    "kernel32.dll!Sleep": (_b11_release_sleep, 1),
    "api-ms-win-crt-convert-l1-1-0.dll!atoi": (_b11_atoi, 1)}))


def b11_release_streamed_setup(delay=True, kept=False, sem=2, map_type=3, dvar="on", fallback=True, lock=(0, 0)):
    """GfxImage (Store): texture +0x00, mapType +0x08, semantic +0x09, delayLoadPixels +0x0B, cardMemory +0x10.
    dvar: "on"/"off" (bool), "str1"/"str0" (string, through atoi), or None (no dvar). lock: (s_streamLock,
    s_streamLockCount) on entry; Sleep releases a held lock."""
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        fallback_srv = model.new("ID3D11View")
        if dvar is None:
            write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, False)
        elif dvar in ("on", "off"):
            write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 1, 1 if dvar == "on" else 0)
        else:
            w.write(B11_RELEASE_STR, (b"1" if dvar == "str1" else b"0") + b"\0")
            write_dvar(w, LOAD_DVAR_VA, DVAR_LOAD, True, 8, B11_RELEASE_STR)
        w.write(S_STREAM_LOCK_VA, struct.pack("<ii", *lock))
        w.u32(EXT_BYTES_VA, 10000)
        w.u64(B11_DVAR_B, fallback_srv if fallback else 0)
        for va in (0x142838208, 0x142838210, 0x142838230):  # white, black, identity normal map
            w.u64(va, B11_DVAR_B)
        w.u8(B11_RELEASE_KEPT_CTL, 1 if kept else 0)
        w.write(IMAGE_OBJ, b"\x00" * 0x68)
        w.u8(IMAGE_OBJ + 0x08, map_type)
        w.u8(IMAGE_OBJ + 0x09, sem)
        w.u8(IMAGE_OBJ + 0x0B, 1 if delay else 0)
        w.write(IMAGE_OBJ + 0x10, struct.pack("<ii", 2048, 1024))
    return setup


def b11_backbuffer_setup(msaa=1):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11Device")
        ctx = model.new("ID3D11DeviceContext")
        swap = model.new("IDXGISwapChain")
        bb_tex = model.new("ID3D11Resource")
        w.u64(DX_VA + 0x08, dev)
        w.u64(DX_VA + 0x10, ctx)
        w.u64(DX_VA + 0x3C7F8, swap)  # DxGlobals.swapChain (r_dx.h)
        w.u32(RETRY_VA, 0)
        w.write(0x142C63F90, struct.pack("<6I", 2, 2, 60, 2, 2, 1))
        w.write(B11_MAP_BUF_OBJ, bytes([10, 20, 30, 255, 40, 50, 60, 255, 70, 80, 90, 255, 100, 110, 120, 255]))
        model.results[("IDXGISwapChain", 9 * 8)] = lambda call: (call.write(call.arg(2), struct.pack("<Q", bb_tex)), 0)[1]
        model.results[("ID3D11Resource", 10 * 8)] = lambda call: (
            call.write(call.arg(0), struct.pack("<11I", 2, 2, 1, 1, 28, msaa, 0, 0, 8, 0, 0)), 0
        )[1]
        # GetType: D3D11_RESOURCE_DIMENSION_TEXTURE2D (the original doesn't read it back)
        model.results[("ID3D11Resource", 7 * 8)] = lambda call: (call.write(call.arg(0), struct.pack("<I", 3)), 0)[1]
        model.results[("ID3D11Device", 5 * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), 0)[1]
        model.results[("ID3D11DeviceContext", 14 * 8)] = lambda call: (
            call.write(call.arg(4), struct.pack("<QII", B11_MAP_BUF_OBJ, 8, 16)), 0
        )[1]
    return setup


def b11_temp_rt_setup(slot0_used=False, alloc_depth=True, depth_fmt=0x28, has_stereo=True):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11Device")
        old_srv = model.new("ID3D11View")
        dsv = model.new("ID3D11View")
        res = model.new("ID3D11Resource")
        w.u64(DX_VA + 0x08, dev)
        w.u64(DX_VA + 0x58, 0x5555 if has_stereo else 0)
        w.write(DX_VA + 0x3C7B8, struct.pack("<II", 4, 0))
        w.u32(DEPTH_TEX_FMT_VA, depth_fmt)
        w.u32(RETRY_VA, 0)
        w.write(0x142C63F90, struct.pack("<6I", 1280, 720, 60, 1280, 720, 1))
        model.results[("ID3D11Device", 5 * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), 0)[1]
        model.results[("ID3D11Device", 7 * 8)] = lambda call: (call.out_object(2, "ID3D11View"), 0)[1]
        model.results[("ID3D11Device", 9 * 8)] = lambda call: (call.out_object(2, "ID3D11View"), 0)[1]
        model.results[("ID3D11Device", 10 * 8)] = lambda call: (call.out_object(2, "ID3D11View"), 0)[1]
        model.results[("ID3D11View", 7 * 8)] = lambda call: (call.write(call.arg(0), struct.pack("<Q", res)), 0)[1]
        model.results[("ID3D11View", 8 * 8)] = lambda call: (call.write(call.arg(0), struct.pack("<6I", depth_fmt, 3, 0, 0, 0, 0)), 0)[1]
        w.u64(IMAGE_OBJ, old_srv)
        w.write(IMAGE_OBJ + 0x1C, struct.pack("<HHH", 256, 256, 1))
        for i in range(32):
            w.u64(0x14444EA20 + i * 16 + 0, IMAGE_OBJ)
            w.u32(0x14444EA20 + i * 16 + 8, 1 if (slot0_used and i == 0) else 0)
        w.u64(RT_TARGET_OBJ + 0x00, IMAGE_OBJ)
        w.u64(RT_TARGET_OBJ + 0x10, dsv)
        w.write(RT_TARGET_OBJ + 0x18, struct.pack("<HH", 640, 360))
    return setup


def b11_model_lighting_setup(pre_alloc=True):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        ctx = model.new("ID3D11DeviceContext")
        srv = model.new("ID3D11View")
        res0 = model.new("ID3D11Resource")
        res1 = model.new("ID3D11Resource")
        dst_res = model.new("ID3D11Resource")
        w.u64(DX_VA + 0x10, ctx)
        w.u32(RETRY_VA, 0)
        w.u64(IMAGE_OBJ, srv)
        w.u64(0x14444EA60, IMAGE_OBJ)
        w.u64(0x14444EAD0, B11_ML_BUF_OBJ if pre_alloc else 0)
        w.u32(0x14444EAD8, 0)
        w.u64(0x14444EAE0, res0)
        w.u64(0x14444EAE8, res1)
        model.results[("ID3D11DeviceContext", 14 * 8)] = lambda call: (
            call.write(call.arg(4), struct.pack("<QII", B11_MAP_BUF_OBJ, 64, 128)), 0
        )[1]
        model.results[("ID3D11View", 7 * 8)] = lambda call: (call.write(call.arg(0), struct.pack("<Q", dst_res)), 0)[1]
        w.write(B11_PATCH_LIST_OBJ, struct.pack("<H", 1) + b"\x00" * 0x46)
    return setup


def b11_quad_mesh_setup(used=0):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        ctx = model.new("ID3D11DeviceContext")
        vb = model.new("ID3D11Resource")
        w.u64(DX_VA + 0x10, ctx)
        w.u32(RETRY_VA, 0)
        model.results[("ID3D11DeviceContext", 14 * 8)] = lambda call: (
            call.write(call.arg(4), struct.pack("<QII", B11_QUAD_VERTS_OBJ, 128, 128)), 0
        )[1]
        w.u64(MESH_OBJ + 0x00, MESH_OBJ)
        w.u32(MESH_OBJ + 0x08, 0)
        w.u32(MESH_OBJ + 0x0C, 6)
        w.u64(MESH_OBJ + 0x18, B11_QUAD_INDICES_OBJ)
        w.u32(MESH_OBJ + 0x20, used)
        w.u32(MESH_OBJ + 0x24, 128)
        w.u64(MESH_OBJ + 0x28, vb)
        w.u64(MESH_OBJ + 0x30, 0)
        w.u32(MESH_OBJ + 0x38, 32)
    return setup


def b11_force_samplers_setup(already_set=False):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        ctx = model.new("ID3D11DeviceContext")
        w.u64(GLOBAL_STATE_VA + 0xD0, ctx)
        w.u64(0x142838208, IMAGE_OBJ)
        for i in range(16):
            w.u8(GLOBAL_STATE_VA + 0x00 + i, 1 if already_set else 0)
            w.u32(GLOBAL_STATE_VA + 0x10 + i * 4, 1 if already_set else 0)
            w.u64(GLOBAL_STATE_VA + 0x50 + i * 8, IMAGE_OBJ if already_set else 0)
    return setup


def b11_bink_setup(rects=1, has_alpha=True):
    def setup(w):
        B11_STATE["bink_rects"] = rects
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dev = model.new("ID3D11Device")
        ctx = model.new("ID3D11DeviceContext")
        w.u64(DX_VA + 0x08, dev)
        w.u64(DX_VA + 0x10, ctx)
        model.results[("ID3D11Device", 5 * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), 0)[1]
        model.results[("ID3D11Device", 7 * 8)] = lambda call: (call.out_object(2, "ID3D11View"), 0)[1]
        model.results[("ID3D11DeviceContext", 14 * 8)] = lambda call: (
            call.write(call.arg(4), struct.pack("<QII", B11_MAP_BUF_OBJ, 640, 640 * 360)), 0
        )[1]
        # cinematicBinkGlob (CinematicGlob_Bink): current.bink at +0x8, binkTextureSet at +0x40 (bink_buffers, then
        # textures[2] at +0x118 and tex_draw at +0x178, each BINKFRAMETEXTURES with its four textures at +0x10)
        bink_glob = 0x142C64560
        w.u64(bink_glob + 0x08, 0xB14C)
        bb = bink_glob + 0x40
        w.write(bb + 0x00, struct.pack("<iiII", 1, 640, 360, 320))
        w.u32(bb + 0x10, 180)
        w.u32(bb + 0x14, 0)
        for p in range(4):
            w.u32(bb + 0x18 + p * 0x18, 1 if (p < 3 or has_alpha) else 0)
        tex0 = bink_glob + 0x118
        td = bink_glob + 0x178
        for base in (tex0, td):
            for p in range(4):
                w.u64(base + 0x10 + p * 8, model.new("ID3D11Resource") if (p < 3 or has_alpha) else 0)
    return setup


def b11_ddraw_setup(dd_hr=0, hwnd=0x2222):
    def setup(w):
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS); model.install(w.m)
        dd_obj = model.new("IUnknown")
        B11_STATE["dd_obj"] = dd_obj
        B11_STATE["dd_hr"] = dd_hr
        B11_STATE["hwnd"] = hwnd

        def get_avail_mem(call):
            call.write(call.arg(1), struct.pack("<I", 0x20000000))
            call.write(call.arg(2), struct.pack("<I", 0x18000000))
            return 0

        model.results[("IUnknown", 20 * 8)] = lambda call: 0
        model.results[("IUnknown", 23 * 8)] = get_avail_mem
    return setup


CASES.extend([
    {"name": "R_SetAndClearSceneTarget", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"R_InitCmdBufState": lambda mu: None, "R_SetRenderTarget": lambda mu: None,
               "R_ShutdownCmdBufState": lambda mu: None, "Sys_Milliseconds": lambda mu: 0x200,
               "Dvar_StringToColor": lambda mu: mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), bytes([10, 20, 30, 255]))},
     "inputs": [{"args": [B9_VIEWINFO_OBJ], "setup": b11_scene_target_setup(ec, ct)}
                for ec, ct in ((False, 4), (False, 7), (True, 4))]},
    {"name": "RB_CompositeSceneGroup", "ret": "void", "builds": STORE,
     "imports": _returning({"api-ms-win-crt-stdio-l1-1-0.dll!__stdio_common_vsscanf": (_crt_vsscanf, 6)}),
     "fakes": {"R_SetRenderTarget": lambda mu: None, "R_Set2D": lambda mu: None, "R_Resolve": lambda mu: None,
               "RB_DrawStretchPic": lambda mu: None, "RB_EndTessSurface": lambda mu: None,
               "R_InitCmdBufSourceState": lambda mu: None, "R_InitCmdBufState": lambda mu: None,
               "R_BeginView": lambda mu: None, "RB_UI3D_SetShaderConstants": lambda mu: None,
               "RB_QRCode_SetShaderConstants": lambda mu: None, "RB_ExecuteRenderCommandsLoop": lambda mu: None,
               "R_ShutdownCmdBufState": lambda mu: None},
     "inputs": [{"args": [], "setup": b11_composite_scene_setup(**kw)}
                for kw in ({"view_count": 0}, {}, {"sub_vp": False}, {"clear_view": False},
                           {"view_count": 2}, {"view_count": 2, "extra": (True, False)},
                           {"view_count": 2, "cmds": (False, True), "sonar": (False, True)},
                           {"images": ()}, {"images": (17,)}, {"images": (19,)}, {"color": "string"},
                           {"sub_vp": (0, 5, 1282, 722)}, {"sub_vp": (0, 0, 1282, 700)}, {"sub_vp": (0, 0, 1000, 722)})]},
    {"name": "Material_WarmAllShaders", "ret": "void", "builds": STORE, "imports": dict(CRIT_IMPORTS, **B11_RELEASE_IMPORTS),
     "fakes": {"Dvar_SetVariant": _b11_set_variant_fake},
     "inputs": [{"args": [], "setup": b11_warm_shaders_setup(**kw)}
                for kw in ({}, {"count": 9}, {"start": 1, "count": 9}, {"per_frame": None}, {"per_frame": ("bool", 1)},
                           {"per_frame": ("float", 3.75)}, {"per_frame": ("string", "4")}, {"per_frame": ("int", 60)},
                           {"carried": 48, "count": 60}, {"warm": "string"}, {"warm": "noname"}, {"warm": None},
                           {"passes": (0, 0)}, {"passes": (3, 0)}, {"start": 2, "count": 2})]},
    {"name": "R_InitRenderBuffers", "ret": "void", "builds": STORE,
     "fakes": {"R_InitDynamicMesh": lambda mu: None, "Store_SkinVirtualAlloc": lambda mu: B11_SKIN_ALLOC_OBJ,
               "R_SetQuadMeshData": lambda mu: None, "R_InitDynamicVertexBufferState": lambda mu: None},
     "inputs": [{"args": [], "setup": b11_render_buffers_setup(True)}]},
    {"name": "R_FreeRenderBuffers", "ret": "void", "builds": STORE, "imports": B11_VFREE_IMPORTS,
     "inputs": [{"args": [], "setup": b11_render_buffers_setup(False, buffers)} for buffers in (True, False)]},
    {"name": "R_StoreWindowSettings", "ret": "void", "builds": STORE, "imports": B11_RELEASE_IMPORTS,
     "fakes": {"Dvar_SetFloatFromSource": lambda mu: None, "Dvar_SetVariant": _b11_set_variant_fake},
     "inputs": [{"args": [B11_WND_PARMS_OBJ], "setup": b11_store_wnd_setup(**kw)}
                for kw in ({"aspect_mode": 0, "fullscreen": 1}, {"aspect_mode": 0, "fullscreen": 0},
                           {"aspect_mode": 0, "native_valid": False}, {"aspect_mode": 0, "native": (1920, 1200)},
                           {"aspect_mode": 0, "native": (1024, 768)}, {"aspect_mode": 0, "fullscreen": 0, "display": (800, 600)},
                           {"aspect_mode": 1}, {"aspect_mode": 2}, {"aspect_mode": 3}, {"aspect_mode": 4},
                           {"aspect_mode": 2, "mode_type": "enum"}, {"aspect_mode": 1, "mode_type": "bool"},
                           {"aspect_mode": 3, "mode_type": "float"}, {"aspect_mode": 2, "mode_type": "string"},
                           {"mode_type": None}, {"mode_type": None, "previous": 1.3333334},
                           {"aspect_mode": 1, "wide": "string"}, {"aspect_mode": 3, "wide": "string"},
                           {"wide": "noname"}, {"wide": None}, {"display": (640, 480), "fullscreen": 0})]},
    {"name": "R_ReleaseDxResources", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"R_ShutdownRenderTargets": lambda mu: None, "Image_Release": lambda mu: None,
               "R_FreeRenderBuffers": lambda mu: None, "RB_FreeSunFlareQueries": lambda mu: None},
     "observe": {"R_ShutdownRenderTargets": "", "Image_Release": "q", "R_FreeRenderBuffers": "",
                 "RB_FreeSunFlareQueries": "q"},
     "inputs": [{"args": [], "setup": b11_release_dx_setup(**kw)}
                for kw in ({}, {"windows": 0}, {"minimal": True}, {"present": False}, {"views": 0},
                           {"views": 4, "occlusion": (0xFFFF,) * 4})]},
    {"name": "R_GetMonitorDimensions", "ret": "void", "builds": STORE, "imports": B11_MON_IMPORTS,
     "fakes": {"Dvar_SetIntFromSource": lambda mu: None},
     "inputs": [{"args": [B11_MON_OUT_OBJ, B11_MON_OUT_OBJ + 4, B11_MON_OUT_OBJ + 8, B11_MON_OUT_OBJ + 12],
                 "setup": b11_dxgi_display_setup(hd, ho)}
                for hd, ho in ((False, False), (True, True), (True, False))]},
    {"name": "R_SetModeDvar", "ret": "void", "builds": STORE, "imports": B11_STRCMP_IMPORTS,
     "fakes": {"_snprintf": _b11_snprintf_fake, "Dvar_SetIntFromSource": lambda mu: None},
     "inputs": [{"args": [w_arg, h_arg, ext], "setup": b11_dxgi_display_setup()}
                for w_arg, h_arg, ext in ((1920, 1080, True), (1024, 768, False))]},
    {"name": "R_SetDefaultModeDvar", "ret": "void", "builds": STORE, "imports": B11_STRCMP_IMPORTS,
     "fakes": {"R_GetMonitorDimensions": lambda mu: (
                   mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<i", 1920)),
                   mu.mem_write(mu.reg_read(X.UC_X86_REG_R9), struct.pack("<i", 1080)), 0)[2],
               "_snprintf": _b11_snprintf_fake, "Dvar_SetIntFromSource": lambda mu: None},
     "inputs": [{"args": [], "setup": b11_dxgi_display_setup()}]},
    {"name": "R_ValidateModeDvar", "ret": "void", "builds": STORE, "imports": B11_STRCMP_IMPORTS,
     "fakes": {"Dvar_SetIntFromSource": lambda mu: None, "R_SetModeDvar": lambda mu: None},
     "observe": {"Dvar_SetIntFromSource": "qii", "R_SetModeDvar": "iib"},
     "inputs": [{"args": [ext], "setup": validate_mode_setup(*kw)} for ext in (True, False)
                for kw in (("1280x720",), ("1920x1080",), ("800x600",), ("1280x72",), ("1280x7200",), ("", ()),
                           ("640x480", ()), (None,), ("1920x1080", ("800x600", "1920x1080"), "string"),
                           ("", ("800x600", "")), ("1280x720", ("800x600",), "no names"))]},
    {"name": "R_SetFullscreenOutput", "ret": "void", "builds": STORE,
     "fakes": {"Dvar_SetIntFromSource": lambda mu: None, "RB_SetGammaRamp": lambda mu: None},
     "inputs": [{"args": [], "setup": b11_dxgi_display_setup(True, True, mi)} for mi in (1, 0)]},
    {"name": "R_CheckVidRestartDvars", "ret": "void", "builds": STORE,
     "inputs": [{"args": [], "setup": b11_vid_restart_setup(df, hr, dis)}
                for df, hr, dis in ((True, 0, False), (False, 0, False), (True, 1, False), (True, 0, True))]},
    {"name": "R_UI3D_Shutdown", "ret": "void", "builds": STORE, "imports": B11_SLEEP_IMPORTS,
     "fakes": {"Image_Release": lambda mu: None},
     "inputs": [{"args": [], "setup": b11_ui3d_setup(init, pp)}
                for init, pp in ((False, False), (True, True))]},
    {"name": "RB_UI3D_RenderToTexture", "ret": "void", "builds": STORE,
     "fakes": {"R_InitCmdBufSourceState": lambda mu: None, "R_InitCmdBufState": lambda mu: None,
               "R_SetRenderTarget": lambda mu: None, "R_Set2D": lambda mu: None,
               "RB_ExecuteRenderCommandsLoop": lambda mu: None, "R_ShutdownCmdBufState": lambda mu: None,
               "RB_FullScreenColoredFilter": lambda mu: None, "RB_GaussianFilter": lambda mu: None},
     "inputs": [{"args": [B11_GENMIP_CMD_OBJ, B11_UI3D_RB_OBJ, B9_INPUT_OBJ], "setup": b11_ui3d_setup(True, True, bl)}
                for bl in (0.0, 0.5, 2.0)]
               + [{"args": [B11_GENMIP_CMD_OBJ, B11_UI3D_RB_OBJ, B9_INPUT_OBJ], "setup": b11_ui3d_setup(**kw)}
                  for kw in ({"windows": UI3D_SIX_WINDOWS, "totals": (21, 6)},
                             {"blur": 2.0, "const85": (0.0, 0.0, 1.0, 1.0)},
                             {"blur": 2.0, "const85": (0.0, 0.0, 1.0, 0.5)},
                             {"blur": 2.0, "const85": (0.0, 0.0, 0.5, 1.0)},
                             {"blur": 2.0, "const85": (0.0, 0.5, 1.0, 1.0)},
                             {"init": False})]},
    {"name": "RB_HW_ReadOcclusionQuery", "ret": "uint", "builds": STORE, "imports": B11_SLEEP_IMPORTS,
     "inputs": [{"args": [B11_CORONA_OBJ], "setup": b11_corona_query_setup()}]},
    {"name": "RB_SampleSunFlareQueries", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"RB_HW_ReadOcclusionQuery": _b11_occlusion_fake, "RB_SetTessTechnique": lambda mu: None,
               "RB_SetIdentity": lambda mu: None, "RB_TessCoronaBillboard": lambda mu: None,
               "RB_EndTessSurface": lambda mu: None},
     "inputs": [{"args": [B11_CORONA_OBJ], "setup": b11_sun_flare_setup(**kw)}
                for kw in ({}, {"issued": False}, {"query": False}, {"query_max": False}, {"hires": True},
                           {"gpus": 1, "frame": 3}, {"gpus": 2, "frame": 7},
                           {"results": (50, 50)}, {"results": (80, 50)}, {"results": (0, 50)}, {"results": (25, 0)},
                           {"results": (0xFFFFFFFF, 50)}, {"results": (25, 0xFFFFFFFF)}, {"results": (0, 0)})]},
    {"name": "RB_AllocSunFlareQueries", "ret": "void", "builds": STORE,
     "inputs": [{"args": [B11_CORONA_OBJ], "setup": b11_sun_flare_setup(**kw)}
                for kw in ({"query": False, "query_max": False}, {"query": False, "query_max": False, "gpus": 2})]},
    {"name": "RB_FreeSunFlareQueries", "ret": "void", "builds": STORE,
     "inputs": [{"args": [B11_CORONA_OBJ], "setup": b11_sun_flare_setup(**kw)}
                for kw in ({}, {"gpus": 2}, {"query": False}, {"query": False, "query_max": False})]},
    {"name": "RB_SetGammaRamp", "ret": "void", "builds": STORE, "imports": B11_GAMMA_IMPORTS,
     "inputs": [{"args": [], "setup": b11_gamma_setup(hr)} for hr in (-1, 0)]},
    {"name": "RB_PCCopyImageGenMIPCmd", "ret": "void", "builds": STORE,
     "fakes": {"jqFreeBatchData": lambda mu: None},
     "inputs": [{"args": [B11_EXEC_STATE_OBJ], "setup": b11_genmip_setup(rec)} for rec in (False, True)]},
    {"name": "RB_CallExecuteRenderCommands", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"RB_CompositeSceneGroup": lambda mu: None, "RB_UI3D_RenderToTexture": lambda mu: None,
               "R_InitCmdBufSourceState": lambda mu: None, "R_InitCmdBufState": lambda mu: None,
               "R_SetRenderTarget": lambda mu: None, "RB_UI3D_SetShaderConstants": lambda mu: None,
               "RB_QRCode_SetShaderConstants": lambda mu: None, "RB_ExecuteRenderCommandsLoop": lambda mu: None,
               "RB_EndTessSurface": lambda mu: None, "R_ShutdownCmdBufState": lambda mu: None,
               "R_ClearAllStreamSources": lambda mu: None},
     "inputs": [{"args": [], "setup": b11_exec_render_cmds_setup(**kw)}
                for kw in ({"draw_type": 0}, {"draw_type": 2}, {"draw_type": 0x10}, {"draw_type": 2, "views": 0},
                           {"draw_type": 2, "draw_scene": 0}, {"draw_type": 2, "cmds": False},
                           {"draw_type": 2, "rt17": True, "arrow": True}, {"draw_type": 2, "tess_open": True})]},
    {"name": "RB_RenderThreadFrame", "ret": "void", "builds": STORE, "imports": B11_RTFRAME_IMPORTS,
     "fakes": {"RB_BeginFrame": lambda mu: None,
               "R_InitCmdBufState": lambda mu: None, "R_SetRenderTarget": lambda mu: None,
               "R_Set2D": lambda mu: None, "RB_ExecuteRenderCommandsLoop": lambda mu: None,
               "R_ShutdownCmdBufState": lambda mu: None, "RB_Draw3D": lambda mu: None,
               "RB_CallExecuteRenderCommands": lambda mu: None, "RB_SwapBuffers": lambda mu: None,
               "RB_SetGammaRamp": lambda mu: None, "R_CheckAndApplyVidRestart": lambda mu: None},
     "inputs": [{"args": [], "setup": b11_exec_render_cmds_setup(2, hc, ng)}
                for hc, ng in ((False, False), (True, True))]
               + [{"args": [], "setup": b11_exec_render_cmds_setup(2, True, True, **kw)}
                  for kw in ({"timer_started": False}, {"ignore_hw_gamma": "str0", "gamma_flag": True},
                             {"ignore_hw_gamma": "str1", "gamma_flag": True}, {"gamma_flag": True},
                             {"ignore_hw_gamma": "on", "gamma_flag": True})]},
    {"name": "Image_ReleaseStreamed", "ret": "void", "builds": STORE, "imports": B11_RELEASE_IMPORTS,
     "fakes": {"Image_ReleaseStreamedResources": lambda mu: bytes(mu.mem_read(B11_RELEASE_KEPT_CTL, 1))[0]},
     "inputs": [{"args": [IMAGE_OBJ], "setup": b11_release_streamed_setup(**kw)}
                for kw in ({"delay": False}, {}, {"sem": 5}, {"sem": 8}, {"kept": True}, {"map_type": 2},
                           {"fallback": False}, {"dvar": "off"}, {"dvar": None}, {"dvar": "str1"},
                           {"dvar": "str0"}, {"lock": (1, 0)}, {"lock": (0, 1)})]},
    {"name": "R_GetBackBufferData", "ret": "bool", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [0, 0, 2, 2, 3, B11_BB_BUF_OBJ], "setup": b11_backbuffer_setup(ms)}
                for ms in (1, 4)]},
    {"name": "R_TakeResampledScreenshot", "ret": "uint64", "builds": STORE, "imports": B11_SCREENSHOT_IMPORTS,
     "fakes": {"R_GetBackBufferData": lambda mu: 1, "R_ResampleImage": lambda mu: None},
     "inputs": [{"args": [4, 4, 3, 18], "setup": b11_backbuffer_setup(1)}]},
    {"name": "r_draw_lit_static_modelCallback", "ret": "int", "builds": STORE,
     "fakes": {"va": lambda mu: STR_POOL_OBJ, "R_DrawLitStaticModel": lambda mu: None},
     "inputs": [{"args": [B10_JQ_BATCH_OBJ, WORKER_CMD_OBJ], "setup": draw_lit_cmd_setup(dt, pi, pc)}
                for dt, pi, pc in ((1, 0, 1), (4, 0, 2), (8, 1, 2))]},
    {"name": "R_AllocateTempRenderTarget", "ret": "uint64", "builds": STORE,
     "inputs": [{"args": [128, 128, B11_TEMP_INIT_OBJ], "setup": b11_temp_rt_setup(s0)}
                for s0 in (False, True)]},
    {"name": "R_ShareRenderTargetMip", "ret": "void", "builds": STORE,
     "fakes": {"Image_AllocProg": lambda mu: IMAGE_OBJ},
     "inputs": [{"args": [12, RT_TARGET_OBJ, IMAGE_OBJ, 28, 1], "setup": b11_temp_rt_setup()}]},
    {"name": "R_InitSizedRenderTargetImage", "ret": "void", "builds": STORE,
     "fakes": {"Store_ImageSetupRenderTarget": lambda mu: None, "Store_ImageMipBytes": lambda mu: 4096},
     "inputs": [{"args": [pt, 1, 1, 28, 0, RT_TARGET_OBJ, ad], "setup": b11_temp_rt_setup(False, ad, df)}
                for pt, ad, df in ((9, True, 0x28), (10, False, 0x2D))]},
    {"name": "R_CreateDepthReadImage", "ret": "uint64", "builds": STORE,
     "fakes": {"Image_AllocProg": lambda mu: IMAGE_OBJ},
     "inputs": [{"args": [14, RT_TARGET_OBJ], "setup": b11_temp_rt_setup(False, True, df)}
                for df in (0x28, 0x2D, 0x14)]},
    {"name": "R_InitUI3DRenderTarget", "ret": "void", "builds": STORE,
     "fakes": {"NvAPI_Stereo_SetSurfaceCreationMode": lambda mu: 0, "Store_InitSizedTargetWithDepth": lambda mu: None},
     "inputs": [{"args": [512, 512, 0, pp], "setup": b11_temp_rt_setup(False, True, 0x28, st)}
                for pp, st in ((False, False), (True, True))]},
    {"name": "R_UploadModelLighting", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"??_U@YAPEAX_K@Z": lambda mu: B11_ML_BUF_OBJ, "R_ConvertModelLightingSample": lambda mu: None},
     "inputs": [{"args": [B11_PATCH_LIST_OBJ, cnt], "setup": b11_model_lighting_setup(pa)}
                for cnt, pa in ((0, True), (1, True), (1, False))]},
    {"name": "R_SetQuadMeshData", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [MESH_OBJ, ("f", 0.0), ("f", 0.0), ("f", 1280.0), ("f", 720.0)],
                 "setup": b11_quad_mesh_setup(u)} for u in (0, 64)]},
    {"name": "R_ForceDefaultSamplers", "ret": "void", "builds": STORE,
     "fakes": {"R_HW_ForceSamplerState": lambda mu: None},
     "inputs": [{"args": [], "setup": b11_force_samplers_setup(s)} for s in (False, True)]},
    {"name": "R_Cinematic_ReleaseImages@BinkMoviePlayer", "ret": "void", "builds": STORE,
     "fakes": {"Image_Release": lambda mu: None},
     "inputs": [{"args": [0x142C64738], "setup": b11_bink_setup()}]},
    {"name": "MakeBinkTexturePC@BinkMoviePlayer", "ret": "int", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [640, 360, sm, 0x3D, 1, B11_BINK_OUT_TEX_OBJ, B11_BINK_OUT_PTR_OBJ if sm else 0,
                          B11_BINK_OUT_PITCH_OBJ if sm else 0, B11_BINK_OUT_SIZE_OBJ],
                 "setup": b11_bink_setup()} for sm in (0, 1)]},
    {"name": "R_Cinematic_MakeBinkDrawTextures@BinkMoviePlayer", "ret": "void", "builds": STORE,
     "inputs": [{"args": [], "setup": b11_bink_setup(1, ha)} for ha in (False, True)]},
    {"name": "R_Cinematic_Unlock_textures@BinkMoviePlayer", "ret": "void", "builds": STORE, "imports": B11_BINK_IMPORTS,
     "inputs": [{"args": [], "setup": b11_bink_setup(r, True)} for r in (0, 1)]},
    {"name": "R_Cinematic_Lock_textures@BinkMoviePlayer", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [], "setup": b11_bink_setup(1, True)}]},
    {"name": "R_GetDirectDrawAvailableVidMem", "ret": "uint", "builds": STORE, "imports": B11_DDRAW_IMPORTS,
     "inputs": [{"args": [B11_GUID_OBJ], "setup": b11_ddraw_setup(hr)} for hr in (-1, 0)]},
    {"name": "R_GetDirectDrawTotalVidMem", "ret": "uint", "builds": STORE, "imports": B11_DDRAW_IMPORTS,
     "inputs": [{"args": [B11_GUID_OBJ], "setup": b11_ddraw_setup(hr, hw)}
                for hr, hw in ((-1, 0x2222), (0, 0), (0, 0x2222))]},
])


# ---- gfx_d3d/r_init.cpp: R_InitHardware (1407203B0), the device and everything created with it ----------------------
INIT_HW_FLAGS = B11_BASE + 0x7000      # what the faked R_CreateDeviceInternal and R_CreateForInitOrReset return
INIT_HW_DVARS = B11_BASE + 0x7100
INIT_HW_SIGS = {**PIPE_SIGS, ("ID3D11Device", 27 * 8): "ip", ("ID3D11DeviceContext", 24 * 8): "i"}


def init_hardware_parms(hwnd, fullscreen, width, height):
    """GfxWindowParms (0x28): hwnd, hz, fullscreen, x, y, sceneWidth, sceneHeight, displayWidth, displayHeight."""
    return struct.pack("<QiB3xiiiiii", hwnd, 60, fullscreen, 10, 20, width, height, width, height)


def init_hardware_setup(create_hr=0, created=1, fullscreen=2, multi_gpu=True, brightness=0.5, windows=0,
                        fullscreen_type=6, multi_gpu_type=1):
    """fullscreen_type / multi_gpu_type: the dvar's type (1 bool, 2 float, 6 and 7 integers, anything else a string),
    for the inlined getters' other branches; a string value is the text of the number."""
    def setup(w):
        model = ComModel(INIT_HW_SIGS, dumps=PIPE_DUMPS)
        model.install(w.m)
        model.results[("ID3D11Device", 27 * 8)] = lambda call: (call.out_object(1, "ID3D11DeviceContext"), 0)[1]
        w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device")))
        w.write(DX_VA + 0x10, struct.pack("<Q", model.new("ID3D11DeviceContext")))
        w.write(RETRY_VA, struct.pack("<i", 0))
        w.u32(INIT_HW_FLAGS, create_hr & 0xFFFFFFFF)
        w.u32(INIT_HW_FLAGS + 4, created)
        # r_fullscreen (int), r_resolution, r_fontResolution, r_multiGpu (bool), r_brightness
        text = w.alloc(str(fullscreen or 0).encode() + b"\0")
        write_dvar(w, 0x1427E7230, INIT_HW_DVARS, fullscreen is not None, fullscreen_type,
                   text if fullscreen_type == 8 else fullscreen or 0)
        write_dvar(w, 0x1427E6F88, INIT_HW_DVARS + 0x80, True, 6, 720)
        write_dvar(w, 0x1427E71D0, INIT_HW_DVARS + 0x100, True, 6, 720)
        write_dvar(w, 0x1427E7030, INIT_HW_DVARS + 0x180, multi_gpu, multi_gpu_type,
                   w.alloc(b"1\0") if multi_gpu_type == 8 else 1)
        write_dvar(w, 0x1427E7050, INIT_HW_DVARS + 0x200, True, 2, brightness)
        w.write(0x1427F1D68, struct.pack("<f", brightness))   # store_gammaBrightness
        w.u8(0x1427F1D66, 0)                                   # s_gammaNeedUpdate
        w.u32(0x14282E5C8, 1280)                               # vidConfig.displayWidth / displayHeight
        w.u32(0x14282E5CC, 720)
        w.write(0x142C3F7E8, struct.pack("<HH", 1280, 720))    # store_renderTargets[2].width / height
        w.u32(0x14282E554, windows)                            # dx.windowCount
        w.u32(0x14282E52C, 7)                                  # dx.gpuCount
        w.write(0x14283E658, struct.pack("<Q", B11_BASE + 0x7400))  # backEndData
        w.write(0x142C404F0, b"\x5A" * 0xF30)                  # gfxCmdBufInput: cleared by the function
    return setup


def _init_hw_flag(index):
    return lambda mu: struct.unpack("<I", bytes(mu.mem_read(INIT_HW_FLAGS + 4 * index, 4)))[0]


CASES.extend([
    {"name": "R_InitHardware", "ret": "bool", "builds": STORE, "imports": dict(CRIT_IMPORTS, **CRT_CONVERT_IMPORTS),
     "fakes": {"R_SetupSwapChainDesc": lambda mu: None, "R_CreateDeviceInternal": _init_hw_flag(0),
               "R_SetDefaultModeDvar": lambda mu: None, "R_UpdateWindowStyle": lambda mu: None,
               "Dvar_SetIntFromSource": lambda mu: None, "store_140215300": lambda mu: None,
               "store_140217160": lambda mu: None, "R_StoreWindowSettings": lambda mu: None,
               "R_CreateForInitOrReset": _init_hw_flag(1), "R_InitCmdBufSourceState": lambda mu: None,
               "R_InitCmdBufState": lambda mu: None, "R_SetRenderTarget": lambda mu: None,
               "Dvar_SetFloatFromSource": lambda mu: None, "R_InitScene": lambda mu: None,
               "store_14071E6E0": lambda mu: None},
     "observe": {"R_SetupSwapChainDesc": "", "R_CreateDeviceInternal": "q", "R_SetDefaultModeDvar": "",
                 "R_UpdateWindowStyle": "q", "Dvar_SetIntFromSource": "qii", "store_140215300": "",
                 "store_140217160": "", "R_StoreWindowSettings": "q", "R_CreateForInitOrReset": "",
                 "R_InitCmdBufSourceState": "qqi", "R_InitCmdBufState": "qq", "R_SetRenderTarget": "",
                 "Dvar_SetFloatFromSource": "q", "R_InitScene": "", "store_14071E6E0": ""},
     "inputs": [{"args": [init_hardware_parms(0x51000, 1, 1920, 1080)], "setup": init_hardware_setup(**kw)}
                for kw in ({}, {"create_hr": 0x80004005}, {"created": 0}, {"fullscreen": 0, "brightness": 0.9},
                           {"fullscreen": None, "multi_gpu": False, "windows": 0},
                           {"fullscreen": 1, "brightness": 1.0},
                           # the inlined Dvar_GetInt's other types, and r_multiGpu as a string
                           {"fullscreen": 1, "fullscreen_type": 1}, {"fullscreen": 2, "fullscreen_type": 2},
                           {"fullscreen": 2, "fullscreen_type": 7}, {"fullscreen": 2, "fullscreen_type": 8},
                           {"multi_gpu_type": 8})]},
])


# ---- gfx_d3d/r_init.cpp: R_CreateForInitOrReset (14071EA30), what is created once the device exists ----------------
CREATE_SIGS = {**PIPE_SIGS, ("ID3D11Device", 6 * 8): "ppp"}
CREATE_DUMPS = {**PIPE_DUMPS, ("ID3D11Device", 6 * 8): {0: 36}}
CREATE_COUNTER = B11_BASE + 0x7800     # how many images the faked Image_Register has handed out
CREATE_IMAGES = B11_BASE + 0x7900      # 33 stand-in GfxImage, 0x40 apart
CREATE_DVAR = B11_BASE + 0x7700


def create_for_init_setup(minimal=False, views=2, load=True, load_type=1, load_text=b"1", fail_at=None):
    """fail_at: the index of the CreateQuery call that fails (0 the flush query, 1-8 the fences, 9-88 the occlusion
    queries, 89-92 the last four); load / load_type: r_loadForRenderer's presence and type (8: a string)."""
    def setup(w):
        model = ComModel(CREATE_SIGS, dumps=CREATE_DUMPS)
        model.install(w.m)
        calls = {"query": 0}

        def created(index):
            return lambda call: (call.out_object(index, "ID3D11Resource"), 0)[1]

        def create_query(call):
            n = calls["query"]
            calls["query"] += 1
            if n == fail_at:
                return 0x80004005
            call.out_object(1, "ID3D11Resource")
            return 0
        model.results[("ID3D11Device", 3 * 8)] = created(2)
        model.results[("ID3D11Device", 6 * 8)] = created(2)
        model.results[("ID3D11Device", 24 * 8)] = create_query
        w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device")))
        w.write(RETRY_VA, struct.pack("<i", 0))
        w.u8(0x1427E729C, 1 if minimal else 0)                 # g_allocateMinimalResources
        w.u32(0x14444EA40, 0x100)                              # modelLightGlob.imageHeight
        w.u32(0x14444EAD8, 9)                                  # modelLightGlob.currentImage
        w.u32(0x1427E73A8, views)                              # gfxCfg.maxClientViews
        w.u32(0x14282E528, 5)                                  # dx.nextFence
        w.u32(CREATE_COUNTER, 0)
        write_dvar(w, 0x1427E7070, CREATE_DVAR, load is not None, load_type,
                   w.alloc(load_text + b"\0") if load_type == 8 else int(bool(load)))
        w.write(0x142C3E700, b"\xA5" * 0x30)                   # store_dynamicIndexBufferPool
        w.write(0x142C3EDD0, b"\xA5" * (40 * 0x38))            # s_occlusionQueries
        w.write(0x1427E7388, b"\xA5" * 0x20)                   # store_pixelCountQueries
    return setup


def _create_next_image(mu):
    n = struct.unpack("<I", bytes(mu.mem_read(CREATE_COUNTER, 4)))[0]
    mu.mem_write(CREATE_COUNTER, struct.pack("<I", n + 1))
    return CREATE_IMAGES + 0x40 * n


CASES.extend([
    {"name": "R_CreateForInitOrReset", "ret": "bool", "builds": STORE,
     "imports": dict(CRIT_IMPORTS, **CRT_CONVERT_IMPORTS),
     "fakes": {"R_InitRenderTargets": lambda mu: None, "RB_InitOcclusionQueries": lambda mu: None,
               "Com_sprintf": lambda mu: None, "Image_Register": _create_next_image,
               "R_InitRenderBuffers": lambda mu: None, "Image_AllocProg": lambda mu: CREATE_IMAGES + 0x40 * 32,
               "Store_ImageSetup": lambda mu: None, "R_InitDynamicVertexBufferState": lambda mu: None,
               "R_CreateParticleCloudBuffer": lambda mu: None, "RB_AllocOcclusionQuery": lambda mu: 0x1234,
               "RB_AllocSunFlareQueries": lambda mu: None, "RB_ResetCoronas": lambda mu: None},
     "observe": {"R_InitRenderTargets": "", "RB_InitOcclusionQueries": "", "Com_sprintf": "xissi", "Image_Register": "xi",
                 "R_InitRenderBuffers": "", "Image_AllocProg": "ibb", "Store_ImageSetup": "qiiiiiq",
                 "R_InitDynamicVertexBufferState": "qi", "R_CreateParticleCloudBuffer": "", "RB_AllocOcclusionQuery": "ixbf",
                 "RB_AllocSunFlareQueries": "q", "RB_ResetCoronas": ""},
     "inputs": [{"args": [], "setup": create_for_init_setup(**kw)}
                for kw in ({}, {"minimal": True}, {"fail_at": 0}, {"fail_at": 5}, {"fail_at": 9}, {"fail_at": 88},
                           {"fail_at": 91}, {"views": 0}, {"views": 1, "load": False}, {"load": None},
                           {"load_type": 8}, {"load_type": 8, "load_text": b"0"}, {"minimal": True, "fail_at": 8})]},
])


# ---- gfx_d3d/r_buffers.cpp: R_CreateParticleCloudBuffer (140738DA0) --------------------------------------------------
CLOUD_RAND_STATE = B11_BASE + 0x7A00   # the modelled rand()'s seed, then its mode and constant
CLOUD_DIGESTS = B11_BASE + 0x7A40      # sha256 of each buffer's initial data, written by the modelled CreateBuffer


def _cloud_rand(m, mu):
    """The CRT's rand() (seed * 214013 + 2531011, bits 16-30), or a constant: 16384 is the centre of the unit disc
    (the division by zero), 16385 / 16383 just beside it (a scale far above the clamp)."""
    seed, constant = struct.unpack("<Ii", bytes(mu.mem_read(CLOUD_RAND_STATE, 8)))
    if constant >= 0:
        mu.reg_write(X.UC_X86_REG_RAX, constant)
        return
    seed = (seed * 214013 + 2531011) & 0xFFFFFFFF
    mu.mem_write(CLOUD_RAND_STATE, struct.pack("<I", seed))
    mu.reg_write(X.UC_X86_REG_RAX, (seed >> 16) & 0x7FFF)


def _cloud_logf(m, mu):
    import math
    x = struct.unpack("<f", struct.pack("<I", mu.reg_read(X.UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
    r = float("-inf") if x == 0 else float("nan") if x < 0 or x != x else math.log(x)
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", r))[0])


def cloud_setup(seed=1, constant=-1):
    def setup(w):
        import hashlib
        model = ComModel(PIPE_SIGS, dumps=PIPE_DUMPS)
        model.install(w.m)
        created = {"n": 0}

        def create_buffer(call):
            size = struct.unpack("<I", bytes(call.mu.mem_read(call.arg(0), 4)))[0]
            data = struct.unpack("<Q", bytes(call.mu.mem_read(call.arg(1), 8)))[0]
            call.write(CLOUD_DIGESTS + 0x20 * created["n"], hashlib.sha256(bytes(call.mu.mem_read(data, size))).digest())
            created["n"] += 1
            call.out_object(2, "ID3D11Resource")
            return 0
        model.results[("ID3D11Device", 3 * 8)] = create_buffer
        w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device")))
        w.write(RETRY_VA, struct.pack("<i", 0))
        w.write(CLOUD_RAND_STATE, struct.pack("<Ii", seed, constant))
    return setup


CASES.extend([
    {"name": "R_CreateParticleCloudBuffer", "ret": "void", "builds": STORE,
     "imports": {"api-ms-win-crt-utility-l1-1-0.dll!rand": (_cloud_rand, 0),
                 "api-ms-win-crt-math-l1-1-0.dll!logf": (_cloud_logf, 1)},
     "inputs": [{"args": [], "setup": cloud_setup(**kw)}
                for kw in ({}, {"seed": 0x1234567}, {"constant": 16384}, {"constant": 16385}, {"constant": 16383},
                           {"constant": 8000})]},
])


# ---- gfx_d3d/r_init.cpp: R_CheckAndApplyVidRestart (140721060) -------------------------------------------------------
VID_DVARS = B11_BASE + 0x8000   # r_fullscreen, r_aaSamples, r_mode, r_monitor, r_previousFullscreen (0x80 each)
VID_LOG = B11_BASE + 0x8400     # the window parms each faked R_UpdateWindowStyle / R_StoreWindowSettings was given
VID_SLOTS = {"fullscreen": 0x1427E7230, "aa": 0x1427E7158, "mode": 0x1427E6F98, "monitor": 0x1427E6FF0}
VID_SIGS = {("IDXGISwapChain", 10 * 8): "ip", ("IDXGISwapChain", 14 * 8): "p"}
VID_DUMPS = {("IDXGISwapChain", 14 * 8): {0: 0x1C}}   # the DXGI_MODE_DESC ResizeTarget is given
_vid = {}


def _vid_value(mu, dtype, va):
    """A DvarValue as the comparison sees it: the string's text, or the value's bytes."""
    if dtype == 8:
        return _vid["m"].read_cstr(struct.unpack("<Q", bytes(mu.mem_read(va, 8)))[0])
    return bytes(mu.mem_read(va, 1 if dtype == 1 else 4))


def _vid_values_equal(mu):
    dtype = mu.reg_read(X.UC_X86_REG_RCX) & 0xFFFFFFFF
    return int(_vid_value(mu, dtype, mu.reg_read(X.UC_X86_REG_RDX)) == _vid_value(mu, dtype, mu.reg_read(X.UC_X86_REG_R8)))


def _vid_set_variant(mu):
    """The latched value becomes the current one (what the rest of the function then reads)."""
    _vid["m"].program_write(mu.reg_read(X.UC_X86_REG_RCX) + 0x20, bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 16)))


def _vid_set_wnd_parms(mu):
    """Window parms that depend on the dvars' current values and on how many times it was asked, so a call out of
    order shows; the hwnd is left for the function to fill."""
    _vid["parms"] += 1
    values = b"".join(bytes(mu.mem_read(VID_DVARS + 0x80 * i + 0x20, 4)) for i in range(4))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<Qi", 0x5A5A5A5A5A5A5A5A, _vid["parms"]) + bytes(4) + values + bytes(8))


def _vid_swap_chain_desc(mu):
    import hashlib
    parms = bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 0x28))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), (hashlib.sha256(parms).digest() * 3)[:0x48])


def _vid_log_parms(tag):
    def fake(mu):
        parms = bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 0x28))
        state = bytes(mu.mem_read(0x1427F2204, 4))   # dx.vidRestart, needResizeBuffers, doResizeBuffers, ignoreResize
        _vid["m"].program_write(VID_LOG + 0x30 * _vid["log"], bytes([tag]) + state + bytes(3) + parms)
        _vid["log"] += 1
    return fake


def vid_restart_setup(fullscreen=(0, 0), aa=(1, 1), mode=(3, 3), monitor=(1, 1), fullscreen_type=6, pending=True,
                      callback=True, need_resize=0):
    """Each dvar as (current, latched). fullscreen_type: r_fullscreen's type, for the inlined getter's branches
    (1 bool, 2 float, 6 and 7 integers, 8 a string holding the number)."""
    def setup(w):
        _vid.update(m=w.m, log=0, parms=0)
        model = ComModel(VID_SIGS, dumps=VID_DUMPS)
        model.install(w.m)
        for i, (name, pair) in enumerate((("fullscreen", fullscreen), ("aa", aa), ("mode", mode), ("monitor", monitor))):
            obj = VID_DVARS + 0x80 * i
            dtype = fullscreen_type if name == "fullscreen" else 6
            for offset, value in zip((0x20, 0x30), pair):
                if dtype == 8:
                    value = w.alloc(str(value).encode() + b"\0")
                if offset == 0x20:
                    write_dvar(w, VID_SLOTS[name], obj, True, dtype, value)
                elif dtype == 2:
                    w.write(obj + offset, struct.pack("<f", float(value)) + bytes(12))
                else:
                    w.write(obj + offset, struct.pack("<Q", value) + bytes(8))
        write_dvar(w, 0x1427E7280, VID_DVARS + 0x200, True, 6, 0)          # store_r_previousFullscreen
        w.u8(0x1427F2204, int(pending))                                    # dx.vidRestart
        w.u8(0x1427F2205, need_resize)                                     # dx.needResizeBuffers
        w.u8(0x1427F2207, 0)                                               # dx.ignoreResize
        w.write(0x14282E558, struct.pack("<Q", 0x11112222))                # dx.windows[0].hwnd
        w.write(0x14282E578, struct.pack("<Q", model.new("IDXGISwapChain")))  # dx.swapChain
        w.write(0x14282E530, struct.pack("<Q", 0x140215300 if callback else 0))  # dx.resolutionCallback (a faked function)
        w.write(VID_LOG, bytes(0x30 * 8))
    return setup


CASES.extend([
    {"name": "R_CheckAndApplyVidRestart", "ret": "void", "builds": STORE,
     "imports": dict(CRT_CONVERT_IMPORTS, **{"kernel32.dll!Sleep": (lambda m, mu: None, 1)}),
     "fakes": {"Dvar_ValuesEqual": _vid_values_equal, "Dvar_SetVariant": _vid_set_variant,
               "Dvar_SetIntFromSource": lambda mu: None, "R_SetWndParms": _vid_set_wnd_parms,
               "R_SetupSwapChainDesc": _vid_swap_chain_desc, "R_UpdateWindowStyle": _vid_log_parms(1),
               "R_StoreWindowSettings": _vid_log_parms(2), "R_SetFullscreenOutput": lambda mu: None,
               "R_SetDefaultModeDvar": lambda mu: None, "store_140215300": lambda mu: None},
     "observe": {"Dvar_ValuesEqual": "i", "Dvar_SetVariant": "q", "Dvar_SetIntFromSource": "qii",
                 "R_SetWndParms": "", "R_SetupSwapChainDesc": "", "R_UpdateWindowStyle": "", "R_StoreWindowSettings": "",
                 "R_SetFullscreenOutput": "", "R_SetDefaultModeDvar": "", "store_140215300": "b"},
     "inputs": [{"args": [], "setup": vid_restart_setup(**kw)} for kw in (
         {"pending": False, "fullscreen": (0, 1)},                      # nothing asked for
         {},                                                            # asked for, nothing changed
         {"callback": False},
         {"fullscreen": (0, 2)}, {"fullscreen": (1, 2)}, {"fullscreen": (1, 2), "callback": False},
         {"fullscreen": (0, 1)}, {"fullscreen": (2, 1)}, {"fullscreen": (1, 0)}, {"fullscreen": (2, 0)},
         {"fullscreen": (1, 0), "callback": False}, {"fullscreen": (0, 1), "mode": (3, 5)},
         {"fullscreen": (1, 0), "mode": (3, 5), "aa": (1, 4)},
         {"aa": (1, 4)}, {"aa": (1, 4), "need_resize": 1}, {"mode": (3, 5)}, {"mode": (3, 5), "aa": (4, 1)},
         {"monitor": (1, 2)},                                           # windowed: the window is moved
         {"monitor": (1, 2), "fullscreen": (2, 2)},
         {"monitor": (1, 2), "fullscreen": (1, 1)},                     # exclusive fullscreen: out, moved, in again
         {"monitor": (1, 2), "fullscreen": (1, 1), "aa": (1, 4)},
         {"monitor": (1, 2), "fullscreen": (1, 1), "need_resize": 1, "callback": False},
         {"monitor": (1, 2), "fullscreen": (0, 1)}, {"monitor": (1, 2), "fullscreen": (1, 0)},
         {"monitor": (1, 2), "fullscreen": (1, 2), "mode": (3, 5)},
         {"monitor": (2, 1), "fullscreen": (0, 1), "mode": (3, 5), "aa": (1, 2)},
         # r_fullscreen as the other dvar types the inlined getter handles
         *[{"fullscreen": pair, "fullscreen_type": t, "monitor": mon}
           for t in (7, 2, 8) for pair in ((1, 0), (0, 1), (1, 2), (2, 1)) for mon in ((1, 1), (1, 2))],
         *[{"fullscreen": pair, "fullscreen_type": 1, "monitor": mon}
           for pair in ((1, 0), (0, 1), (1, 1)) for mon in ((1, 1), (1, 2))],
     )]},
])


# ---- gfx_d3d/rb_query.cpp: RB_DrawOcclusionQuerySprite (140740270), RB_AllocOcclusionQuery (140740BE0) ---------------
QUERY_OBJ = B11_BASE + 0x8800        # the OcclusionQuery under test (0x38)
QUERY_VIEW = B11_BASE + 0x8900       # GfxViewParms
QUERY_SAMPLES = B11_BASE + 0x8B00    # what the faked RB_HW_ReadOcclusionQuery returns
QUERY_SIGS = {("ID3D11DeviceContext", 27 * 8): "p", ("ID3D11DeviceContext", 28 * 8): "p"}
S_OCCLUSION_QUERIES = 0x142C3EDD0


def query_sprite_setup(frame=0, valid=True, objects=(True, True), issued=(False, False), pos=(1.0, 2.0, 3.0),
                       matrix=None, size=(1280, 720), samples=100, aa=1, error=False, world=True):
    """matrix: the three rows of viewProjectionMatrix the position meets, as (x, y, unused, w) columns."""
    def setup(w):
        model = ComModel(QUERY_SIGS)
        model.install(w.m)
        w.write(DX_VA + 0x10, struct.pack("<Q", model.new("ID3D11DeviceContext")))
        queries = [model.new("ID3D11Query") if present else 0 for present in objects]
        w.write(QUERY_OBJ, struct.pack("<4B3fffii2B6xQQ", 1, int(error), int(world), int(valid), *pos, 0.25, 0.75, 0, 9,
                                       int(issued[0]), int(issued[1]), *queries))
        rows = matrix or ((0.5, 0.0, 0.0, 0.0), (0.0, 0.5, 0.0, 0.0), (0.0, 0.0, 1.0, 1.0))
        view = bytearray(0x140)
        for i, row in enumerate(rows):
            view[0x80 + 0x10 * i:0x90 + 0x10 * i] = struct.pack("<4f", *row)
        w.write(QUERY_VIEW, bytes(view))
        w.write(0x142C48320, struct.pack("<Q", QUERY_VIEW))       # gfxCmdBufSourceState.viewParms3D
        w.write(0x1427E7350, struct.pack("<i", frame))            # r_glob.backEndFrameCount
        w.write(0x14282E5C8, struct.pack("<II", *size))           # vidConfig.displayWidth / displayHeight
        w.u32(0x14282E538, aa)                                    # dx.multiSampleType
        w.write(0x1428382D8, struct.pack("<Q", B11_BASE + 0x8C00))  # store_additiveMaterial
        w.u32(QUERY_SAMPLES, samples & 0xFFFFFFFF)
    return setup


def query_alloc_setup(used):
    def setup(w):
        for i in range(40):
            w.write(S_OCCLUSION_QUERIES + 0x38 * i, bytes([int(i in used)]) + b"\x5A" * 0x27 + bytes(0x10))
    return setup


_ON = ((0.5, 0.0, 0.0, 0.0), (0.0, 0.5, 0.0, 0.0), (0.0, 0.0, 1.0, 1.0))
CASES.extend([
    {"name": "RB_DrawOcclusionQuerySprite", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "fakes": {"RB_SetTessTechnique": lambda mu: None, "RB_SetIdentity": lambda mu: None,
               "store_14073FD70": lambda mu: None, "RB_EndTessSurface": lambda mu: None,
               "RB_HW_ReadOcclusionQuery": lambda mu: struct.unpack("<I", bytes(mu.mem_read(QUERY_SAMPLES, 4)))[0]},
     "observe": {"RB_SetTessTechnique": "qb", "RB_SetIdentity": "", "store_14073FD70": "qbxxif",
                 "RB_EndTessSurface": "", "RB_HW_ReadOcclusionQuery": "q"},
     "inputs": [{"args": [QUERY_OBJ], "setup": query_sprite_setup(**kw)} for kw in (
         {"valid": False},
         # with a query object: first use, then reading it back
         {}, {"frame": 1}, {"frame": 7, "issued": (False, True), "samples": 128},
         {"issued": (True, False), "samples": 0}, {"issued": (True, False), "samples": 256},
         {"issued": (True, False), "samples": 257}, {"issued": (True, False), "samples": 600, "aa": 4},
         {"issued": (True, False), "samples": 2000, "aa": 4}, {"issued": (True, False), "samples": -1},
         {"issued": (True, False), "samples": 64, "error": True}, {"issued": (True, False), "samples": 5, "aa": 0},
         {"issued": (True, False), "samples": 0, "aa": 0}, {"error": True, "world": False},
         {"frame": 1, "objects": (True, False), "issued": (True, True)},
         # without one: the sprite's part of the screen
         {"objects": (False, False)}, {"frame": 3, "objects": (True, False)},
         {"objects": (False, True), "pos": (0.0, 0.0, 2.0)},
         {"objects": (False, True), "pos": (1.0, 1.0, -2.0)},            # behind the eye
         {"objects": (False, True), "pos": (0.0, 0.0, 0.0)},             # w is 0
         {"objects": (False, True), "pos": (float("nan"), 0.0, 1.0)},
         {"objects": (False, True), "pos": (0.0, float("inf"), 1.0)},
         {"objects": (False, True), "pos": (-3.99, -3.99, 2.0)},         # the top left corner, partly off
         {"objects": (False, True), "pos": (3.99, 3.99, 2.0)},           # the bottom right corner
         {"objects": (False, True), "pos": (-4.2, 0.0, 2.0)},            # off the left
         {"objects": (False, True), "pos": (4.2, 0.0, 2.0)}, {"objects": (False, True), "pos": (0.0, -4.2, 2.0)},
         {"objects": (False, True), "pos": (0.0, 4.2, 2.0)}, {"objects": (False, True), "pos": (1e30, 0.0, 1e-3)},
         {"objects": (False, True), "pos": (0.3333, -0.7777, 1.5), "size": (1919, 1079)},
         {"objects": (False, True), "pos": (-3.98, 1.0, 2.0), "size": (10, 10)},
         {"objects": (False, True), "pos": (0.0, 0.0, 2.0), "size": (0, 0)},
         {"frame": -3, "objects": (True, True)},                         # index -1: the padding reads as no object
     )]},
    {"name": "RB_AllocOcclusionQuery", "ret": "ushort", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [lcn, 0, world, ("f", bias)], "setup": query_alloc_setup(used)}
                for lcn, world, bias, used in ((0, 0, 0.0, ()), (1, 1, 2.5, (0,)), (3, 1, -1.0, (0, 1, 2, 5)),
                                               (2, 0, 8.0, tuple(range(39))), (0, 1, 1.0, tuple(range(40))))]},
])


# ---- rb_query.cpp: RB_InitOcclusionQueries (1407405B0); rb_corona.cpp: RB_ResetCoronas (140724F40) -------------------
def query_init_setup(inited):
    def setup(w):
        w.u8(0x1443C552E, inited)                                   # s_occlusionQueriesInited
        w.write(S_OCCLUSION_QUERIES - 0x10, b"\x5A" * (0x38 * 40 + 0x20))
    return setup


def reset_coronas_setup(views):
    def setup(w):
        w.u32(0x1427E73A8, views)                                   # gfxCfg.maxClientViews
        w.write(0x142838AF0 - 0x10, b"\x5A" * (0xF08 * 4 + 0x20))   # coronaState[4] and what is around it
    return setup


CASES.extend([
    {"name": "RB_InitOcclusionQueries", "ret": "void", "builds": STORE, "imports": CRIT_IMPORTS,
     "inputs": [{"args": [], "setup": query_init_setup(v)} for v in (0, 1)]},
    {"name": "RB_ResetCoronas", "ret": "void", "builds": STORE,
     "inputs": [{"args": [], "setup": reset_coronas_setup(v)} for v in (0, 1, 2, 4)]},
])


# ---- gfx_d3d/r_init.cpp: R_UpdateWindowStyle (1407206E0) --------------------------------------------------------------
WIN_LOG = B11_BASE + 0x8E00   # a count, then (tag, seven arguments) per user32 call


def _win_log(tag, nargs, effect=None):
    def fn(m, mu):
        sp = mu.reg_read(X.UC_X86_REG_RSP)
        args = [mu.reg_read(r) for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)]
        args += [struct.unpack("<Q", bytes(mu.mem_read(sp + 0x28 + 8 * i, 8)))[0] for i in range(3)]
        args = [a & 0xFFFFFFFF for a in args[:nargs]] + [0] * (7 - nargs)
        if effect:
            args = effect(m, mu, args)
        n = struct.unpack("<I", bytes(mu.mem_read(WIN_LOG, 4)))[0]
        m.program_write(WIN_LOG + 8 + n * 0x20, struct.pack("<8I", tag, *args))
        m.program_write(WIN_LOG, struct.pack("<I", n + 1))
        return 1
    return fn


def _win_adjust_rect(m, mu, args):
    """AdjustWindowRectEx: the frame added around the client rectangle; the rectangle's contents are logged in place
    of its address (a local)."""
    va = mu.reg_read(X.UC_X86_REG_RCX)
    left, top, right, bottom = struct.unpack("<4i", bytes(mu.mem_read(va, 16)))
    mu.mem_write(va, struct.pack("<4i", left - 8, top - 31, right + 8, bottom + 8))
    return [left & 0xFFFFFFFF, top & 0xFFFFFFFF, right & 0xFFFFFFFF, bottom & 0xFFFFFFFF] + args[1:4]


WIN_IMPORTS = {"user32.dll!AdjustWindowRectEx": (_win_log(1, 4, _win_adjust_rect), 4),
               "user32.dll!SetWindowLongA": (_win_log(2, 3), 3),
               "user32.dll!SetWindowPos": (_win_log(3, 7), 7)}


def window_style_setup(mode, dtype=6, enabled=True, x=100, y=50, width=1280, height=720):
    def setup(w):
        text = w.alloc(str(mode).encode() + b"\0")
        write_dvar(w, 0x1427E7230, VID_DVARS, enabled, dtype, text if dtype == 8 else mode)
        w.write(QUERY_OBJ, struct.pack("<QiB3xiiiiii", 0x11112222, 60, int(mode == 1), x, y, width, height, width, height))
        w.write(WIN_LOG, bytes(0x100))
    return setup


CASES.extend([
    {"name": "R_UpdateWindowStyle", "ret": "void", "builds": STORE, "imports": dict(CRT_CONVERT_IMPORTS, **WIN_IMPORTS),
     "inputs": [{"args": [QUERY_OBJ], "setup": window_style_setup(**kw)} for kw in (
         {"mode": 0}, {"mode": 1}, {"mode": 2}, {"mode": 0, "enabled": False}, {"mode": 0, "x": -300, "y": -20},
         {"mode": 2, "x": 1920, "y": 0, "width": 2560, "height": 1440}, {"mode": 3},
         *[{"mode": mode, "dtype": t} for t in (7, 2, 8) for mode in (0, 1, 2)], {"mode": 0, "dtype": 1},
         {"mode": 1, "dtype": 1})]},
])


# ---- gfx_d3d/r_scene.cpp: R_InitScene (14070C5A0) ---------------------------------------------------------------------
def init_scene_setup(w):
    w.write(0x14266D500 + 0xDE6F0, b"\x5A" * 0x10)       # around scene.invalidateShadowableLightCache
    w.write(0x14266D500 + 0xDFD00, b"\x5A" * 0x340)      # cachedVisibleLightCounts .. the first fxDrawSurfsLight


CASES.extend([
    {"name": "R_InitScene", "ret": "void", "builds": STORE, "inputs": [{"args": [], "setup": init_scene_setup}]},
])


# ---- gfx_d3d/rb_postfx.cpp: RB_CreateVisionLut (14075BE80) ------------------------------------------------------------
LUT_SIGS = {("ID3D11DeviceContext", 50 * 8): "pp"}
LUT_DUMPS = {("ID3D11DeviceContext", 50 * 8): {1: 16}}   # ClearRenderTargetView's colour
LUT_VIEW = B11_BASE + 0x9000        # the GfxViewInfo (0xC70)
SOURCE_STATE = 0x142C46840          # gfxCmdBufSourceState


def _lut_material(w, height):
    """A Material whose first texture is an image of that height."""
    image = bytearray(0x40)
    image[0x18:0x1C] = struct.pack("<HH", 64, height)
    table = bytearray(0x18)
    table[0x10:0x18] = struct.pack("<Q", w.alloc(bytes(image)))
    material = bytearray(0x80)
    material[0x68:0x70] = struct.pack("<Q", w.alloc(bytes(table)))
    return w.alloc(bytes(material))


def vision_lut_setup(world_lut=True, height=32 * 8, lut=0, lut_type=6, lut_dvar=True, luts=(2, 5), script=-1,
                     weights=(0.25, 0.75, 0.0, 0.0), softclip=0.5, softclip_type=2, softclip_dvar=True, gpus=1,
                     cleared=0, const120=(0.0, 0.0, 0.0, 1.0), const85=(0.0, 0.0, 1.0, 1.0)):
    def setup(w):
        model = ComModel(LUT_SIGS, dumps=LUT_DUMPS)
        model.install(w.m)
        world = bytearray(0x5C0)
        if world_lut:
            world[0x5A8:0x5B0] = struct.pack("<Q", _lut_material(w, height))
        w.write(0x1428383F8, struct.pack("<Q", w.alloc(bytes(world))))                  # store_world
        w.write(0x142838628, struct.pack("<Q", _lut_material(w, 32 * 4)))               # store_createLut2dvMaterial
        text = w.alloc(str(lut).encode() + b"\0")
        write_dvar(w, 0x1427E6FB0, VID_DVARS, lut_dvar, lut_type, text if lut_type == 8 else lut)        # vc_LUT
        text = w.alloc(str(softclip).encode() + b"\0")
        write_dvar(w, 0x1427E6FE8, VID_DVARS + 0x80, softclip_dvar, softclip_type,
                   text if softclip_type == 8 else softclip)                             # exp_softclip
        post = bytearray(0x120)
        post[0x108:0x10C] = struct.pack("<HH", luts[0] & 0xFFFF, luts[1] & 0xFFFF)
        post[0x110:0x120] = struct.pack("<4f", *weights)
        view = bytearray(0xC70)
        view[0x780:0x788] = struct.pack("<Q", w.alloc(bytes(post)))
        view[0xC5E:0xC60] = struct.pack("<h", script)
        w.write(LUT_VIEW, bytes(view))
        for index, value in ((120, const120), (121, (9.0, 9.0, 9.0, 9.0)), (122, (9.0, 9.0, 9.0, 9.0)), (85, const85)):
            w.write(SOURCE_STATE + 0x800 + 16 * index, struct.pack("<4f", *value))
            w.write(SOURCE_STATE + 0x18C0 + 2 * index, struct.pack("<H", 0x100 + index))
        w.write(SOURCE_STATE + 0x1B50, struct.pack("<B3xii", 7, 11, 22))                 # viewportBehavior, target size
        state = bytearray(0x100)
        state[0xD0:0xD8] = struct.pack("<Q", model.new("ID3D11DeviceContext"))           # state->prim.device
        w.write(0x14091DEF0, struct.pack("<QQ", SOURCE_STATE, w.alloc(bytes(state))))    # gfxCmdBufContext
        w.write(0x142C3FD30, struct.pack("<QQQHHI", 0x1111, 0x2222, 0x3333, 512, 16, cleared))  # store_renderTargets[45]
        w.u32(0x14282E52C, gpus)                                                         # dx.gpuCount
    return setup


CASES.extend([
    {"name": "RB_CreateVisionLut", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "fakes": {"RB_SetVisionSetColorCorrection": lambda mu: None, "R_SetRenderTarget": lambda mu: None,
               "RB_FullScreenColoredFilter": lambda mu: None, "Dvar_SetIntFromSource": lambda mu: None},
     "observe": {"RB_SetVisionSetColorCorrection": "q", "R_SetRenderTarget": "xb",
                 "RB_FullScreenColoredFilter": "qi", "Dvar_SetIntFromSource": "qii"},
     "inputs": [{"args": [LUT_VIEW], "setup": vision_lut_setup(**kw)} for kw in (
         {}, {"world_lut": False}, {"luts": (0, 0)}, {"luts": (7, 7)}, {"luts": (8, 3)}, {"luts": (3, 9)},
         {"luts": (0xFFFF, 0xFFFF)}, {"script": 4}, {"script": 0}, {"script": 100}, {"height": 0}, {"height": 31},
         {"height": 32}, {"height": 0xFFFF, "luts": (2000, 2046)},
         {"lut": 3}, {"lut": 8}, {"lut": 9}, {"lut": 200}, {"lut": -3}, {"lut": -3, "const120": (1.0, 0.0, 0.0, 1.0)},
         {"lut": -3, "const120": (0.0, 2.0, 0.0, 1.0)}, {"lut": -3, "const120": (0.0, 0.0, 3.0, 1.0)},
         {"lut": -3, "const120": (0.0, 0.0, 0.0, 0.0)}, {"lut": -3, "const120": (float("nan"), 0.0, 0.0, 1.0)},
         {"lut": -200}, {"lut": -0x80000000}, {"lut": 1, "lut_type": 1}, {"lut": 2.5, "lut_type": 2},
         {"lut": 4, "lut_type": 8}, {"lut": 0, "lut_type": 8}, {"lut": 5, "lut_type": 7}, {"lut_dvar": False},
         {"gpus": 2}, {"gpus": 2, "cleared": 1}, {"gpus": 4, "cleared": 0x100},
         {"const85": (1.0, 0.0, 1.0, 1.0)}, {"const85": (0.0, 1.0, 1.0, 1.0)}, {"const85": (0.0, 0.0, 0.0, 1.0)},
         {"const85": (0.0, 0.0, 1.0, 0.0)}, {"const85": (0.0, float("nan"), 1.0, 1.0)},
         {"softclip": 0.0}, {"softclip": 1.0}, {"softclip": 0.0001}, {"softclip": -2.0}, {"softclip": float("nan")},
         {"softclip": 3, "softclip_type": 6}, {"softclip": 0.25, "softclip_type": 8}, {"softclip_dvar": False},
         # the constants already hold the soft-clip values for 0.5: nothing is rewritten
         {"const120": (-2.885390043258667, 1.4426950216293335, 0.5, 0.5)},
         {"const120": (-2.885390043258667, 1.0, 0.5, 0.5)}, {"const120": (-2.885390043258667, 1.4426950216293335, 0.25, 0.5)},
         {"const120": (-2.885390043258667, 1.4426950216293335, 0.5, 0.75)},
     )]},
])


# ---- gfx_d3d/rb_postfx.cpp: RB_DepthOfFieldHQ (140760FA0) -------------------------------------------------------------
RENDER_TARGETS = 0x142C3F790        # store_renderTargets (0x20 each)


def _dof_equation(mu):
    """RB_GetSceneDepthOfFieldEquation: an equation made of its float arguments' bits, so each is checked."""
    sp = mu.reg_read(X.UC_X86_REG_RSP)
    out, z_near = struct.unpack("<QI4x", bytes(mu.mem_read(sp + 0x28, 16)))
    a, b, c, d = (mu.reg_read(r) & 0xFFFFFFFF for r in XMM_ARGS)
    mu.mem_write(out, struct.pack("<4I", a ^ (b >> 1), c, d, z_near))


XMM_ARGS = (X.UC_X86_REG_XMM0, X.UC_X86_REG_XMM1, X.UC_X86_REG_XMM2, X.UC_X86_REG_XMM3)
DOF_DIRTY = B11_BASE + 0x8F00       # set: the faked filter leaves code constant 85 changed, as a real draw can


def _dof_filter(mu):
    if mu.mem_read(DOF_DIRTY, 1)[0]:
        mu.mem_write(SOURCE_STATE + 0x800 + 16 * 85, struct.pack("<4f", 2.0, 2.0, 2.0, 2.0))


def dof_hq_setup(dof=(5.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8), z_near=4.0, size=(1280, 720), txaa=0,
                 txaa_type=1, txaa_dvar=True, gpus=1, cleared=(), const85=(0.0, 0.0, 1.0, 1.0), flags=0xFFFFFFFF,
                 dirty=0):
    """dof: viewModelStart, viewModelEnd, nearStart, nearEnd, farStart, farEnd, nearBlur, farBlur.
    cleared: the render targets whose multi-GPU clear has already been done."""
    def setup(w):
        model = ComModel(LUT_SIGS, dumps=LUT_DUMPS)
        model.install(w.m)
        post = bytearray(0x120)
        post[0:0x20] = struct.pack("<8f", *dof)
        view = bytearray(0xC70)
        view[0x138:0x13C] = struct.pack("<f", z_near)
        view[0x780:0x788] = struct.pack("<Q", w.alloc(bytes(post)))
        view[0x7C0:0x7C4] = struct.pack("<I", flags)
        w.write(LUT_VIEW, bytes(view))
        for target in range(36):
            width = size[0] >> max(0, target - 28) if target >= 28 else 640 + target
            height = size[1] >> max(0, target - 28) if target >= 28 else 360 + target
            w.write(RENDER_TARGETS + 0x20 * target, struct.pack("<QQQHHI", 0x7000 + target, 0x8000 + target,
                                                                 0x9000 + target, width & 0xFFFF, height & 0xFFFF,
                                                                 int(target in cleared)))
        text = w.alloc(str(txaa).encode() + b"\0")
        write_dvar(w, 0x1427E7188, VID_DVARS, txaa_dvar, txaa_type, text if txaa_type == 8 else txaa)   # r_txaa
        for index in (85, 107, 120, 121, 122):
            value = const85 if index == 85 else (9.0, 9.0, 9.0, 9.0)
            w.write(SOURCE_STATE + 0x800 + 16 * index, struct.pack("<4f", *value))
            w.write(SOURCE_STATE + 0x18C0 + 2 * index, struct.pack("<H", 0x100 + index))
        for index in (10, 28, 29, 30):
            w.write(SOURCE_STATE + 0x1530 + 8 * index, struct.pack("<Q", 0x5A00 + index))   # input.codeImages
        w.u8(SOURCE_STATE + 0x16E8 + 28, 0x11)                                              # codeImageSamplerStates[28]
        w.write(SOURCE_STATE + 0x1B50, struct.pack("<B3xii", 7, 11, 22))
        state = bytearray(0x100)
        state[0xD0:0xD8] = struct.pack("<Q", model.new("ID3D11DeviceContext"))
        w.write(0x14091DEF0, struct.pack("<QQ", SOURCE_STATE, w.alloc(bytes(state))))       # gfxCmdBufContext
        for i, name in enumerate(("downsample", "blur", "final", "final_extra")):
            w.write((0x142838448, 0x142838458, 0x142838460, 0x142838468)[i], struct.pack("<Q", 0x6000 + 0x10 * i))
        w.u32(0x14282E52C, gpus)                                                            # dx.gpuCount
        w.u8(DOF_DIRTY, dirty)
    return setup


CASES.extend([
    {"name": "RB_DepthOfFieldHQ", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "fakes": {"RB_GetSceneDepthOfFieldEquation": _dof_equation, "R_Resolve": lambda mu: None,
               "R_SetRenderTarget": lambda mu: None, "RB_FullScreenColoredFilter": _dof_filter},
     "observe": {"RB_GetSceneDepthOfFieldEquation": "", "R_Resolve": "xq", "R_SetRenderTarget": "xb",
                 "RB_FullScreenColoredFilter": "qi"},
     "inputs": [{"args": [LUT_VIEW, quality], "setup": dof_hq_setup(**kw)} for quality, kw in (
         (1, {}), (0, {}), (2, {"flags": 0x40}), (1, {"flags": 0}),
         # the view model's range: start below 0.1, end not past the start, equal, NaNs
         (1, {"dof": (0.05, 30.0, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8)}),
         (1, {"dof": (0.05, 0.08, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8)}),
         (1, {"dof": (0.1, 0.1, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8)}),
         (1, {"dof": (40.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8)}),
         (1, {"dof": (float("nan"), 30.0, 1.0, 2.0, 3.0, 4.0, 6.0, 1.8)}),
         (1, {"dof": (5.0, float("nan"), 1.0, 2.0, 3.0, 4.0, 6.0, 1.8)}),
         (1, {"dof": (0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0)}),
         # blur radii at, under and over the 16 pixel cap, and NaN
         (0, {"dof": (5.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, 100.0, 50.0)}),
         (0, {"dof": (5.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, 10.666667, 10.7)}),
         (0, {"dof": (5.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, float("nan"), -3.0)}),
         (0, {"size": (3840, 2160)}), (0, {"size": (640, 360)}), (0, {"size": (1, 1)}), (0, {"size": (0, 0)}),
         (0, {"size": (0xFFFF, 0xFFFF)}), (1, {"z_near": 0.0}),
         # r_txaa on: no resolve
         (1, {"txaa": 1}), (1, {"txaa_dvar": False}), (1, {"txaa": 1, "txaa_type": 8}), (1, {"txaa": 0, "txaa_type": 8}),
         (1, {"txaa": 3, "txaa_type": 6}),
         # more than one GPU: the clears
         (1, {"gpus": 2}), (1, {"gpus": 2, "cleared": (30,)}), (1, {"gpus": 2, "cleared": (35,)}),
         (1, {"gpus": 2, "cleared": (30, 35)}), (1, {"gpus": 2, "cleared": (31, 32, 33)}), (1, {"gpus": 1, "cleared": ()}),
         (1, {"const85": (1.0, 0.0, 1.0, 1.0)}), (1, {"const85": (0.0, 0.0, 1.0, 0.5)}),
         (1, {"dirty": 1}), (0, {"dirty": 1, "gpus": 2}),
     )]},
])


# ---- gfx_d3d/rb_postfx.cpp: RB_SSAO (14075D000) -----------------------------------------------------------------------
CMD_BUF_STATE = 0x142C41420         # gfxCmdBufState
SSAO_DVARS = {"on": 0x1427E6FA0, "bias": 0x1427E7190, "radius": 0x1427E6F70, "scale": 0x1427E6FD0,
              "intensity": 0x1427E7090}


def ssao_setup(on=1, on_type=1, floats=(0.01, 0.6, 1.0, 1.5), float_type=2, missing=(), gpus=1, cleared=(),
               bound=53, bound_view=True, scene_target=2, projection=(1.2, 0.0, 0.1, 0.0, 0.0, 2.1, -0.2, 0.0),
               z_near=4.0, dirty=0, const85=(0.0, 0.0, 1.0, 1.0)):
    """floats: r_ssaoBias, r_ssaoRadius, r_ssaoScale, r_ssaoIntensity. missing: the dvars that are not registered.
    bound: gfxCmdBufState.renderTargetId when the occlusion target is cleared. projection: rows 0 and 1."""
    def setup(w):
        model = ComModel(LUT_SIGS, dumps=LUT_DUMPS)
        model.install(w.m)
        view = bytearray(0xC70)
        view[0x40:0x60] = struct.pack("<8f", *projection)
        view[0x138:0x13C] = struct.pack("<f", z_near)
        view[0x7B4] = scene_target
        w.write(LUT_VIEW, bytes(view))
        for target in range(56):
            w.write(RENDER_TARGETS + 0x20 * target,
                    struct.pack("<QQQHHI", 0x7000 + target, 0 if target == bound and not bound_view else 0x8000 + target,
                                0x9000 + target, 320 + 3 * target, 200 + target, int(target in cleared)))
        text = w.alloc(str(on).encode() + b"\0")
        write_dvar(w, SSAO_DVARS["on"], VID_DVARS, "on" not in missing, on_type, text if on_type == 8 else on)
        for i, name in enumerate(("bias", "radius", "scale", "intensity")):
            value = floats[i]
            if float_type == 8:
                value = w.alloc(str(value).encode() + b"\0")
            elif float_type == 6:
                value = int(value * 10)
            write_dvar(w, SSAO_DVARS[name], VID_DVARS + 0x80 * (i + 1), name not in missing, float_type, value)
        for index in (85, 107, 108):
            value = const85 if index == 85 else (9.0, 9.0, 9.0, 9.0)
            w.write(SOURCE_STATE + 0x800 + 16 * index, struct.pack("<4f", *value))
            w.write(SOURCE_STATE + 0x18C0 + 2 * index, struct.pack("<H", 0x100 + index))
        for index in (10, 13):
            w.write(SOURCE_STATE + 0x1530 + 8 * index, struct.pack("<Q", 0x5A00 + index))   # input.codeImages
        w.u8(SOURCE_STATE + 0x16E8 + 13, 0x11)                                              # codeImageSamplerStates[13]
        w.write(SOURCE_STATE + 0x1B50, struct.pack("<B3xii", 7, 11, 22))
        w.write(CMD_BUF_STATE + 0xD0, struct.pack("<Q", model.new("ID3D11DeviceContext")))  # gfxCmdBufState.prim.device
        w.u8(CMD_BUF_STATE + 0x5404, bound)                                                 # renderTargetId
        w.write(0x14091DEF0, struct.pack("<QQ", SOURCE_STATE, CMD_BUF_STATE))               # gfxCmdBufContext
        for i in range(5):                                                                  # ssao_ao .. reconstruct
            w.write(0x1428383B0 + 8 * i, struct.pack("<Q", 0x6100 + 0x10 * i))
        w.u32(0x14282E52C, gpus)
        w.u8(DOF_DIRTY, dirty)
    return setup


CASES.extend([
    {"name": "RB_SSAO", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "fakes": {"R_Resolve": lambda mu: None, "R_SetRenderTarget": lambda mu: None,
               "RB_FullScreenColoredFilter": _dof_filter},
     "observe": {"R_Resolve": "xq", "R_SetRenderTarget": "xb", "RB_FullScreenColoredFilter": "qi"},
     "inputs": [{"args": [LUT_VIEW], "setup": ssao_setup(**kw)} for kw in (
         {}, {"on": 0}, {"missing": ("on",)}, {"on": 1, "on_type": 8}, {"on": 0, "on_type": 8}, {"on": 2, "on_type": 6},
         {"float_type": 6}, {"float_type": 8}, {"missing": ("bias",)}, {"missing": ("radius",)},
         {"missing": ("scale",)}, {"missing": ("intensity",)}, {"missing": ("bias", "radius", "scale", "intensity")},
         {"floats": (-0.5, 0.0, 100.0, float("nan"))},
         {"gpus": 2}, {"gpus": 2, "cleared": (47,)}, {"gpus": 2, "cleared": (48, 50, 52)}, {"gpus": 2, "cleared": (54,)},
         {"gpus": 3, "cleared": tuple(range(47, 55))}, {"cleared": (47, 54)},
         {"bound": 2}, {"bound": 53, "bound_view": False}, {"bound": 0, "bound_view": False}, {"bound": 55},
         {"scene_target": 3}, {"scene_target": 16}, {"scene_target": 1},
         {"projection": (0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0)},
         {"projection": (-1.0, 5.0, 1.0, 7.0, 9.0, 0.5, -1.0, 11.0)},
         {"projection": (float("inf"), 0.0, 0.0, 0.0, 0.0, float("nan"), 0.0, 0.0)},
         {"z_near": 0.0}, {"dirty": 1}, {"dirty": 1, "gpus": 2}, {"const85": (0.5, 0.0, 1.0, 1.0)},
     )]},
])


# ---- gfx_d3d/rb_postfx.cpp: RB_DepthOfFieldFX (140760950), RB_DofBiasPow (1407608C0) ----------------------------------
def _f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def _bits(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def _dof_bias_pow(mu):
    """RB_DofBiasPow faked: a float that depends on the argument, so each call's argument is checked."""
    x = struct.unpack("<f", struct.pack("<I", mu.reg_read(X.UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
    return _f32(_f32(x * 0.75) + 0.125)


def _dof_fx_constants(dof, z_near, scene_height):
    """What the pass leaves in code constants 19 to 23 (as bit patterns), with the fakes above."""
    vm_start, vm_end, near_start, near_end, far_start, far_end, near_blur, far_blur = (_f32(v) for v in dof)
    if not vm_end > (vm_start if vm_start >= _f32(0.1) else _f32(0.1)):
        vm_end, vm_start = _f32(0.05), 0.0
    pow_ = lambda x: _f32(_f32(_f32(x) * 0.75) + 0.125)
    pixel = _f32(1.0 / scene_height)
    near = pow_(_f32(_f32(pixel * 672.0) / near_blur))
    far = pow_(_f32(1728.0 / _f32(scene_height * near_blur)))
    far_slope = _f32(1.0 / _f32(1.0 - far))
    mid_slope = _f32(1.0 / _f32(far - near))
    return {
        20: (_bits(near_start) ^ (_bits(near_end) >> 1), _bits(far_start), _bits(far_end), _bits(z_near)),
        19: tuple(_bits(v) for v in (_f32(_f32(1.0 / 640.0) / _f32(vm_start - vm_end)), 0.984375,
                                     _f32(vm_end / _f32(vm_end - vm_start)), pow_(_f32(far_blur / near_blur)))),
        23: tuple(_bits(v) for v in (0.0, pixel, 0.0, 0.0)),
        21: tuple(_bits(v) for v in (_f32(-1.0 / near), -mid_slope, -far_slope, far_slope)),
        22: tuple(_bits(v) for v in (1.0, _f32(mid_slope * far), far_slope, _f32(far / _f32(far - 1.0)))),
    }


def dof_fx_setup(dof=(5.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8), z_near=4.0, scene_height=720, preset=(),
                 spoil=None, gpus=1, cleared=(), dirty=0, const85=(0.0, 0.0, 1.0, 1.0)):
    """preset: the constants that already hold what the pass computes; spoil: (constant, component) of a preset one
    that differs after all."""
    def setup(w):
        model = ComModel(LUT_SIGS, dumps=LUT_DUMPS)
        model.install(w.m)
        post = bytearray(0x120)
        post[0:0x20] = struct.pack("<8f", *dof)
        view = bytearray(0xC70)
        view[0x138:0x13C] = struct.pack("<f", z_near)
        view[0x780:0x788] = struct.pack("<Q", w.alloc(bytes(post)))
        w.write(LUT_VIEW, bytes(view))
        for target in range(16):
            w.write(RENDER_TARGETS + 0x20 * target, struct.pack("<QQQHHI", 0x7000 + target, 0x8000 + target,
                                                                 0x9000 + target, 640 + target, 360 + target,
                                                                 int(target in cleared)))
        w.u32(0x14282E5C4, scene_height)                                                    # vidConfig.sceneHeight
        expected = _dof_fx_constants(dof, z_near, scene_height) if preset else {}
        for index in (19, 20, 21, 22, 23, 85):
            if index == 85:
                value = struct.pack("<4f", *const85)
            elif index in preset and index in expected:
                words = list(expected[index])
                if spoil and spoil[0] == index:
                    words[spoil[1]] ^= 0x00400000
                value = struct.pack("<4I", *words)
            else:
                value = struct.pack("<4f", 9.0, 9.0, 9.0, 9.0)
            w.write(SOURCE_STATE + 0x800 + 16 * index, value)
            w.write(SOURCE_STATE + 0x18C0 + 2 * index, struct.pack("<H", 0x100 + index))
        w.write(SOURCE_STATE + 0x1530 + 8 * 8, struct.pack("<Q", 0x5A08))                   # input.codeImages[8]
        w.write(SOURCE_STATE + 0x1B50, struct.pack("<B3xii", 7, 11, 22))
        state = bytearray(0x100)
        state[0xD0:0xD8] = struct.pack("<Q", model.new("ID3D11DeviceContext"))
        w.write(0x14091DEF0, struct.pack("<QQ", SOURCE_STATE, w.alloc(bytes(state))))       # gfxCmdBufContext
        for i in range(4):                                                                  # dof_downsample .. postfx_dof
            w.write(0x142838418 + 8 * i, struct.pack("<Q", 0x6200 + 0x10 * i))
        w.u32(0x14282E52C, gpus)
        w.u8(DOF_DIRTY, dirty)
    return setup


def dof_bias_setup(bias, dtype=2, enabled=True):
    def setup(w):
        value = w.alloc(str(bias).encode() + b"\0") if dtype == 8 else bias
        write_dvar(w, 0x1427E6E70, VID_DVARS, enabled, dtype, value)                        # r_dof_bias
    return setup


_ALL = (19, 20, 21, 22, 23)
CASES.extend([
    {"name": "RB_DepthOfFieldFX", "ret": "void", "builds": STORE,
     "fakes": {"RB_GetSceneDepthOfFieldEquation": _dof_equation, "RB_DofBiasPow": _dof_bias_pow,
               "R_SetRenderTarget": lambda mu: None, "RB_FullScreenColoredFilter": _dof_filter,
               "RB_GaussianFilterImage": lambda mu: None},
     "observe": {"RB_GetSceneDepthOfFieldEquation": "", "RB_DofBiasPow": "f", "R_SetRenderTarget": "xb",
                 "RB_FullScreenColoredFilter": "qi", "RB_GaussianFilterImage": "fb"},
     "inputs": [{"args": [LUT_VIEW], "setup": dof_fx_setup(**kw)} for kw in (
         {}, {"preset": _ALL},
         *[{"preset": _ALL, "spoil": (index, component)} for index in _ALL for component in range(4)],
         {"dof": (0.05, 30.0, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8)},
         {"dof": (0.05, 0.08, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8), "preset": _ALL},
         {"dof": (40.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, 6.0, 1.8)},
         {"dof": (float("nan"), 30.0, 1.0, 2.0, 3.0, 4.0, 6.0, 1.8)},
         {"dof": (5.0, float("nan"), 1.0, 2.0, 3.0, 4.0, 6.0, 1.8)},
         {"dof": (5.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, 0.0, 1.8)},        # no near blur: divisions by zero
         {"dof": (5.0, 30.0, 10.0, 60.0, 1000.0, 7000.0, 4.0, 0.0)},
         {"scene_height": 0}, {"scene_height": 2160}, {"scene_height": 0x80000000}, {"scene_height": 0xFFFFFFFF},
         {"z_near": 0.0},
         {"gpus": 2}, {"gpus": 2, "cleared": (14,)}, {"gpus": 2, "cleared": (9,)}, {"gpus": 2, "cleared": (9, 14)},
         {"dirty": 1}, {"dirty": 1, "gpus": 2}, {"const85": (0.0, 3.0, 1.0, 1.0)},
     )]},
    {"name": "RB_DofBiasPow", "ret": "float", "builds": STORE, "imports": dict(CRT_CONVERT_IMPORTS, **B11_GAMMA_IMPORTS),
     "inputs": [{"args": [("f", x)], "setup": dof_bias_setup(**kw)} for x, kw in (
         (0.5, {"bias": 2.0}), (2.0, {"bias": 0.5}), (0.25, {"bias": 3, "dtype": 6}), (0.25, {"bias": 1.5, "dtype": 8}),
         (3.0, {"bias": 0.0, "enabled": False}), (0.0, {"bias": 0.0}), (-2.0, {"bias": 0.5}),
         (float("nan"), {"bias": 1.0}), (float("inf"), {"bias": -1.0}))]},
])


# ---- gfx_d3d/r_rendertarget.cpp: R_InitRenderTargets (140752AA0) ------------------------------------------------------
INIT_RT_SIGS = dict(IMG_SIGS)
INIT_RT_SIGS.update({("IDXGISwapChain", 9 * 8): "ipp", ("ID3D11View", 1 * 8): "", ("ID3D11View", 2 * 8): ""})
INIT_RT_DUMPS = {k: v for k, v in IMG_DUMPS.items() if k != ("ID3D11Device", 9 * 8)}   # the back buffer's view has no desc
INIT_RT_DUMPS[("ID3D11Device", 10 * 8)] = {1: 24}
INIT_RT_IMAGE = B11_BASE + 0x9D00      # what the faked Image_AllocProg returns


def init_render_targets_setup(minimal=0, display=(1920, 1080), scene=(1280, 720), sun=(1, 6), spot=(0, 6),
                              stereo=True, scene_views=(True, True), resolve_views=(True, True), dimension=4,
                              ui3d=(0, 1), extra_cam=(1, False)):
    """sun / spot: (value, dvar type), None for a missing dvar. scene_views / resolve_views: whether targets 4 and 7
    have a colour and a depth view. dimension: the scene view's D3D11_RTV_DIMENSION. ui3d: (target 17's width,
    g_ui3dStatus.initialized). extra_cam: (enabled, target 19 already has an image)."""
    def setup(w):
        model = ComModel(INIT_RT_SIGS, dumps=INIT_RT_DUMPS)
        model.install(w.m)
        w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device")))
        w.write(DX_VA + 0x58, struct.pack("<Q", 0x5555 if stereo else 0))                 # dx.nvStereoHandle
        w.write(0x14282E578, struct.pack("<Q", model.new("IDXGISwapChain")))              # dx.swapChain
        w.write(0x14282E540, struct.pack("<HH", 0x5A5A, 0x5A5A))                          # the shadow partitions
        w.write(0x14282E560, b"\x5A" * 16)                                                # dx.windows[0].swapChain, view
        w.write(0x14282E580, b"\x5A" * 8)                                                 # dx.backBuffer
        w.write(RETRY_VA, struct.pack("<i", 0))
        w.u8(0x1427E729C, minimal)                                                        # g_allocateMinimalResources
        w.write(0x14282E5C0, struct.pack("<4I", scene[0], scene[1], display[0], display[1]))  # vidConfig sizes
        for i, (slot, value) in enumerate(((0x1427E6C78, sun), (0x1427E6F80, spot))):
            if value is None:
                write_dvar(w, slot, VID_DVARS + 0x80 * i, False)
            else:
                text = w.alloc(str(value[0]).encode() + b"\0")
                write_dvar(w, slot, VID_DVARS + 0x80 * i, True, value[1], text if value[1] == 8 else value[0])
        for target in range(59):
            w.write(RENDER_TARGETS + 0x20 * target, struct.pack("<QQQHHI", 0x7000 + target, 0x8000 + target,
                                                                 0x9000 + target, 100 + target, 200 + target, target))
        for target, views in ((4, scene_views), (7, resolve_views)):
            w.write(RENDER_TARGETS + 0x20 * target + 8,
                    struct.pack("<QQ", *(model.new("ID3D11View") if present else 0 for present in views)))
        w.write(RENDER_TARGETS + 0x20 * 17 + 0x18, struct.pack("<H", ui3d[0]))
        w.write(RENDER_TARGETS + 0x20 * 19, struct.pack("<Q", 0x7013 if extra_cam[1] else 0))
        w.write(0x1430443F8, struct.pack("<BB2xiiiB3xf", ui3d[1], 0, 512, 256, 3, 1, 2.0))  # g_ui3dStatus
        w.write(0x142C40090, struct.pack("<B3x4Ii", extra_cam[0], 640, 360, 320, 180, 2))   # store_extraCamSettings
        w.write(INIT_RT_IMAGE, b"\x5A" * 0x40)
        model.results[("IDXGISwapChain", 9 * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), 0)[1]
        for slot in (5,):
            model.results[("ID3D11Device", slot * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), 0)[1]
        for slot in (7, 9, 10):
            model.results[("ID3D11Device", slot * 8)] = lambda call: (call.out_object(2, "ID3D11View"), 0)[1]
        model.results[("ID3D11View", 7 * 8)] = lambda call: (call.out_object(0, "ID3D11Resource"), 0)[1]
        model.results[("ID3D11View", 8 * 8)] = lambda call: (call.write(call.arg(0), struct.pack("<5I", 0x1C, dimension, 0, 0, 0)), 0)[1]
    return setup


_INIT_RT_FAKES = ("R_InitSizedRenderTargetImage", "R_CreateDepthReadImage", "R_ShareRenderTargetMip",
                  "Store_ImageSetupRenderTarget", "Store_ImageTrackMemory", "NvAPI_Stereo_SetSurfaceCreationMode",
                  "R_InitUI3DRenderTarget", "R_InitExtraCamRenderTargets")
CASES.extend([
    {"name": "R_InitRenderTargets", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "fakes": dict({name: (lambda mu: None) for name in _INIT_RT_FAKES}, Image_AllocProg=lambda mu: INIT_RT_IMAGE),
     "observe": {"R_InitSizedRenderTargetImage": "ixiixqb", "R_CreateDepthReadImage": "iq",
                 "R_ShareRenderTargetMip": "iqqii", "Store_ImageSetupRenderTarget": "iiiiiq",
                 "Store_ImageTrackMemory": "qiiiii", "NvAPI_Stereo_SetSurfaceCreationMode": "qi",
                 "Image_AllocProg": "ibb", "R_InitUI3DRenderTarget": "iixb", "R_InitExtraCamRenderTargets": "iiiii"},
     "inputs": [{"args": [], "setup": init_render_targets_setup(**kw)} for kw in (
         {}, {"minimal": 1}, {"stereo": False},
         {"scene_views": (True, False)}, {"resolve_views": (False, True)}, {"resolve_views": (True, False)},
         {"resolve_views": (False, False), "scene_views": (True, False)},
         {"dimension": 6}, {"dimension": 5}, {"dimension": 0},
         {"sun": (0, 6), "spot": (2, 6)}, {"sun": (3, 7), "spot": (5, 7)}, {"sun": (6, 6), "spot": (7, 6)},
         {"sun": (16, 6), "spot": (37, 6)}, {"sun": (-1, 6), "spot": (-30, 6)}, {"sun": None, "spot": None},
         {"sun": (1, 1), "spot": (0, 1)}, {"sun": (2.5, 2), "spot": (1.5, 2)}, {"sun": (2, 8), "spot": (1, 8)},
         {"scene": (1920, 1080)}, {"scene": (1024, 768)}, {"scene": (3440, 1440)}, {"scene": (1279, 720)},
         {"scene": (1000, 700)}, {"scene": (1366, 768)},                 # a width with a fraction to drop
         {"scene": (0, 720)}, {"scene": (1280, 0)}, {"scene": (0, 0)}, {"scene": (0x10500, 0x102D0)},
         {"display": (0x12345, 0x54321)},
         {"ui3d": (0, 0)}, {"ui3d": (512, 1)}, {"ui3d": (512, 0)},
         {"extra_cam": (0, False)}, {"extra_cam": (1, True)}, {"extra_cam": (0, True)},
     )]},
])


# ---- gfx_d3d/rb_postfx.cpp: RB_ResolveTXAA (14075D840) ----------------------------------------------------------------
TXAA_SIGS = dict(PIPE_SIGS)
TXAA_SIGS.update({("ID3D11DeviceContext", s * 8): sig for s, sig in (
    (95, "pp"), (89, "ipp"), (73, "iip"), (76, "ppp"), (74, "ppp"), (75, "iip"), (72, "iip"), (94, "p"), (92, "pp"),
    (91, "ppp"), (78, "p"), (33, "ipp"), (11, "ppi"), (9, "ppi"), (10, "iip"), (7, "iip"), (16, "iip"), (43, "p"),
    (36, "pi"), (35, "ppi"), (17, "p"))})
TXAA_SIGS.update({("IUnknown", 2 * 8): "", ("ID3D11View", 2 * 8): ""})
TXAA_DUMPS = dict(PIPE_DUMPS)
TXAA_DUMPS.update({("ID3D11DeviceContext", s * 8): d for s, d in (
    (44, {1: 24}), (33, {1: 8}), (8, {2: 128}), (10, {2: 128}), (7, {2: 32}), (16, {2: 32}), (35, {1: 16}))})
TXAA_LOG = B11_BASE + 0x9E00        # the matrices the faked TxaaResolveDX was given
TXAA_STATUS = B11_BASE + 0x9F00     # what the faked NvAPI_D3D_GetObjectHandleForResource returns


def _txaa_resolve(mu):
    sp = mu.reg_read(X.UC_X86_REG_RSP)
    current, previous = struct.unpack("<QQ", bytes(mu.mem_read(sp + 0x70, 16)))
    _vid["m"].program_write(TXAA_LOG, bytes(mu.mem_read(current, 64)) + bytes(mu.mem_read(previous, 64)))


def _txaa_handle(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<Q", 0x7777))
    return struct.unpack("<I", bytes(mu.mem_read(TXAA_STATUS, 4)))[0]


def txaa_setup(samples=4, floats=(0.02, 0.9, 16.0, 32.0), float_type=2, missing=(), bound=0xFFFF, handle_status=0,
               size=(1280, 720)):
    """floats: r_txaaDepth1, r_txaaDepth2, r_txaaMotion1, r_txaaMotion2. bound: bit n set = saved state object n was
    bound (a null one is not released)."""
    def setup(w):
        _vid.update(m=w.m)
        model = ComModel(TXAA_SIGS, dumps=TXAA_DUMPS)
        model.install(w.m)
        w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device")))
        w.write(DX_VA + 0x10, struct.pack("<Q", model.new("ID3D11DeviceContext")))
        w.u32(0x14282E538, samples)                                                         # dx.multiSampleType
        view = bytearray(0xC70)
        view[0x80:0xC0] = struct.pack("<16f", *[1.5 * i - 7.25 for i in range(16)])        # viewProjectionMatrix
        w.write(LUT_VIEW, bytes(view))
        images = {}
        for target in (7, 8, 55, 56):
            images[target] = w.alloc(struct.pack("<Q", model.new("ID3D11View")) + bytes(0x38))
            w.write(RENDER_TARGETS + 0x20 * target, struct.pack("<QQQHHI", images[target], model.new("ID3D11View"), 0,
                                                                 size[0] + target, size[1] + target, 0))
        w.write(0x14444DBF0, struct.pack("<Q", 0x4444))                                     # program image 24's texture: the multisampled scene
        w.write(0x1444F55E0, struct.pack("<16f", *[100.0 + i for i in range(16)]))          # the previous matrix
        for i, (name, slot) in enumerate((("depth1", 0x1427E6F10), ("depth2", 0x1427E6FE0), ("motion1", 0x1427E6F68),
                                          ("motion2", 0x1427E6EA0))):
            value = floats[i]
            if float_type == 8:
                value = w.alloc(str(value).encode() + b"\0")
            elif float_type == 6:
                value = int(value)
            write_dvar(w, slot, VID_DVARS + 0x80 * i, name not in missing, float_type, value)
        w.write(SOURCE_STATE + 0x1530 + 8 * 10, struct.pack("<Q", 0x5A0A))                  # input.codeImages[10]
        w.u32(TXAA_STATUS, handle_status)
        w.write(TXAA_LOG, bytes(128))
        # the state the context hands back: 46 objects, some of them not bound
        objects = [model.new("IUnknown") if bound >> (i % 16) & 1 or i % 5 == 0 and bound else 0 for i in range(46)]

        def pointers(a, b):
            return struct.pack("<%dQ" % (b - a), *objects[a:b])
        results = {
            95: lambda c: c.write(c.arg(1), struct.pack("<6f", 0.0, 0.0, size[0], size[1], 0.0, 1.0)),
            89: lambda c: (c.write(c.arg(1), pointers(0, 1)), c.write(c.arg(2), pointers(1, 2))),
            73: lambda c: c.write(c.arg(2), pointers(2, 18)),
            76: lambda c: (c.write(c.arg(0), pointers(18, 19)), c.write(c.arg(1), bytes(8))),
            74: lambda c: (c.write(c.arg(0), pointers(19, 20)), c.write(c.arg(1), bytes(8))),
            75: lambda c: c.write(c.arg(2), pointers(20, 36)),
            72: lambda c: c.write(c.arg(2), pointers(36, 40)),
            94: lambda c: c.write(c.arg(0), pointers(40, 41)),
            92: lambda c: (c.write(c.arg(0), pointers(41, 42)), c.write(c.arg(1), struct.pack("<I", 0x80))),
            91: lambda c: (c.write(c.arg(0), pointers(42, 43)), c.write(c.arg(1), struct.pack("<4f", 0.1, 0.2, 0.3, 0.4)),
                           c.write(c.arg(2), struct.pack("<I", 0xFFFF00FF))),
            78: lambda c: c.write(c.arg(0), pointers(43, 44)),
        }
        for slot, fn in results.items():
            model.results[("ID3D11DeviceContext", slot * 8)] = (lambda f: lambda call: (f(call), 0)[1])(fn)
        model.results[("ID3D11View", 7 * 8)] = lambda call: (call.out_object(0, "ID3D11Resource"), 0)[1]
    return setup


CASES.extend([
    {"name": "RB_ResolveTXAA", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "fakes": {"TxaaResolveDX": _txaa_resolve, "NvAPI_D3D_GetObjectHandleForResource": _txaa_handle,
               "NvAPI_D3D_BeginResourceRendering": lambda mu: 0, "NvAPI_D3D_EndResourceRendering": lambda mu: 0},
     "observe": {"TxaaResolveDX": "qqqqqqiffffffxq", "NvAPI_D3D_GetObjectHandleForResource": "qqx",
                 "NvAPI_D3D_BeginResourceRendering": "qqi", "NvAPI_D3D_EndResourceRendering": "qqi"},
     "inputs": [{"args": [LUT_VIEW], "setup": txaa_setup(**kw)} for kw in (
         {}, {"samples": 2}, {"samples": 8}, {"samples": 1}, {"handle_status": 0xFFFFFFF2}, {"handle_status": 1},
         {"bound": 0}, {"bound": 0x5555}, {"bound": 0xAAAA}, {"bound": 1}, {"bound": 0x8000},
         {"float_type": 6}, {"float_type": 8}, {"missing": ("depth1",)}, {"missing": ("depth2",)},
         {"missing": ("motion1",)}, {"missing": ("motion2",)}, {"missing": ("depth1", "depth2", "motion1", "motion2")},
         {"size": (3840, 2160)}, {"size": (0, 0)},
     )]},
])


# ---- gfx_d3d/rb_postfx.cpp: RB_BloomLDR (14075DF60) -------------------------------------------------------------------
BLOOM_DVARS = {"txaa": 0x1427E7188, "supported": 0x1427E6EF8, "dof": 0x14266D4D8, "hq": 0x1427E6F40,
               "fxaa": 0x142161650, "darkness": 0x1427E6F20}
BLOOM_MATERIALS = (0x1428385B8, 0x1428385C0, 0x1428385C8, 0x1428385D0, 0x1428385E0, 0x1428385E8, 0x1428385F0,
                   0x1428385F8, 0x142838600, 0x142838610, 0x142838580, 0x1428383A8, 0x142838470)
BLOOM_CONSTS = (85, 107, 108, 109, 110)
BLOOM_IMAGES = (10, 28, 29, 30, 31, 41, 42)
BLOOM_LOG = B11_BASE + 0xA000       # what the faked passes were entered with (journaled, so compared)
_bloom = {}


def _bloom_log(mu, data):
    """Appends to the case's log, so what each pass was drawn with is compared and not only the last one's."""
    _bloom["m"].program_write(BLOOM_LOG + _bloom["used"], data)
    _bloom["used"] += len(data)


def _bloom_state(mu):
    data = b"".join(bytes(mu.mem_read(SOURCE_STATE + 0x800 + 16 * i, 16)) for i in BLOOM_CONSTS)
    data += b"".join(bytes(mu.mem_read(SOURCE_STATE + 0x18C0 + 2 * i, 2)) for i in BLOOM_CONSTS)
    data += b"".join(bytes(mu.mem_read(SOURCE_STATE + 0x1530 + 8 * i, 8)) for i in BLOOM_IMAGES)
    return data + bytes(mu.mem_read(SOURCE_STATE + 0x1B50, 12))


def _bloom_filter(mu):
    _bloom_log(mu, b"FLTR" + _bloom_state(mu))
    _dof_filter(mu)


def _bloom_remap(mu):
    _bloom_log(mu, b"RMAP" + bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 0x90)))


def _bloom_set_variant(mu):
    dvar, value = mu.reg_read(X.UC_X86_REG_RCX), mu.reg_read(X.UC_X86_REG_RDX)
    if struct.unpack("<i", bytes(mu.mem_read(dvar + 0x18, 4)))[0] == 1:
        _bloom_log(mu, b"SETB" + bytes(mu.mem_read(value, 1)))       # a bool: only the first byte is set
    else:
        text = struct.unpack("<Q", bytes(mu.mem_read(value, 8)))[0]
        _bloom_log(mu, b"SETS" + bytes(mu.mem_read(text, 2)))


def _bloom_lut(mu):
    """RB_CreateVisionLut: what it was entered with, and the target and constant it leaves changed."""
    _bloom_log(mu, b"VLUT" + _bloom_state(mu))
    mu.mem_write(SOURCE_STATE + 0x1B50, struct.pack("<B3xii", 9, 1024, 32))
    window = (2.0, 2.0, 2.0, 2.0) if mu.mem_read(DOF_DIRTY, 1)[0] else (0.0, 0.0, 1.0, 1.0)
    mu.mem_write(SOURCE_STATE + 0x800 + 16 * 85, struct.pack("<4f", *window))


def _bloom_dof(mu):
    _bloom_log(mu, b"DOFH" + _bloom_state(mu))


def bloom_setup(txaa=0, txaa_type=1, txaa_named=True, supported=1, supported_type=1, dof=0, dof_type=6, flags=0x40,
                hq=0, hq_type=1, fxaa=0, fxaa_type=1, darkness=0, darkness_type=1, view_darkness=0, infrared=0,
                missing=(), gpus=1, cleared=(), const85=(0.0, 0.0, 1.0, 1.0), dirty=0, size=(1280, 720)):
    """missing: the dvars that are not registered. cleared: the targets whose multi-GPU clear is already done."""
    def setup(w):
        _bloom.update(m=w.m, used=0)
        model = ComModel(LUT_SIGS, dumps=LUT_DUMPS)
        model.install(w.m)
        post = bytearray(0xE98)
        post[0xDD4:0xE64] = struct.pack("<36f", *[0.25 * i - 2.0 for i in range(36)])       # GfxPostFxInfo.bloom
        view = bytearray(0xC70)
        view[0x780:0x788] = struct.pack("<Q", w.alloc(bytes(post)))
        view[0x7C0:0x7C4] = struct.pack("<I", flags)
        view[0xC52] = infrared
        view[0xC60] = view_darkness
        w.write(LUT_VIEW, bytes(view))
        for target in range(58):
            w.write(RENDER_TARGETS + 0x20 * target,
                    struct.pack("<QQQHHI", 0x7000 + target, 0x8000 + target, 0x9000 + target,
                                max(0, size[0] - 37 * target), max(0, size[1] - 11 * target), int(target in cleared)))
        values = {"txaa": (txaa, txaa_type), "supported": (supported, supported_type), "dof": (dof, dof_type),
                  "hq": (hq, hq_type), "fxaa": (fxaa, fxaa_type), "darkness": (darkness, darkness_type)}
        name = w.alloc(b"dvar\0")
        for i, (key, (value, dtype)) in enumerate(values.items()):
            obj = VID_DVARS + 0x80 * i
            if dtype == 8:
                value = w.alloc(str(value).encode() + b"\0")
            write_dvar(w, BLOOM_DVARS[key], obj, key not in missing, dtype, value)
            w.write(obj, struct.pack("<Q", name if key != "txaa" or txaa_named else 0))
        for index in BLOOM_CONSTS:
            value = const85 if index == 85 else (9.0, 9.0, 9.0, 9.0)
            w.write(SOURCE_STATE + 0x800 + 16 * index, struct.pack("<4f", *value))
            w.write(SOURCE_STATE + 0x18C0 + 2 * index, struct.pack("<H", 0x100 + index))
        for index in BLOOM_IMAGES:
            w.write(SOURCE_STATE + 0x1530 + 8 * index, struct.pack("<Q", 0x5A00 + index))   # input.codeImages
        w.write(SOURCE_STATE + 0x1B50, struct.pack("<B3xii", 7, 11, 22))
        w.write(CMD_BUF_STATE + 0xD0, struct.pack("<Q", model.new("ID3D11DeviceContext")))  # gfxCmdBufState.prim.device
        w.write(0x14091DEF0, struct.pack("<QQ", SOURCE_STATE, CMD_BUF_STATE))               # gfxCmdBufContext
        for i, slot in enumerate(BLOOM_MATERIALS):
            w.write(slot, struct.pack("<Q", 0x6200 + 0x10 * i))
        w.u32(0x14282E52C, gpus)
        w.u8(DOF_DIRTY, dirty)
    return setup


CASES.extend([
    {"name": "RB_BloomLDR", "ret": "void", "builds": STORE, "imports": CRT_CONVERT_IMPORTS,
     "fakes": {"R_Resolve": lambda mu: None, "R_SetRenderTarget": lambda mu: None,
               "RB_FullScreenColoredFilter": _bloom_filter, "RB_SetBloomRemapConstants": _bloom_remap,
               "RB_ResolveTXAA": lambda mu: None, "RB_DepthOfFieldHQ": _bloom_dof, "RB_CreateVisionLut": _bloom_lut,
               "Dvar_SetVariant": _bloom_set_variant, "RB_AdditionalPostFX": lambda mu: None},
     "observe": {"R_Resolve": "xq", "R_SetRenderTarget": "xb", "RB_FullScreenColoredFilter": "qi",
                 "RB_SetBloomRemapConstants": "x", "RB_ResolveTXAA": "q", "RB_DepthOfFieldHQ": "qi",
                 "RB_CreateVisionLut": "q", "Dvar_SetVariant": "qxi", "RB_AdditionalPostFX": "q"},
     "inputs": [{"args": [LUT_VIEW], "setup": bloom_setup(**kw)} for kw in (
         {}, {"hq": 1}, {"hq": 1, "hq_type": 8}, {"hq": 0, "hq_type": 8}, {"missing": ("hq",)},
         # r_txaa: on and supported, on and not (it is turned off), by type, unnamed, unregistered
         {"txaa": 1}, {"txaa": 1, "supported": 0}, {"txaa": 1, "missing": ("supported",)},
         {"txaa": 1, "txaa_type": 8}, {"txaa": 1, "txaa_type": 8, "supported": 0},
         {"txaa": 1, "supported": 1, "supported_type": 8}, {"txaa": 1, "supported": 0, "supported_type": 8},
         {"txaa": 1, "supported": 0, "txaa_named": False}, {"txaa": 0, "txaa_type": 8}, {"missing": ("txaa",)},
         # r_dofHDR by type and value, with and without the view's flag
         {"dof": 1}, {"dof": 2}, {"dof": 2, "flags": 0}, {"dof": 1, "flags": 0xFFFFFFBF}, {"dof": 1, "dof_type": 7},
         {"dof": 1, "dof_type": 1}, {"dof": 0, "dof_type": 1}, {"dof": 2.5, "dof_type": 2}, {"dof": 0.5, "dof_type": 2},
         {"dof": 2, "dof_type": 8}, {"dof": 0, "dof_type": 8}, {"dof": 1, "missing": ("dof",)},
         {"dof": 1, "txaa": 1}, {"dof": 1, "hq": 1}, {"dof": 0, "txaa": 1, "hq": 1},
         # the last pass's material
         {"infrared": 1}, {"infrared": 1, "hq": 1}, {"infrared": 1, "dof": 1},
         # FXAA and darkness
         {"fxaa": 1}, {"fxaa": 1, "fxaa_type": 8}, {"fxaa": 0, "fxaa_type": 8}, {"missing": ("fxaa",)},
         {"darkness": 1}, {"darkness": 1, "darkness_type": 8}, {"darkness": 0, "darkness_type": 8},
         {"view_darkness": 1}, {"view_darkness": 1, "missing": ("darkness",)}, {"missing": ("darkness",)},
         {"fxaa": 1, "darkness": 1, "hq": 1}, {"fxaa": 1, "view_darkness": 3, "txaa": 1},
         # more than one GPU: the clears
         {"gpus": 2}, {"gpus": 2, "hq": 1}, {"gpus": 2, "cleared": (38,)}, {"gpus": 2, "cleared": (40, 42)},
         {"gpus": 2, "cleared": (43,)}, {"gpus": 2, "cleared": (41,)}, {"gpus": 2, "hq": 1, "cleared": (39,)},
         {"gpus": 3, "hq": 1, "cleared": tuple(range(38, 44))}, {"cleared": (38, 39)},
         # constant 85 already holding the window, off by one component each, changed by every draw, NaN
         {"const85": (0.5, 0.0, 1.0, 1.0)}, {"const85": (0.0, -1.0, 1.0, 1.0)}, {"const85": (0.0, 0.0, 2.0, 1.0)},
         {"const85": (0.0, 0.0, 1.0, 0.0)}, {"const85": (float("nan"), 0.0, 1.0, 1.0)},
         {"dirty": 1}, {"dirty": 1, "hq": 1}, {"dirty": 1, "fxaa": 1, "darkness": 1},
         {"size": (3840, 2160)}, {"size": (3840, 2160), "hq": 1}, {"size": (0, 0)}, {"size": (0, 0), "hq": 1},
         {"size": (0xFFFF, 0xFFFF), "hq": 1}, {"size": (1, 1), "darkness": 1},
     )]},
])


# ---- gfx_d3d/rb_postfx.cpp: RB_SetBloomRemapConstants (14075CD30) -----------------------------------------------------
def bloom_remap_setup(w):
    for index in range(113, 123):
        w.write(SOURCE_STATE + 0x800 + 16 * index, struct.pack("<4f", 9.0, 9.0, 9.0, 9.0))
        w.write(SOURCE_STATE + 0x18C0 + 2 * index, struct.pack("<H", 0xFFF0 + index - 113))


def _bloom_levels(in_b=(0.0, 0.0, 0.0, 0.0), in_g=(1.0, 1.0, 1.0, 1.0), in_w=(1.0, 1.0, 1.0, 1.0),
                  out_b=(0.0, 0.0, 0.0, 0.0), out_w=(1.0, 1.0, 1.0, 1.0), rgb_hi=(1.0, 0.9, 0.8, 0.5),
                  rgb_lo=(0.3, 0.2, 0.1, 0.25), y_hi=(1.0, 1.0, 1.0, 0.75), y_lo=(0.0, 0.0, 0.0, 0.125)):
    return struct.pack("<36f", *in_b, *in_g, *in_w, *out_b, *out_w, *rgb_hi, *rgb_lo, *y_hi, *y_lo)


CASES.extend([
    {"name": "RB_SetBloomRemapConstants", "ret": "void", "builds": STORE,
     "inputs": [{"args": [_bloom_levels(**kw)], "setup": bloom_remap_setup} for kw in (
         {}, {"in_b": (0.1, 0.2, 0.3, 0.05), "in_w": (0.9, 0.8, 0.7, 0.95), "in_g": (2.2, 1.8, 0.45, 1.0)},
         # a white level at or under its black level, per component, input and output
         {"in_b": (0.5, 0.0, 0.0, 0.0), "in_w": (0.5, 1.0, 1.0, 1.0)}, {"in_b": (0.0, 0.7, 0.0, 0.0), "in_w": (1.0, 0.2, 1.0, 1.0)},
         {"in_b": (0.0, 0.0, 1.0, 0.0), "in_w": (1.0, 1.0, 1.0, 1.0)}, {"in_b": (0.0, 0.0, 0.0, 2.0), "in_w": (1.0, 1.0, 1.0, -1.0)},
         {"in_b": (1.0, 1.0, 1.0, 1.0), "in_w": (0.0, 0.0, 0.0, 0.0)},
         {"out_b": (0.5, 0.0, 0.0, 0.0), "out_w": (0.5, 1.0, 1.0, 1.0)}, {"out_b": (0.0, 0.7, 0.0, 0.0), "out_w": (1.0, 0.2, 1.0, 1.0)},
         {"out_b": (0.0, 0.0, 1.0, 0.0)}, {"out_b": (0.0, 0.0, 0.0, 2.0), "out_w": (1.0, 1.0, 1.0, -1.0)},
         {"out_b": (0.25, 0.5, 0.125, 0.0625), "out_w": (4.0, 2.0, 8.0, 16.0)},
         {"in_b": (-1.0, -2.0, -4.0, -8.0), "in_w": (1.0, 2.0, 4.0, 8.0)}, {"in_w": (1e30, 1e-30, 1e10, 3.0)},
         {"in_b": (float("nan"), 0.0, 0.0, 0.0)}, {"in_w": (0.0, float("nan"), float("inf"), 1.0)},
         {"out_b": (float("nan"), 0.0, float("inf"), 0.0), "out_w": (1.0, float("nan"), 1.0, float("-inf"))},
         {"rgb_hi": (0.0, 0.0, 0.0, 0.0), "y_hi": (0.0, 0.0, 0.0, 0.0)}, {"rgb_hi": (1.0, 2.0, 3.0, 4.0), "rgb_lo": (5.0, 6.0, 7.0, 8.0)},
         {"y_hi": (1.0, 2.0, 3.0, -4.0), "y_lo": (5.0, 6.0, 7.0, 0.5)}, {"rgb_lo": (0.0, 0.0, 0.0, 1.0), "y_lo": (0.0, 0.0, 0.0, 1.0)},
     )]},
])


# ---- gfx_d3d/rb_postfx.cpp: RB_AdditionalPostFX (14075C240) -----------------------------------------------------------
POSTFX_SIGS = dict(TXAA_SIGS)
POSTFX_SIGS.update({("ID3D11View", 7 * 8): "p", ("ID3D11Resource", 2 * 8): ""})
POSTFX_LOG = B11_BASE + 0xA000      # shared with BLOOM_LOG's place: one function is tested at a time
POSTFX_CONSTS = (85, 107, 108, 109)
POSTFX_IMAGES = (8, 10)
POSTFX_BLIND = B11_BASE + 0x9F10    # what the faked RB_CalcSunBlind returns: blind, glare
TESS_INDEX_COUNT = 0x142C3E628
SUN_FLARES = 0x143BF9000
SAVED_TIMES, SAVED_PARAMS = 0x142838520, 0x142838530
HIRES_SHOT = 0x1427F1B60
_postfx = {}


def _postfx_log(mu, data):
    _postfx["m"].program_write(POSTFX_LOG + _postfx["used"], data)
    _postfx["used"] += len(data)


def _postfx_state(mu):
    data = b"".join(bytes(mu.mem_read(SOURCE_STATE + 0x800 + 16 * i, 16)) for i in POSTFX_CONSTS)
    data += b"".join(bytes(mu.mem_read(SOURCE_STATE + 0x18C0 + 2 * i, 2)) for i in POSTFX_CONSTS)
    data += b"".join(bytes(mu.mem_read(SOURCE_STATE + 0x1530 + 8 * i, 8)) for i in POSTFX_IMAGES)
    return data + bytes(mu.mem_read(SOURCE_STATE + 0x1B50, 12)) + bytes(mu.mem_read(SUN_FLARES, 0x80))


def _postfx_pass(tag, tess=None):
    def fake(mu):
        _postfx_log(mu, tag + _postfx_state(mu))
        if tess is not None:        # a draw leaves indices in tess; RB_EndTessSurface takes them out
            _postfx["m"].program_write(TESS_INDEX_COUNT, struct.pack("<I", tess))
    return fake


def _postfx_calc_blind(mu):
    blind, glare = bytes(mu.mem_read(POSTFX_BLIND, 4)), bytes(mu.mem_read(POSTFX_BLIND + 4, 4))
    _postfx["m"].program_write(mu.reg_read(X.UC_X86_REG_R8), blind)
    _postfx["m"].program_write(mu.reg_read(X.UC_X86_REG_R9), glare)


def _postfx_color_bytes(mu):
    """R_ConvertColorToBytes: four bytes made of the four floats' bits, so each float is checked."""
    color = struct.unpack("<4I", bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 16)))
    packed = bytes((c ^ (c >> 8) ^ (c >> 16) ^ (c >> 24)) & 0xFF for c in color)
    _postfx["m"].program_write(mu.reg_read(X.UC_X86_REG_RDX), packed)


def postfx_setup(flags=0, post_blur=0, waypoints=0, time=5000, float_time=5.25, client=1, sun=1, sun_last=4984,
                 blind=(0.0, 0.0), tess=0, water=(0.5, 0.25, 0.0, 2.0, 0.0, 0, 0, 4000, 4500, 2000),
                 blur=0.0, r_blur=0.0, r_blur_type=2, r_blur_dvar=True, viewport_height=720,
                 blurred=None, flashed=None, save=None, saved_times=(0, 0, 0, 0), saved_set=(), hires=None, nv=0,
                 nv_status=0, bound=2, size=(1280, 720)):
    """water: GfxCompositeFx's distortionScale[2], blurRadius, distortionMagnitude, frameRate, lastUpdate, frame,
    startMSec, currentTime, duration. blurred: (fadeMsec, s0, t0, ds, dt, screenTimerId, enabled). flashed:
    (intensityWhiteout, intensityScreengrab, s0, t0, ds, dt, screenTimerId, enabled). save: (screenTimerId, mode).
    saved_set: the timers whose savedScreenParams are set. hires: s_hiResShot's scale and offset."""
    def setup(w):
        _postfx.update(m=w.m, used=0)
        _vid.update(m=w.m)
        model = ComModel(POSTFX_SIGS, dumps=TXAA_DUMPS)
        model.install(w.m)
        post = bytearray(0xE98)
        post[0x124:0x134] = struct.pack("<4f", 1.0, 0.9, 0.8, 0.7)                           # film.sunFlareTint
        post[0x198:0x1C4] = struct.pack("<5f5iBB2x", *water, 1, 0)                           # waterSheetingFx
        post[0xE6C:0xE70] = struct.pack("<f", blur)                                          # blurRadius
        if save:
            post[0xD80:0xD98] = struct.pack("<4fiB3x", 0.0, 0.0, 1.0, 1.0, *save)
        if blurred:
            post[0xD98:0xDB4] = struct.pack("<i4fiB3x", *blurred)
        if flashed:
            post[0xDB4:0xDD4] = struct.pack("<6fiB3x", *flashed)
        post_va = w.alloc(bytes(post))
        view = bytearray(0xC70)
        view[0x198:0x19C] = struct.pack("<i", client)
        view[0x780:0x788] = struct.pack("<Q", post_va)
        view[0x790:0x794] = struct.pack("<f", 0.625)                                         # sunVisibility
        view[0x7C0:0x7C4] = struct.pack("<I", flags)
        view[0xC53], view[0xC54] = post_blur, waypoints
        w.write(LUT_VIEW, bytes(view))
        for target in range(16):
            image = 0x7000 + target
            if target == 1:
                image = w.alloc(struct.pack("<Q", model.new("ID3D11View")) + bytes(0x60))
            w.write(RENDER_TARGETS + 0x20 * target,
                    struct.pack("<QQQHHI", image, 0x8000 + target, model.new("ID3D11View"),
                                max(0, size[0] - 37 * target), max(0, size[1] - 11 * target), 0))
        model.results[("ID3D11View", 7 * 8)] = lambda call: (call.out_object(0, "ID3D11Resource"), 0)[1]
        w.write(SOURCE_STATE + 0x1B14, struct.pack("<if", time, float_time))                 # sceneDef.time, floatTime
        w.write(SOURCE_STATE + 0x1B34, struct.pack("<i", viewport_height))                   # sceneViewport.height
        for index in POSTFX_CONSTS:
            w.write(SOURCE_STATE + 0x800 + 16 * index, struct.pack("<4f", 9.0, 9.0, 9.0, 9.0))
            w.write(SOURCE_STATE + 0x18C0 + 2 * index, struct.pack("<H", 0x100 + index))
        for index in POSTFX_IMAGES:
            w.write(SOURCE_STATE + 0x1530 + 8 * index, struct.pack("<Q", 0x5A00 + index))
        w.write(SOURCE_STATE + 0x1B50, struct.pack("<B3xii", 7, 11, 22))
        w.write(CMD_BUF_STATE + 0xD0, struct.pack("<Q", model.new("ID3D11DeviceContext")))   # gfxCmdBufState.prim.device
        w.u8(CMD_BUF_STATE + 0x5404, bound)                                                  # renderTargetId
        w.write(0x14091DEF0, struct.pack("<QQ", SOURCE_STATE, CMD_BUF_STATE))                # gfxCmdBufContext
        w.u32(TESS_INDEX_COUNT, tess)
        world = bytearray(0x400)
        world[0x350] = sun                                                                   # sun.hasValidData
        w.write(0x1428383F8, struct.pack("<Q", w.alloc(bytes(world))))                       # rgp.world
        for i in range(4):                                                                   # sunFlareArray
            w.write(SUN_FLARES + 0x20 * i, struct.pack("<4fi2fH2x", 0.1 * i, 0.0, 0.2, 0.3, sun_last, 0.4, 0.5, i))
        w.write(POSTFX_BLIND, struct.pack("<2f", *blind))
        w.write(SAVED_TIMES, struct.pack("<4i", *saved_times))
        for i in range(4):
            w.write(SAVED_PARAMS + 0x14 * i, struct.pack("<4fi", 0.125 * i, 0.0625 * i, 0.5, 0.75, int(i in saved_set)))
        w.write(HIRES_SHOT, struct.pack("<i4f", int(hires is not None), *(hires or (0.0, 0.0, 0.0, 0.0))))
        w.u8(DX_VA + 0x50, nv)                                                               # dx.nvInitialized
        w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device")))
        w.u32(TXAA_STATUS, nv_status)
        for i, slot in enumerate((0x142838698, 0x1428384B8, 0x142838358, 0x142838408, 0x142838500, 0x142838508)):
            w.write(slot, struct.pack("<Q", 0x6300 + 0x10 * i))
        value = r_blur
        if r_blur_type == 8:
            value = w.alloc(str(r_blur).encode() + b"\0")
        elif r_blur_type in (6, 7):
            value = int(r_blur)
        write_dvar(w, 0x1427E7060, VID_DVARS, r_blur_dvar, r_blur_type, value)               # r_blur
    return setup


_POSTFX_FX = ("RB_FlameFX", "RB_ElectrifiedFX", "RB_TransportedFX", "RB_PoisonFX", "RB_DepthOfFieldFX", "RB_ReviveFX",
              "RB_GenericFilterFX")
_POST_BLUR = "?R_DrawPostBlur@@YAXPEBUGfxViewInfo@@E@Z"
_BLURRED = (1000, 0.1, 0.2, 0.6, 0.7, 2, 1)
_FLASHED = (0.75, 0.5, 0.1, 0.2, 0.6, 0.7, 3, 1)
CASES.extend([
    {"name": "RB_AdditionalPostFX", "ret": "void", "builds": STORE,
     "imports": dict(CRT_CONVERT_IMPORTS, **B11_GAMMA_IMPORTS),
     # (two functions are called R_DrawPostBlur: the decorated name picks this one's callee)
     "fakes": dict({name: _postfx_pass(name[3:7].encode()) for name in _POSTFX_FX},
                   **{_POST_BLUR: _postfx_pass(b"PBLR")},
                   R_Resolve=lambda mu: None, R_SetRenderTarget=lambda mu: None, RB_Filter=_postfx_pass(b"FILT"),
                   R_DrawSuperflare=_postfx_pass(b"SFLR"),
                   RB_DrawSunFlare=_postfx_pass(b"SUNF"), RB_CalcSunBlind=_postfx_calc_blind,
                   R_ConvertColorToBytes=_postfx_color_bytes, RB_DrawFullScreenColoredQuad=_postfx_pass(b"QUAD"),
                   RB_EndTessSurface=_postfx_pass(b"ENDT", tess=0), RB_DrawWaypoints=_postfx_pass(b"WAYP"),
                   RB_GaussianFilterImage=_postfx_pass(b"GAUS"), RB_FullScreenColoredFilter=_postfx_pass(b"CFLT"),
                   R_Set2D=lambda mu: None, RB_DrawStretchPic=_postfx_pass(b"PIC_", tess=6),
                   NvAPI_D3D_GetObjectHandleForResource=_txaa_handle,
                   NvAPI_D3D_BeginResourceRendering=lambda mu: 0, NvAPI_D3D_EndResourceRendering=lambda mu: 0),
     "observe": dict({name: "q" for name in _POSTFX_FX}, **{_POST_BLUR: "qb"},
                     R_Resolve="xq", R_SetRenderTarget="xb", RB_Filter="qq",
                     R_DrawSuperflare="qbi", RB_DrawSunFlare="qqi", RB_CalcSunBlind="qi",
                     RB_DrawFullScreenColoredQuad="qffffi", RB_EndTessSurface="", RB_DrawWaypoints="qb",
                     RB_GaussianFilterImage="fb", RB_FullScreenColoredFilter="qi", R_Set2D="q",
                     RB_DrawStretchPic="qffffffffi", NvAPI_D3D_GetObjectHandleForResource="qqx",
                     NvAPI_D3D_BeginResourceRendering="qqi", NvAPI_D3D_EndResourceRendering="qqi"),
     "inputs": [{"args": [LUT_VIEW], "setup": postfx_setup(**kw)} for kw in (
         {}, {"flags": 1}, {"flags": 2}, {"flags": 4}, {"flags": 0x10}, {"flags": 0x40}, {"flags": 0x80},
         {"flags": 0x100}, {"flags": 0x1FF}, {"flags": 0x20}, {"flags": 0x200}, {"flags": 0x3FF},
         # water sheeting: the time's fraction, the scroll floor at 0, the duration
         {"flags": 8}, {"flags": 8, "float_time": 0.0}, {"flags": 8, "float_time": -3.75}, {"flags": 8, "float_time": 7.0},
         {"flags": 8, "float_time": 3.0e9}, {"flags": 8, "float_time": -3.0e9}, {"flags": 8, "float_time": float("nan")},
         {"flags": 8, "water": (0.5, -0.25, 0.0, 2.0, 0.0, 0, 0, 4000, 4500, 2000)},
         {"flags": 8, "water": (-1.5, float("nan"), 0.0, 0.5, 0.0, 0, 0, 4000, 4500, 2000)},
         {"flags": 8, "water": (0.5, 0.25, 0.0, 2.0, 0.0, 0, 0, 4000, 4500, 0)},
         {"flags": 8, "water": (0.5, 0.25, 0.0, 2.0, 0.0, 0, 0, 100, 9000, -7)},
         # the post-blur list, the waypoints, the sun
         {"post_blur": 1}, {"post_blur": 1, "bound": 7}, {"waypoints": 1}, {"post_blur": 1, "waypoints": 1},  # (bool fields: only 0 and 1 are values they hold)
         {"sun": 0}, {"sun": 0, "tess": 6}, {"tess": 6}, {"blind": (0.5, 0.0)}, {"blind": (0.0, 0.5)},
         {"blind": (0.25, 0.75), "tess": 6}, {"blind": (0.001, 0.001), "tess": 12}, {"blind": (0.0011, 0.0)},
         {"blind": (float("nan"), float("nan")), "tess": 3}, {"blind": (float("nan"), 1.0)},
         {"sun_last": 0}, {"sun_last": 5000}, {"sun_last": 5001}, {"sun_last": -5}, {"client": 0}, {"client": 3},
         # the scene blur: over and under the two pixel floor, r_blur by type
         {"flags": 0x80000, "blur": 6.0}, {"flags": 0x80000, "blur": 1.0}, {"flags": 0x80000, "blur": 0.0},
         {"flags": 0x80000, "blur": 4.0}, {"flags": 0x80000, "blur": 3.0, "r_blur": 4.0},
         {"flags": 0x80000, "blur": 0.5, "r_blur": 0.5}, {"flags": 0x80000, "r_blur": 2.0, "r_blur_type": 6},
         {"flags": 0x80000, "r_blur": 1.5, "r_blur_type": 8}, {"flags": 0x80000, "r_blur": 3.0, "r_blur_type": 7},
         {"flags": 0x80000, "blur": 1.0, "r_blur_dvar": False}, {"flags": 0x80000, "blur": float("nan")},
         {"flags": 0x80000, "blur": 1.0, "viewport_height": 0}, {"flags": 0x80000, "blur": 1.0, "viewport_height": 2160},
         {"flags": 0x80000, "blur": -3.0e9}, {"flags": 0x80000, "blur": 3.99, "viewport_height": 720},
         # the saved screen: blended blurred, flashed, saved
         {"flags": 0x20000000}, {"flags": 0x20000000, "blurred": _BLURRED, "saved_times": (0, 0, 4500, 0)},
         {"flags": 0x40000000, "blurred": _BLURRED, "saved_times": (0, 0, 4500, 0), "saved_set": (2,)},
         {"flags": 0x80000000, "blurred": _BLURRED, "saved_times": (0, 0, 4500, 0), "tess": 6, "sun": 0},
         {"flags": 0x80000000, "flashed": _FLASHED, "tess": 9, "sun": 0},
         {"flags": 0xE0000000, "blurred": _BLURRED, "saved_times": (0, 0, 5000, 0)},
         {"flags": 0xE0000000, "blurred": _BLURRED, "saved_times": (0, 0, 5001, 0)},
         {"flags": 0xE0000000, "blurred": _BLURRED, "saved_times": (0, 0, 4000, 0)},
         {"flags": 0xE0000000, "blurred": _BLURRED, "saved_times": (0, 0, 4001, 0)},
         {"flags": 0xE0000000, "blurred": _BLURRED, "saved_times": (0, 0, 4999, 0), "hires": (4.0, 4.0, 0.25, 0.5)},
         {"flags": 0xE0000000, "blurred": (0, 0.1, 0.2, 0.6, 0.7, 2, 1), "saved_times": (0, 0, 5000, 0)},
         {"flags": 0xE0000000, "blurred": (1000, 0.1, 0.2, 0.6, 0.7, 2, 0), "saved_times": (0, 0, 4500, 0)},
         {"flags": 0xE0000000, "flashed": _FLASHED}, {"flags": 0xE0000000, "flashed": _FLASHED, "saved_set": (3,)},
         {"flags": 0xE0000000, "flashed": _FLASHED, "tess": 6, "hires": (2.0, 3.0, 0.5, 0.25)},
         {"flags": 0xE0000000, "flashed": (1.0, 0.0, 0.1, 0.2, 0.6, 0.7, 0, 1)},
         {"flags": 0xE0000000, "flashed": (0.002, 0.998, 0.1, 0.2, 0.6, 0.7, 1, 1)},
         {"flags": 0xE0000000, "flashed": (float("nan"), 3.0e9, 0.1, 0.2, 0.6, 0.7, 1, 1)},
         {"flags": 0xE0000000, "flashed": (0.75, 0.5, 0.1, 0.2, 0.6, 0.7, 3, 0)},
         {"flags": 0xE0000000, "blurred": _BLURRED, "flashed": _FLASHED, "saved_times": (0, 0, 4800, 0), "saved_set": (2, 3)},
         {"flags": 0xE0000000, "save": (1, 1)}, {"flags": 0xE0000000, "save": (3, 2)}, {"flags": 0xE0000000, "save": (0, 0)},
         {"flags": 0xE0000000, "save": (1, 1), "nv": 1}, {"flags": 0xE0000000, "save": (2, 1), "nv": 1, "nv_status": 5},
         {"flags": 0xE0000000, "save": (2, 1), "nv": 0, "nv_status": 5},
         {"flags": 0xE0000000, "blurred": _BLURRED, "flashed": _FLASHED, "save": (2, 1), "saved_times": (0, 0, 4800, 0)},
         {"flags": 0xFFFFFFFF, "post_blur": 1, "waypoints": 1, "blur": 1.0, "blind": (0.5, 0.5), "blurred": _BLURRED,
          "flashed": _FLASHED, "save": (0, 1), "saved_times": (0, 0, 4800, 0), "nv": 1},
     )]},
])


# ---- gfx_d3d/r_init.cpp: R_ShutdownInternal (140721860) ---------------------------------------------------------------
SHUT_LOG = B11_BASE + 0xA000        # every call, in order, with its arguments (compared memory)
_shut = {}


def _shut_log(data):
    _shut["m"].program_write(SHUT_LOG + _shut["used"], data)
    _shut["used"] += len(data)


def _shut_fake(tag, regs=0):
    """An engine call: its tag and its first `regs` integer arguments."""
    def fake(mu):
        args = [mu.reg_read(r) for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8)][:regs]
        _shut_log(tag + b"".join(struct.pack("<Q", a) for a in args))
    return fake


def _shut_import(tag, regs, result=0, effect=None):
    def model(m, mu):
        args = [mu.reg_read(r) for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8)][:regs]
        _shut_log(tag + b"".join(struct.pack("<Q", a) for a in args))
        value = effect(m, mu, args) if effect else result
        mu.reg_write(X.UC_X86_REG_RAX, value)
    return model


def _shut_is_window(m, mu, args):
    return int(args[0] in _shut["windows"])


SHUT_IMPORTS = {
    "kernel32.dll!EnterCriticalSection": (_shut_import(b"ENTR", 1), 1),
    "kernel32.dll!LeaveCriticalSection": (_shut_import(b"LEAV", 1), 1),
    "kernel32.dll!ResetEvent": (_shut_import(b"RSET", 1, 1), 1),
    "kernel32.dll!VirtualFree": (_shut_import(b"VFRE", 3, 1), 3),
    "user32.dll!IsWindow": (_shut_import(b"ISWN", 1, effect=_shut_is_window), 1),
    "user32.dll!DestroyWindow": (_shut_import(b"DSWN", 1, 1), 1),
    "api-ms-win-crt-heap-l1-1-0.dll!free": (_shut_import(b"FREE", 1), 1),
}
SHUT_SIGS = {("IUnknown", 2 * 8): "", ("ID3D11Device", 2 * 8): ""}


def shutdown_setup(initialized=1, destroy=1, device=True, world=True, count=1, first=True, second=True, streams=1,
                   windows=2, live=(0, 1), txaa=1, txaa_type=1, txaa_dvar=True, commands=(True, True), views=2):
    """count: 142C3EA08 (the first object is released only when it is non-zero, null or not). live: the windows
    IsWindow says still exist."""
    def setup(w):
        _shut.update(m=w.m, used=0)
        model = ComModel(SHUT_SIGS)
        model.install(w.m)
        w.u8(0x1427E7511, initialized)
        w.u32(0x1443C97DC, destroy)
        w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device") if device else 0))
        w.write(DX_VA + 0x58, struct.pack("<Q", 0x5EE0))                                      # nvStereoHandle
        w.write(0x144070008, struct.pack("<Q", 0x4E4E))                                       # the event
        w.u8(0x1427E7330, 1)                                                                  # startedRenderThread
        w.u32(0x1443E5E90, 0x77)
        w.write(0x1428383F8, struct.pack("<Q", w.alloc(bytes(0x40)) if world else 0))       # store_world
        w.write(0x142C3E680, struct.pack("<16f", *[1.0 + i for i in range(16)]))             # gfxDrawConsts
        w.write(0x142C3E6C0, struct.pack("<8f", *[2.0 + i for i in range(8)]))               # identityPlacement
        w.write(0x1427E7328, struct.pack("<Q", 0x6060))                                       # g_worldDraw
        w.u32(0x142C3EA08, count)
        w.write(0x142C3EA18, struct.pack("<Q", model.new("IUnknown") if first else 0))
        w.u32(0x142C3EA20, 0x55)
        w.write(0x142C3EA30, struct.pack("<Q", model.new("IUnknown") if second else 0))
        w.write(0x142C402E0, struct.pack("<Q", 0x2E02E0))
        w.write(0x142C3E760, struct.pack("<Q", 0x760760))
        w.u8(0x1443C552D, streams)
        w.u32(0x14283DFC0, 9)
        w.write(0x14283DFD8, struct.pack("<Q", 0xDFD8))
        _shut["windows"] = set()
        w.u32(0x14282E554, windows)                                                           # dx.windowCount
        for i in range(4):
            hwnd = 0x1000 + i
            if i in live:
                _shut["windows"].add(hwnd)
            w.write(0x14282E558 + 0x20 * i, struct.pack("<Q", hwnd))
        value = txaa
        if txaa_type == 8:
            value = w.alloc(str(txaa).encode() + b"\0")
        write_dvar(w, 0x1427E6EF8, VID_DVARS, txaa_dvar, txaa_type, value)                    # r_txaaSupported
        for i in range(4):
            w.write(0x14444EA88 + 8 * i, struct.pack("<Q", 0xA880 + i))                       # pixelFreeBits
        w.write(0x14444EA68, struct.pack("<QQ", 0xA680, 0xA700))                              # lightingInfo, origins
        for i, present in enumerate(commands):
            w.write(0x143709E48 + 0x4D6E00 * i,
                    struct.pack("<Q", w.alloc(struct.pack("<Q", 0xC0DE0 + i)) if present else 0))
        for i in range(7):
            w.write(0x1427E6A50 + 8 * i, struct.pack("<Q", 0x6A500 + i))
        w.write(0x1427E6A88, struct.pack("<QQ", 0x6A880, 0x6A900))
        w.u32(0x1427E73A8, views)                                                             # gfxCfg.maxClientViews
        for i in range(4):
            w.write(0x14266ADE0 + 8 * i, struct.pack("<Q", 0xADE00 + i))
            w.write(0x1427E6A98 + 8 * i, struct.pack("<Q", 0x6A980 + i))
        w.u32(0x142155DFC, 0)                                                                 # alwaysfails
    return setup


CASES.extend([
    {"name": "R_ShutdownInternal", "ret": "void", "builds": STORE, "imports": SHUT_IMPORTS,
     "fakes": {"R_SyncRenderThread": _shut_fake(b"SYNC"), "R_ClearAllStreamSources": _shut_fake(b"CLSS", 1),
               "R_ResetModelLighting": _shut_fake(b"RML_"), "store_140727FA0": _shut_fake(b"STRA", 2),
               "store_140728410": _shut_fake(b"STRB", 1), "R_Cinematic_ReleaseImages": _shut_fake(b"CINE", 1),
               "store_140216140": _shut_fake(b"S216"), "R_ReleaseDxResources": _shut_fake(b"RDXR"),
               "Store_ReleaseStateObjects": _shut_fake(b"RSOB"), "NvAPI_Stereo_DestroyHandle": _shut_fake(b"NVSD", 1),
               "TxaaCloseDX": _shut_fake(b"TXCL", 1), "R_UnregisterCmds": _shut_fake(b"UNRG")},
     "inputs": [{"args": [], "setup": shutdown_setup(**kw)} for kw in (
         {}, {"initialized": 0}, {"destroy": 0}, {"destroy": 0, "device": False}, {"device": False},
         {"world": False}, {"world": False, "destroy": 0}, {"count": 0}, {"count": 0, "second": False},
         {"count": 3, "second": False}, {"streams": 0}, {"windows": 0}, {"windows": 4, "live": (0, 2, 3)},
         {"windows": 1, "live": ()}, {"txaa": 0}, {"txaa": 1, "txaa_type": 8}, {"txaa": 0, "txaa_type": 8},
         {"txaa_dvar": False}, {"commands": (False, True)}, {"commands": (True, False)}, {"commands": (False, False)},
         {"views": 0}, {"views": 1}, {"views": 4},
         {"device": False, "streams": 0, "windows": 0, "count": 0, "second": False, "views": 0},
     )]},
])


# ---- gfx_d3d/rb_backend.cpp: R_DrawSurfsDepthOnly (140737520) ---------------------------------------------------------
DEPTH_LOG = B11_BASE + 0xA000       # every faked call, in order, with what its arguments point at (compared memory)
DEPTH_DATA = BACKEND_BSS_OBJ        # source->input.data: surfsBuffer at +0, primDrawSurfsBuf +0x4C000, gfxEnts +0x4A6DA8
DEPTH_XMODEL_COUNT = B11_BASE + 0x9F20  # what the faked R_DrawXModelSurf*Internal return
DEPTH_CTX, DEPTH_INFO = B11_BASE + 0x9E00, B11_BASE + 0x9E40
_depth = {}


def _depth_log(data):
    _depth["m"].program_write(DEPTH_LOG + _depth["used"], data)
    _depth["used"] += len(data)


def _depth_cstr(mu, va):
    data = bytes(mu.mem_read(va, 40))
    return data[:data.index(b"\0") + 1]


def _depth_fake(tag, *kinds, ret=None):
    """kinds per integer argument: q the value, c a context (its 16 bytes), s a string, - not logged; stack
    arguments after the fourth are read as 32-bit values (letter i)."""
    regs = (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)

    def fake(mu):
        out = tag
        sp = mu.reg_read(X.UC_X86_REG_RSP)
        for n, kind in enumerate(kinds):
            value = mu.reg_read(regs[n]) if n < 4 else struct.unpack("<I", bytes(mu.mem_read(sp + 8 * (n + 1), 4)))[0]
            if kind == "q":
                out += struct.pack("<Q", value)
            elif kind == "i":
                out += struct.pack("<I", value & 0xFFFFFFFF)
            elif kind == "c":
                out += bytes(mu.mem_read(value, 16))
            elif kind == "s":
                out += _depth_cstr(mu, value)
            elif kind == "t":       # a GfxTrianglesDrawStream: the fields the caller sets
                stream = bytes(mu.mem_read(value, 0x48))
                out += stream[0:8] + stream[0x30:0x48]
            elif kind == "a":       # GfxDrawPrimArgs
                out += bytes(mu.mem_read(value, 12))
        _depth_log(out)
        if ret is not None:
            return ret(mu)
    return fake


def _depth_viewport(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<4i", 0, 0, 1280, 720))


DEPTH_SIGS = {("ID3D11DeviceContext", 9 * 8): "ppi", ("ID3D11DeviceContext", 19 * 8): "pii",
              ("ID3D11DeviceContext", 44 * 8): "ip"}


def depth_setup(surfs, base_tech=0, count=None, camera_view=1, info_camera=None, viewport_dirty=0, depth_hack=0,
                technique=True, ps_bound=False, ib_bound=False, pass_counts=(2, 1, 3), arg_types=(3, 3, 0, 3, 3, 3),
                tech_flags=0, world_vert_format=2, view_info=True, ents=None, source_time=0.0, float_time=12.75,
                xmodel_count=1, pieces=None, state_viewport=(0, 0, 640, 480), null_ps=False):
    """surfs: (surface type, sort type, material index, buffer index) per draw surface. pass_counts: the first
    pass's perPrim, perObj and stable argument counts; arg_types: its arguments' types. ents: {index: (renderFxFlags,
    materialTime, burnAmount)}. pieces: {buffer index: skinnedCachedOffset}."""
    def setup(w):
        _depth.update(m=w.m, used=0)
        model = ComModel(DEPTH_SIGS)
        model.install(w.m)
        keys = [(t << 52) | (sort << 56) | (mat << 32) | index for t, sort, mat, index in surfs]
        drawsurfs = w.alloc(struct.pack("<%dQ" % (len(keys) + 1), *keys, 0))
        view = w.alloc(bytes(0xC70)) if view_info else 0
        info = bytearray(0x30)
        info[0:0xD] = struct.pack("<QIB", drawsurfs, len(keys) if count is None else count, base_tech)
        info[0x10:0x18] = struct.pack("<Q", view)
        info[0x2C:0x30] = struct.pack("<i", camera_view if info_camera is None else info_camera)
        w.write(DEPTH_INFO, bytes(info))
        # the materials: the depth prepass material and sorted materials 1 to 3, each with its own technique set
        pass_ = bytearray(0x28)
        pass_[0x10:0x18] = struct.pack("<Q", 0 if null_ps else w.alloc(struct.pack("<QQ", 0, 0x5050)))  # pixelShader
        pass_[0x18:0x1B] = bytes(pass_counts)
        args = b"".join(struct.pack("<HH12x", t, i) for i, t in enumerate(arg_types))
        pass_[0x20:0x28] = struct.pack("<Q", w.alloc(args))
        tech = bytearray(0x10) + pass_
        tech[8:10] = struct.pack("<H", tech_flags)
        tech_va = w.alloc(bytes(tech))
        for slot in (0x142838350,) + tuple(0x14282E600 + 8 * i for i in (1, 2, 3)):
            techniques = [0] * 36
            if technique is True or (technique and slot in technique):
                techniques[base_tech] = tech_va
            tset = w.alloc(struct.pack("<8xB7x", world_vert_format) + struct.pack("<36Q", *techniques))
            mat = bytearray(0x80)
            mat[0x30:0x30 + 36] = bytes((3 * i + 1) % 7 for i in range(36))
            mat[0x60:0x68] = struct.pack("<Q", tset)
            mat[0x78:0x80] = struct.pack("<Q", 0x780000 + (slot & 0xFFF0))
            w.write(slot, struct.pack("<Q", w.alloc(bytes(mat))))
        # the source and the state
        w.write(SOURCE_STATE + 0x1720, struct.pack("<Q", DEPTH_DATA))
        w.write(SOURCE_STATE + 0x1AE8, struct.pack("<I", depth_hack))
        w.write(SOURCE_STATE + 0x1B0C, struct.pack("<i", camera_view))
        w.write(SOURCE_STATE + 0x1B18, struct.pack("<f", float_time))
        w.write(SOURCE_STATE + 0x1B48, struct.pack("<f", source_time))
        w.write(SOURCE_STATE + 0x1B5C, struct.pack("<B", viewport_dirty))
        w.write(SOURCE_STATE + 0x800 + 16 * 66, struct.pack("<4f", 1.0, 2.0, 3.0, 4.0))
        w.write(SOURCE_STATE + 0x800 + 16 * 25, struct.pack("<4f", 9.0, 9.0, 9.0, 9.0))
        w.write(CMD_BUF_STATE + 0xD0, struct.pack("<Q", model.new("ID3D11DeviceContext")))
        w.write(CMD_BUF_STATE + 0xD8, struct.pack("<Q", 0x1B1B if ib_bound else 0))       # prim.indexBuffer
        w.write(CMD_BUF_STATE + 0x53D0, struct.pack("<Q", 0x5353 if null_ps else 0))     # pixelShader
        w.write(CMD_BUF_STATE + 0x53E0, struct.pack("<4i", *state_viewport))
        w.write(CMD_BUF_STATE + 0x1190, struct.pack("<4Q", *[w.alloc(bytes(0x1000)) for _ in range(4)]))
        w.write(DEPTH_CTX, struct.pack("<QQ", SOURCE_STATE, CMD_BUF_STATE))
        w.write(0x1427E7328, struct.pack("<Q", w.alloc(bytes(0x78) + struct.pack("<Q", 0x1B1B))))  # g_worldDraw
        w.write(0x1428383F8, struct.pack("<Q", w.alloc(bytes(0x4D8) + struct.pack("<Q", 0x4D84D8))))
        # the back-end data the surfaces index
        for t, sort, mat, index in surfs:
            entry = bytearray(0x28 * 4)
            offset = (pieces or {}).get(index, -20 if t == 8 else 0)
            entry[0:4] = struct.pack("<i", offset)
            entry[8:0x10] = struct.pack("<Q", w.alloc(bytes(0x30) + struct.pack("<Q", 0x3030 + index)))
            entry[0x1A:0x1C] = struct.pack("<H", index % 3)                               # gfxEntIndex
            w.write(DEPTH_DATA + index * 4, bytes(entry))
        for t, sort, mat, index in surfs:   # (after every entry: the entries overlap)
            surface = w.alloc(bytes(0x28) + struct.pack("<HHi", 10 + index, 20 + index, 30 + index))
            if t == 5:
                w.write(DEPTH_DATA + index * 4, struct.pack("<QQ", 0x9100 + index, surface))
        for i, (flags, time, burn) in (ents or {1: (0, 0.5, 0.0), 2: (0, 0.0, 0.0)}).items():
            w.write(DEPTH_DATA + 0x4A6DA8 + 16 * i, struct.pack("<Iff", flags, time, burn))
        w.u32(DEPTH_XMODEL_COUNT, xmodel_count)
    return setup


# Model surfaces' buffer indices, spread out so their entries (0x28 bytes and pieces) do not overlap; the
# entity index of each is index % 3.
_DEPTH_INDEX = {64: 720, 65: 760, 66: 800, 68: 840, 80: 900, 81: 961, 84: 1020, 85: 1081, 96: 1140, 97: 1180,
                98: 1220, 99: 1260, 100: 1300}


def _depth_inputs(*variants):
    out = []
    for surfs, kw in variants:
        surfs = [(t, sort, mat, _DEPTH_INDEX.get(index, index)) for t, sort, mat, index in surfs]
        if "pieces" in kw:
            kw = dict(kw, pieces={_DEPTH_INDEX.get(k, k): v for k, v in kw["pieces"].items()})
        out.append({"args": [DEPTH_CTX, DEPTH_INFO], "setup": depth_setup(surfs, **kw)})
    return out


_DEPTH_XMODEL = lambda mu: struct.unpack("<I", bytes(mu.mem_read(DEPTH_XMODEL_COUNT, 4)))[0]
DEPTH_FAKES = {
    "Store_Set3DView": _depth_fake(b"S3DV", "q"), "R_GetViewport": _depth_viewport,
    "R_UpdateViewport": _depth_fake(b"UPVP", "q"), "RB_UI3D_SetShaderConstants": _depth_fake(b"UI3D", "q", "q"),
    "R_ChangeDepthRange": _depth_fake(b"DRNG", "q", "i"), "R_SetState": _depth_fake(b"STAT", "q", "q"),
    "R_SetPassShaderStableArguments": _depth_fake(b"PSSA", "q", "i", "q"),
    "R_SetVertexShaderConstantFromCode": _depth_fake(b"VSCC", "c", "q"),
    "R_SetPassPixelShaderStableArguments": _depth_fake(b"PPSA", "c", "i", "q"),
    "PIXSetMarker": _depth_fake(b"PIX_", "i", "s", "s"), "R_SetObjectPlacement": _depth_fake(b"OBJP", "q", "q"),
    "R_SetupPassPerObjectArgs": _depth_fake(b"POBJ", "c"), "R_DrawBspDrawSurfs": _depth_fake(b"BSP_", "t", "q"),
    "R_DrawStaticModels": _depth_fake(b"SMDL", "q", "c", "q"),
    "R_DrawStaticModelDrawSurfNonOptimized": _depth_fake(b"SMNO", "q", "c"),
    "R_SetBModelPlacement": _depth_fake(b"BMPL", "c", "-", "q"),  # (the original leaves rdx stale: unused)
    "R_UpdateVertexDecl": _depth_fake(b"VDCL", "q"),
    "R_SetStreamsForBspSurface": _depth_fake(b"STRM", "q", "q"),
    "R_DrawIndexedPrimitive": _depth_fake(b"DIP_", "-", "q", "a"),
    "R_DrawXModelSurfCameraInternal": _depth_fake(b"XMSC", "q", "i", "c", "q", ret=_DEPTH_XMODEL),
    "R_DrawXModelSurfInternal": _depth_fake(b"XMS_", "q", "i", "c", "q", ret=_DEPTH_XMODEL),
    "R_DrawXModelSkinnedUncached": _depth_fake(b"XSKU", "c", "q", "q", "i", "i", "i"),
    "R_DrawXModelSkinnedModelSurf": _depth_fake(b"XSKM", "c", "q"),
}
CASES.extend([
    {"name": "R_DrawSurfsDepthOnly", "ret": "void", "builds": STORE, "fakes": DEPTH_FAKES,
     "inputs": _depth_inputs(
         # one surface of each type, opaque and alpha tested
         ([(0, 0, 1, 4), (1, 0, 1, 8)], {}), ([(0, 1, 1, 4), (0, 1, 2, 8)], {}), ([(0, 1, 1, 4), (0, 1, 1, 8)], {}),
         ([(2, 0, 1, 16), (3, 0, 1, 20)], {}), ([(2, 1, 1, 16), (2, 1, 2, 20)], {}), ([(4, 0, 1, 24), (4, 0, 1, 28)], {}),
         ([(5, 0, 1, 32), (5, 0, 1, 40), (5, 1, 2, 48)], {}), ([(5, 0, 1, 32)], {"tech_flags": 8}),
         ([(5, 0, 1, 32)], {"tech_flags": 8, "world_vert_format": 0}), ([(5, 0, 1, 32)], {"ib_bound": True}),
         ([(0, 0, 1, 4)], {"ib_bound": True}),
         ([(6, 0, 1, 64), (7, 0, 1, 68)], {}), ([(6, 1, 1, 64)], {"info_camera": 0}),
         ([(6, 1, 1, 65)], {"source_time": 0.5}), ([(6, 1, 1, 66)], {}), ([(6, 0, 1, 64), (7, 0, 1, 68)], {"xmodel_count": 2}),
         ([(6, 1, 1, 65)], {"source_time": float("nan")}), ([(6, 1, 1, 65)], {"ents": {1: (0, float("nan"), 0.0)}}),
         ([(8, 0, 1, 80), (8, 0, 1, 84)], {}), ([(8, 1, 1, 80), (8, 1, 1, 84)], {}), ([(8, 2, 1, 80)], {}),
         ([(8, 1, 1, 81), (8, 1, 1, 85)], {"info_camera": 0}), ([(8, 0, 1, 80)], {"pieces": {80: -16}}),
         ([(8, 0, 1, 80)], {"pieces": {80: -17}}), ([(8, 0, 1, 80)], {"pieces": {80: -15}}),
         ([(8, 0, 1, 80)], {"pieces": {80: 100}}), ([(8, 1, 1, 81), (8, 1, 2, 85)], {"source_time": 0.5}),
         ([(9, 0, 1, 96), (10, 0, 1, 100)], {}), ([(9, 1, 1, 96), (9, 1, 1, 97), (9, 1, 1, 98)], {}),
         ([(9, 1, 1, 97), (9, 1, 1, 98), (9, 1, 1, 99)], {}), ([(9, 1, 1, 97), (9, 1, 1, 100)], {}),
         ([(9, 1, 1, 98), (9, 1, 1, 97), (9, 1, 1, 99)], {"ents": {1: (0x40000000, 0.0, 0.0), 2: (0, 0.0, 0.0)}}),
         ([(9, 1, 1, 98), (9, 1, 1, 97), (9, 1, 1, 99)], {"ents": {1: (0, 0.0, 0.25), 2: (0, 0.0, 0.0)}}),
         ([(9, 1, 1, 98), (9, 1, 1, 97), (9, 1, 1, 99)], {"ents": {1: (0x3FFFFFFF, 0.0, 0.0), 2: (0, 0.0, 0.0)}}),
         ([(9, 1, 1, 97), (9, 1, 1, 96)], {}), ([(9, 1, 1, 98), (9, 1, 1, 97), (9, 1, 1, 99)], {}),
         ([(9, 1, 1, 98), (9, 1, 1, 97), (9, 1, 1, 99)], {"ents": {1: (0, 0.5, 0.0), 2: (0, 0.5, 0.0)}}),
         ([(9, 1, 1, 97), (9, 1, 1, 98), (9, 1, 1, 99)], {"ents": {1: (0, 0.5, 0.0), 2: (0, 0.0, 0.0)}}), ([(9, 1, 1, 97), (9, 1, 1, 96)], {"info_camera": 0}),
         ([(9, 0, 1, 97), (9, 0, 1, 98)], {"source_time": 0.5}),
         # skipped surfaces, missing techniques, the prelude
         ([(0, 2, 1, 4), (2, 2, 1, 16)], {}), ([(0, 1, 3, 4), (0, 0, 1, 8)], {"technique": (0x142838350,)}),
         ([(0, 0, 1, 4)], {"technique": False}), ([], {}), ([(0, 0, 1, 4)], {"count": 0}),
         ([(0, 0, 1, 4)], {"base_tech": 1}), ([(0, 0, 1, 4)], {"camera_view": 0}),
         ([(0, 0, 1, 4)], {"viewport_dirty": 1}), ([(0, 0, 1, 4)], {"viewport_dirty": 1, "state_viewport": (0, 0, 1280, 720)}),
         ([(0, 0, 1, 4)], {"viewport_dirty": 1, "state_viewport": (0, 0, 1280, 700)}),
         ([(0, 0, 1, 4)], {"viewport_dirty": 1, "state_viewport": (0, 0, 1000, 720)}),
         ([(0, 0, 1, 4)], {"viewport_dirty": 1, "state_viewport": (0, 9, 1280, 720)}),
         ([(0, 0, 1, 4)], {"null_ps": True}), ([(0, 0, 1, 4)], {"depth_hack": 0x40000000}),
         ([(0, 0, 1, 4)], {"view_info": False}), ([(0, 0, 1, 4)], {"ps_bound": True}),
         ([(0, 0, 1, 4)], {"float_time": -3.25}), ([(0, 0, 1, 4)], {"float_time": 3.0e9}),
         ([(0, 0, 1, 4)], {"float_time": float("nan")}),
         ([(2, 0, 1, 16)], {"pass_counts": (0, 0, 0)}), ([(2, 0, 1, 16)], {"pass_counts": (1, 1, 4), "arg_types": (0, 1, 2, 3, 3, 0)}),
         ([(2, 0, 1, 16)], {"pass_counts": (0, 2, 2), "arg_types": (3, 3, 4, 3)}),
         ([(0, 0, 1, 4)], {"pass_counts": (3, 0, 0), "arg_types": (3, 4, 3)}),
         ([(4, 0, 1, 24)], {"pass_counts": (0, 0, 2)}), ([(4, 0, 1, 24)], {"pass_counts": (0, 0, 0)}),
         # mixed lists: each type's run ends where the key changes
         ([(0, 0, 1, 4), (2, 0, 1, 16), (5, 0, 1, 32), (6, 1, 2, 64), (8, 1, 1, 80), (9, 1, 1, 96), (0, 1, 3, 8)], {}),
     )},
])


# ---- gfx_d3d/rb_draw3d.cpp: RB_StandardDrawCommands (140718370) -------------------------------------------------------
SDC_LOG = B11_BASE + 0xA000         # every call, in order, with its arguments (compared memory)
SDC_VIEW = B11_BASE + 0x8000        # the GfxViewInfo (0xC70 bytes)
SDC_DATA = BACKEND_BSS_OBJ          # backEndData: shadowableLightHasShadowMap +0x4A6C98, workerData +0x4BEA60,
                                    # endFence +0x4BE9E0, spotShadowCount +0x4D6500
SDC_LIT_RET = B11_BASE + 0x9F30     # what each faked RB_DrawLitCommandBuffer returns, in turn
_sdc = {}


def _sdc_log(data):
    _sdc["m"].program_write(SDC_LOG + _sdc["used"], data)
    _sdc["used"] += len(data)


def _sdc_fake(tag, *kinds, ret=None):
    """kinds per argument: q value, i 32-bit value, b byte, c context (16 bytes), s string, d a GfxCmdBuf's device,
    - not logged; arguments after the fourth come from the stack."""
    regs = (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)

    def fake(mu):
        out = tag
        sp = mu.reg_read(X.UC_X86_REG_RSP)
        for n, kind in enumerate(kinds):
            value = mu.reg_read(regs[n]) if n < 4 else struct.unpack("<Q", bytes(mu.mem_read(sp + 8 * (n + 1), 8)))[0]
            if kind == "q":
                out += struct.pack("<Q", value)
            elif kind == "i":
                out += struct.pack("<I", value & 0xFFFFFFFF)
            elif kind == "b":
                out += struct.pack("<B", value & 0xFF)
            elif kind == "c":
                out += bytes(mu.mem_read(value, 16))
            elif kind == "s":
                data = bytes(mu.mem_read(value, 48))
                out += data[:data.index(b"\0") + 1]
            elif kind == "d":
                out += bytes(mu.mem_read(value, 8))
        _sdc_log(out)
        if ret is not None:
            return ret(mu)
    return fake


def _sdc_lit_ret(mu):
    n = _sdc.setdefault("lit", 0)
    _sdc["lit"] = n + 1
    return struct.unpack("<i", bytes(mu.mem_read(SDC_LIT_RET + 4 * (n % 16), 4)))[0]


def _sdc_import(tag):
    def model(m, mu):
        _sdc_log(tag + struct.pack("<Q", mu.reg_read(X.UC_X86_REG_RCX)))
        mu.reg_write(X.UC_X86_REG_RAX, 0)
    return model


SDC_IMPORTS = {"kernel32.dll!EnterCriticalSection": (_sdc_import(b"ENTR"), 1),
               "kernel32.dll!LeaveCriticalSection": (_sdc_import(b"LEAV"), 1)}
SDC_SIGS = {("ID3D11DeviceContext", 58 * 8): "pi", ("ID3D11DeviceContext", 28 * 8): "p", ("IUnknown", 2 * 8): ""}


def sdc_setup(extra=0, shadows=1, sun_map=1, spots=2, valid=(), full_screen=0, rt=7, need_resolve=1, counts=None,
              lit=(1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0), developer=0, developer_type=6, sun=1, queries=None,
              waypoints_post=0, post_blur=0, next_fence=3, view_index=1, client=1, tess=0):
    """valid: the command buffer types a worker recorded. counts: {drawList: drawSurfCount}. lit: what the faked
    RB_DrawLitCommandBuffer calls return in turn. queries: {index: (enabled, localClientNum)}."""
    def setup(w):
        _sdc.update(m=w.m, used=0, lit=0)
        model = ComModel(SDC_SIGS)
        model.install(w.m)
        w.write(DX_VA + 0x10, struct.pack("<Q", model.new("ID3D11DeviceContext")))          # dx.context
        drawlists = bytearray(0x38 * 24)
        for index, count in (counts or {0x12: 3, 0xF: 2, 0x14: 1, 0x15: 4}).items():
            drawlists[0x38 * index + 8:0x38 * index + 12] = struct.pack("<I", count)
        view = bytearray(0xC70)
        view[0x150:0x160] = struct.pack("<4i", 10, 20, 640, 360)                             # sceneViewport
        view[0x194:0x1A4] = struct.pack("<iiii", shadows, client, view_index, full_screen)
        view[0x788:0x790] = struct.pack("<Q", 0x788788)                                     # cmds
        view[0x7A0:0x7B0] = struct.pack("<QQ", w.alloc(bytes(drawlists)), w.alloc(bytes(0xF20) + struct.pack("<Q", SDC_DATA)))
        view[0x7B4] = rt                                                                     # sceneComposition.mainSceneMSAA
        view[0x980] = extra
        view[0xC53], view[0xC54] = post_blur, waypoints_post
        view[0xC5C] = need_resolve
        w.write(SDC_VIEW, bytes(view))
        w.write(0x14283E658, struct.pack("<Q", SDC_DATA))                                   # backEndData
        world = bytearray(0x400)
        world[0x128:0x12C] = struct.pack("<I", 5)                                            # sunPrimaryLightIndex
        world[0x350] = sun
        world[0x3B0:0x3BC] = struct.pack("<3f", 100.0, -200.0, 50.0)                         # sun.sunFxPosition
        w.write(0x1428383F8, struct.pack("<Q", w.alloc(bytes(world))))
        w.u8(SDC_DATA + 0x4A6C98 + 5, sun_map)
        w.u32(SDC_DATA + 0x4D6500, spots)
        worker = SDC_DATA + 0x4BEA60 + 0x4A8 * view_index
        for t in range(33):
            w.u32(worker + 4 * t, int(t in valid))
            slot = w.alloc(struct.pack("<Q", model.new("IUnknown")))
            w.write(worker + 0x88 + 0x18 * t, struct.pack("<QQ", 0x0D0D, slot))
        w.write(SDC_LIT_RET, struct.pack("<16i", *(list(lit) + [0] * (16 - len(lit)))))
        for i in range(40):
            enabled, owner = (queries or {3: (1, client), 7: (1, client ^ 1), 9: (0, client)}).get(i, (0, -1))
            w.write(0x142C3EDD0 + 0x38 * i, struct.pack("<BBBB3fffii", enabled, 0, 0, 0, 1.0, 2.0, 3.0, 0.0, 0.125 * i, owner, 0))
        for i in range(4):
            w.write(0x143BF9000 + 0x20 * i, struct.pack("<7fHH", 0.1, 0.2, 0.3, 0.4, 0, 0.5, 0.6, 11 + i, 0))
        w.write(SOURCE_STATE + 0x1AE0, struct.pack("<Q", w.alloc(bytes(0x110) + struct.pack("<3f", 0.25, 0.5, -0.75))))
        for i in range(8):
            w.write(0x14282E4E8 + 8 * i, struct.pack("<Q", model.new("IUnknown")))          # dx.fencePool
        w.u32(0x14282E528, next_fence)
        w.u32(0x142C3E628, tess)                                                              # tess.indexCount
        value = developer
        if developer_type == 8:
            value = w.alloc(str(developer).encode() + b"\0")
        write_dvar(w, 0x1427E71D8, VID_DVARS, True, developer_type, value)
        for i in range(8):
            w.write(RENDER_TARGETS + 0x20 * i, struct.pack("<QQQHHI", 0x7000 + i, 0, 0, 100 + i, 50 + i, 0))
        w.write(0x14091DEF0, struct.pack("<QQ", SOURCE_STATE, CMD_BUF_STATE))
    return setup


def _sdc_query_sprite(mu):
    _sdc_log(b"QSPR" + struct.pack("<Q", mu.reg_read(X.UC_X86_REG_RCX)))
    _sdc["m"].program_write(0x142C3E628, struct.pack("<I", 6))  # a sprite leaves indices in tess


SDC_FAKES = {
    "RB_UI3D_RenderToTexture": _sdc_fake(b"UI3D", "q", "q", "q"), "RB_SonarRenderToTexture": _sdc_fake(b"SONR", "q", "q"),
    "Sys_AssistAndWaitWorkerCmdInternal": _sdc_fake(b"WAIT", "q"), "R_DrawSunShadowMap": _sdc_fake(b"SUNS", "q", "i", "d"),
    "R_DrawSpotShadowMap": _sdc_fake(b"SPOT", "q", "i", "d"), "R_SetAndClearSceneTarget": _sdc_fake(b"SCTG", "q"),
    "RB_DrawLitCommandBuffer": _sdc_fake(b"LIT_", "q", "q", "b", "i", "-", "i", "s", "i", ret=_sdc_lit_ret),
    "RB_DrawMiscCommandBuffer": _sdc_fake(b"MISC", "q", "q", "b", "-", "s", "i"),
    "R_SetRenderTarget": _sdc_fake(b"SETR", "c", "b"), "R_DepthPrepass": _sdc_fake(b"DPRE", "q", "d"),
    "R_Resolve": _sdc_fake(b"RSLV", "c", "q"), "R_ResolveFloatZ": _sdc_fake(b"RSLZ", "c"), "RB_SSAO": _sdc_fake(b"SSAO", "q"),
    "R_InitCmdBufState": _sdc_fake(b"ICBS", "q", "q"), "R_ShutdownCmdBufState": _sdc_fake(b"SCBS", "q"),
    "R_InitCmdBufSourceState": _sdc_fake(b"ICSS", "q", "q", "i"), "R_BeginView": _sdc_fake(b"BVIW", "q", "q", "q"),
    "RB_SetIdentity": _sdc_fake(b"IDNT"), "RB_DrawOcclusionQuerySprite": _sdc_query_sprite,
    "RB_EndTessSurface": lambda mu: (_sdc_log(b"ENDT"), _sdc["m"].program_write(0x142C3E628, bytes(4)))[0],
    "RB_DrawCoronas": _sdc_fake(b"CORO", "i"), "va": _sdc_fake(b"VA__", "s", "s"),
    "R_DrawEmissiveFX": _sdc_fake(b"EMFX", "q", "d"), "R_DrawTransPostFX": _sdc_fake(b"TPFX", "q", "d"),
    "R_DrawViewmodelFX": _sdc_fake(b"VMFX", "q", "d"), "R_DrawViewModelTrans": _sdc_fake(b"VMTR", "q", "d"),
    "R_DrawSuperflare": _sdc_fake(b"SFLR", "q", "b", "i"), "RB_DrawWaypoints": _sdc_fake(b"WAYP", "q", "b"),
    "R_DrawPostBlur": _sdc_fake(b"PBLR", "q", "b"), "Store_Set3DView": _sdc_fake(b"S3DV", "q"),
    "RB_BloomLDR": _sdc_fake(b"BLOM", "q"),
}
CASES.extend([
    {"name": "RB_StandardDrawCommands", "ret": "void", "builds": STORE, "imports": SDC_IMPORTS, "fakes": SDC_FAKES,
     "inputs": [{"args": [SDC_VIEW], "setup": sdc_setup(**kw)} for kw in (
         {}, {"extra": 1}, {"shadows": 0}, {"shadows": 2}, {"sun_map": 0}, {"spots": 0}, {"spots": 4},
         {"valid": (0x1a, 0x1b, 0x1c, 0x1d)}, {"valid": (0x1b, 0x1d)}, {"valid": (0x20,)}, {"valid": (0x20,), "extra": 1},
         {"valid": (0x15, 0x12, 0x16, 0x18)}, {"valid": (0x15,)}, {"valid": (0x18,), "counts": {0x15: 1}},
         {"counts": {}}, {"counts": {0x12: 1}}, {"counts": {0xF: 1, 0x14: 1}},
         {"need_resolve": 0}, {"need_resolve": 0, "extra": 1}, {"full_screen": 1}, {"full_screen": 1, "extra": 1},
         {"rt": 4}, {"rt": 4, "extra": 1}, {"rt": 2},
         {"lit": (0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0)}, {"lit": (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2)},
         {"lit": (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)}, {"lit": (0, 0, 0, 0, 0, 0, 0, 3, -1, -1, -1, 0, 0)},
         {"lit": (0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0), "extra": 1},
         {"developer": 1}, {"developer": 2, "developer_type": 7}, {"developer": 1, "developer_type": 1},
         {"developer": 1, "developer_type": 2}, {"developer": 0, "developer_type": 2}, {"developer": 1, "developer_type": 8},
         {"developer": 0, "developer_type": 8}, {"sun": 0}, {"sun": 0, "queries": {}}, {"queries": {0: (0, 1)}, "tess": 6}, {"queries": {0: (0, 1)}, "tess": 6, "sun": 0},
         {"queries": {0: (1, 1), 39: (1, 1)}}, {"queries": {5: (1, 0)}}, {"client": 0, "view_index": 0},
         {"waypoints_post": 1}, {"post_blur": 1}, {"waypoints_post": 1, "post_blur": 1}, {"next_fence": 7}, {"next_fence": 0},
     )]},
])


# ---- WebM/WebM_capture_pc.cpp: WebM_Capture_CreateTargets (1404B0E60), WebM_Capture_Init (1404B0F70) ---------------
WEBM_LOG = B11_BASE + 0xA000        # the vertex data CreateBuffer was given (compared memory)
WEBM_SIGS = {("ID3D11Device", s * 8): sig for s, sig in (
    (3, "ppp"), (5, "ppp"), (9, "ppp"), (11, "pipqp"), (12, "pqpp"), (15, "pqpp"), (20, "pp"), (21, "pp"), (22, "pp"))}
WEBM_DUMPS = {("ID3D11Device", s * 8): d for s, d in (
    (3, {0: 20}), (5, {0: 0x2c}), (9, {1: 12}), (12, {0: 16}), (15, {0: 16}), (20, {0: 0x108}),
    (21, {0: 0x34}), (22, {0: 0x28}))}


def _webm_elements(call):
    """CreateInputLayout's elements, each semantic name by its text (the original's and the reconstruction's string
    literals are at different addresses)."""
    out = b""
    for i in range(call.arg(1)):
        element = bytes(call.mu.mem_read(call.arg(0) + 0x20 * i, 0x20))
        name = struct.unpack("<Q", element[:8])[0]
        text = bytes(call.mu.mem_read(name, 16))
        out += text[:text.index(b"\0") + 1] + element[8:]
    call.write(WEBM_LOG + 0x60, out)


def _webm_created(kind, log_init=False):
    def result(call):
        if call.offset == 11 * 8:
            _webm_elements(call)
        if log_init:
            sysmem = struct.unpack("<Q", bytes(call.mu.mem_read(call.arg(1), 8)))[0]
            call.write(WEBM_LOG, bytes(call.mu.mem_read(sysmem, 80)) + bytes(call.mu.mem_read(call.arg(1) + 8, 8)))
        call.out_object(len([c for c in WEBM_SIGS[("ID3D11Device", call.offset)] if c]) - 1, kind)
        return 0
    return result


def webm_setup(view=False, width=1280, height=720, frames=5, null_device=False):
    def setup(w):
        model = ComModel(WEBM_SIGS, dumps=WEBM_DUMPS)
        model.install(w.m)
        for slot, kind in ((3, "ID3D11Resource"), (5, "ID3D11Resource"), (9, "ID3D11View"), (11, "ID3D11InputLayout"),
                           (12, "ID3D11Shader"), (15, "ID3D11Shader"), (20, "ID3D11State"), (21, "ID3D11State"),
                           (22, "ID3D11State")):
            model.results[("ID3D11Device", slot * 8)] = _webm_created(kind, log_init=slot == 3)
        w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device")))
        w.u32(0x144261AF0, width)
        w.u32(0x144261B64, height)
        w.write(0x144261B00, bytes(0x60))
        if view:
            w.write(0x144261B50, struct.pack("<Q", 0x5B50))
        w.u32(0x144261B58, frames)
        w.write(0x1421ED5E8, struct.pack("<Q", 0))
    return setup


def _webm_event(m, mu):
    mu.reg_write(X.UC_X86_REG_RAX, 0xE7E7 + mu.reg_read(X.UC_X86_REG_RCX) + 2 * mu.reg_read(X.UC_X86_REG_RDX)
                 + 4 * mu.reg_read(X.UC_X86_REG_R8) + 8 * mu.reg_read(X.UC_X86_REG_R9))


CASES.extend([
    {"name": "WebM_Capture_CreateTargets", "ret": "void", "builds": STORE,
     "inputs": [{"args": [], "setup": webm_setup(**kw)} for kw in (
         {}, {"view": True}, {"width": 640, "height": 360}, {"width": 0, "height": 0}, {"width": -1, "height": 7},
         {"frames": 0},
     )]},
    {"name": "WebM_Capture_Init", "ret": "void", "builds": STORE,
     "imports": {"kernel32.dll!CreateEventA": (_webm_event, 4)},
     "inputs": [{"args": [], "setup": webm_setup()}]},
])


# ---- WebM/WebM_capture_pc.cpp: WebM_Capture_Thread (1404B11E0), Sys_SetWebMStreamingEvent (1404B15A0) -------------
WEBM_PIXELS = B11_BASE + 0xC000     # the mapped staging texture's bytes
WEBM_PLANES = B11_BASE + 0xE000     # Y, then U, then V (compared memory)
WEBM_TICKS = B11_BASE + 0x9F40      # what each faked Sys_PerformanceCounter call returns, in turn
_webm = {}


def _webm_counter(mu):
    n = _webm["ticks"]
    _webm["ticks"] = n + 1
    return struct.unpack("<q", bytes(mu.mem_read(WEBM_TICKS + 8 * min(n, 15), 8)))[0]


def _webm_add_frame(mu):
    """The encoder input: the planes' pointers and sizes are logged by observe; the stop flag goes up after the
    case's frame count."""
    _webm["frames"] += 1
    if _webm["frames"] >= _webm["stop_after"]:
        _webm["m"].program_write(0x1421E45C4, b"\x01")


def _webm_import(tag, ret=0):
    def model(m, mu):
        m.program_write(WEBM_PLANES - 0x100 + 8 * (_webm.setdefault("imports", 0) % 32),
                        tag + struct.pack("<I", mu.reg_read(X.UC_X86_REG_RCX) & 0xFFFFFFFF))
        _webm["imports"] += 1
        mu.reg_write(X.UC_X86_REG_RAX, ret)
    return model


def webm_thread_setup(width=8, height=4, frames=2, stop=0, unpaced=0, seen=0, fps=24, ticks_per_ms=1.0,
                      ticks=(0, 10, 20, 100, 110, 200, 300, 400), frame=3, pixels=None):
    def setup(w):
        _webm.update(m=w.m, ticks=0, frames=0, stop_after=frames, imports=0)
        model = ComModel({("ID3D11DeviceContext", 14 * 8): "piiip", ("ID3D11DeviceContext", 15 * 8): "pi"})
        model.install(w.m)
        model.results[("ID3D11DeviceContext", 14 * 8)] = (
            lambda call: (call.write(call.arg(4), struct.pack("<QII", WEBM_PIXELS, 0x7777, 0)), 0)[1])
        w.write(DX_VA + 0x10, struct.pack("<Q", model.new("ID3D11DeviceContext")))
        w.write(0x144261B40, struct.pack("<QQ", model.new("ID3D11Resource"), model.new("ID3D11Resource")))
        w.u32(0x144261AF0, width)
        w.u32(0x144261B64, height)
        w.u32(0x144261AFC, frame)
        w.u8(0x1421E45C4, stop)
        w.u8(0x14421181C, unpaced)
        w.u8(0x14421181D, seen)
        w.u8(0x1421E2467, 1)
        w.u32(0x140A678D8, fps)
        w.write(0x140A4A5C0, struct.pack("<f", ticks_per_ms))
        w.write(WEBM_TICKS, struct.pack("<16q", *(list(ticks) + [ticks[-1]] * (16 - len(ticks)))))
        size = max(0, width) * max(0, height)
        data = pixels or bytes((i * 37 + 11) & 0xFF for i in range(0x2000))
        w.write(WEBM_PIXELS, data[:0x2000])
        w.write(WEBM_PLANES, bytes(0x1000))
        w.write(0x1421ED5D0, struct.pack("<QQQ", WEBM_PLANES, WEBM_PLANES + 0x400, WEBM_PLANES + 0x600))
        w.write(0x1421E45C8, struct.pack("<Q", 0x1404B0E60))     # the encoder input: faked below
        w.write(0x1421ED5E8, struct.pack("<Q", 0xE7E7))
    return setup


def webm_job_setup(result, size):
    batch = b10_depth_cb_setup(32, size)

    def setup(w):
        batch(w)
        _webm["result"] = result
    return setup


CASES.extend([
    {"name": "WebM_Capture_Thread", "ret": "int", "builds": STORE,
     "imports": {"kernel32.dll!Sleep": (_webm_import(b"SLEP"), 1),
                 "kernel32.dll!WaitForSingleObject": (_webm_import(b"WAIT"), 2),
                 "kernel32.dll!EnterCriticalSection": (_webm_import(b"ENTR"), 1),
                 "kernel32.dll!LeaveCriticalSection": (_webm_import(b"LEAV"), 1)},
     "fakes": {"Sys_PerformanceCounter": _webm_counter, "WebM_Capture_CreateTargets": _webm_add_frame},
     "observe": {"WebM_Capture_CreateTargets": "qqqiii"},
     "inputs": [{"args": [0x1234, 0x5678], "setup": webm_thread_setup(**kw)} for kw in (
         {}, {"frames": 1}, {"frames": 3}, {"stop": 1}, {"unpaced": 1}, {"unpaced": 1, "seen": 1}, {"seen": 1},
         {"fps": 60}, {"fps": 1}, {"fps": 0}, {"fps": -24}, {"ticks_per_ms": 0.25}, {"ticks_per_ms": 1000.0},
         {"ticks": (0, -5, 0, 10)}, {"ticks": (0, -(1 << 62), 0, 0)}, {"ticks": (100, 99, 200)},
         {"ticks": (0, 41, 50, 92)}, {"ticks": (0, 42, 50, 50)},
         {"width": 2, "height": 2}, {"width": 7, "height": 5}, {"width": 1, "height": 1}, {"width": 0, "height": 4},
         {"width": -4, "height": 4}, {"width": 8, "height": 0}, {"width": 8, "height": -2}, {"width": 16, "height": 6},
         {"width": 9, "height": 3}, {"frame": 0}, {"frame": -1}, {"pixels": bytes([0xFF] * 0x2000)},
     )]},
    {"name": "yuv420_captureCallback", "ret": "int", "builds": STORE,
     "fakes": {"WebM_Capture_Thread": lambda mu: mu.reg_write(X.UC_X86_REG_RAX, _webm["result"]),
               "jqFreeBatchData": lambda mu: None},
     "observe": {"WebM_Capture_Thread": "", "jqFreeBatchData": "q"},
     "inputs": [{"args": [B10_JQ_BATCH_OBJ], "setup": webm_job_setup(result, size)}
                for result in (0, 1) for size in (4, 0xD0, 0xD1, 0x200)]},
    {"name": "Sys_SetWebMStreamingEvent", "ret": "void", "builds": STORE,
     "imports": {"kernel32.dll!SetEvent": (_webm_import(b"SETE", 1), 1)},
     "inputs": [{"args": [], "setup": webm_thread_setup()}]},
])


# ---- WebM/WebM_capture_pc.cpp: WebM_Capture_Frame (1404B15B0) ----------------------------------------------------------
CAP_SIGS = {("ID3D11DeviceContext", s * 8): sig for s, sig in (
    (89, "ipp"), (73, "iip"), (76, "ppp"), (74, "ppp"), (75, "iip"), (94, "p"), (92, "pp"), (91, "ppp"), (78, "p"),
    (95, "pp"), (47, "pp"), (44, "ip"), (33, "ipp"), (8, "iip"), (11, "ppi"), (9, "ppi"), (43, "p"), (36, "pi"),
    (35, "ppi"), (17, "p"), (24, "i"), (18, "iippp"), (13, "ii"), (10, "iip"))}
CAP_SIGS.update({("ID3D11View", 7 * 8): "p", ("ID3D11View", 2 * 8): "", ("ID3D11Resource", 2 * 8): "",
                 ("IUnknown", 2 * 8): ""})
CAP_DUMPS = {("ID3D11DeviceContext", s * 8): d for s, d in (
    (44, {1: 24}), (33, {1: 8}), (8, {2: 8}), (18, {2: 8, 3: 4, 4: 4}), (10, {2: 8}), (35, {1: 16}))}
_CAP_OUTS = {89: (1, 2), 73: (2,), 76: (0, 1), 74: (0, 1), 75: (2,), 94: (0,), 92: (0,), 91: (0,), 78: (0,)}


def cap_setup(enabled=1, unpaced=0, seen=1, skip=0, interval=2, frame_count=3, width=640, height=360, missing=(),
              seen_after=None, unpaced_after=None):
    """missing: the saved-state slots (by method) that hand back null. seen_after / unpaced_after: the Sleep call after
    which the capture thread sets store_webmCaptureUnpacedSeen / clears store_webmCaptureUnpaced."""
    def setup(w):
        _webm.update(m=w.m, sleeps=0, imports=0)
        model = ComModel(CAP_SIGS, dumps=CAP_DUMPS)
        model.install(w.m)
        for slot, outs in _CAP_OUTS.items():
            def result(call, slot=slot, outs=outs):
                for i in outs:
                    if slot in missing:
                        call.write(call.arg(i), bytes(8))
                    else:
                        call.out_object(i, "IUnknown")
                if slot == 92:
                    call.write(call.arg(1), struct.pack("<I", 0x55))
                if slot == 91:
                    call.write(call.arg(1), struct.pack("<4f", 0.25, 0.5, 0.75, 1.0))
                    call.write(call.arg(2), struct.pack("<I", 0xF0F0F0F0))
                return 0
            model.results[("ID3D11DeviceContext", slot * 8)] = result
        model.results[("ID3D11DeviceContext", 95 * 8)] = lambda call: (
            call.write(call.arg(0), struct.pack("<I", 2)),
            call.write(call.arg(1), struct.pack("<12f", 0, 0, 1280, 720, 0, 1, 5, 6, 7, 8, 0, 1)), 0)[2]
        model.results[("ID3D11View", 7 * 8)] = lambda call: (call.out_object(0, "ID3D11Resource"), 0)[1]
        w.write(DX_VA + 0x10, struct.pack("<Q", model.new("ID3D11DeviceContext")))
        image = w.alloc(struct.pack("<Q", model.new("ID3D11View")) + bytes(0x38))
        w.write(RENDER_TARGETS + 0x20 * 2 + 8, struct.pack("<Q", model.new("ID3D11View")))
        w.write(RENDER_TARGETS + 0x20 * 7, struct.pack("<Q", image))
        for i, va in enumerate(range(0x144261B00, 0x144261B38, 8)):
            w.write(va, struct.pack("<Q", 0xB000 + i))
        w.write(0x144261B38, struct.pack("<QQQQQ", 0xB38, 0xB40, 0xB48, 0, 0xB50))
        w.u32(0x144261AF0, width)
        w.u32(0x144261B64, height)
        w.u32(0x144261AF4, skip)
        w.u32(0x144261B60, interval)
        w.u32(0x144261B58, frame_count)
        w.u32(0x144261AFC, 7)
        w.u8(0x1421E2467, enabled)
        w.u8(0x14421181C, unpaced)
        w.u8(0x14421181D, seen)
        w.write(0x1421ED5E8, struct.pack("<Q", 0xE7E7))
        _webm["seen_after"], _webm["unpaced_after"] = seen_after, unpaced_after
    return setup


def _cap_sleep(m, mu):
    _webm["sleeps"] += 1
    if _webm["sleeps"] == _webm["seen_after"]:
        m.program_write(0x14421181D, b"\x01")
    if _webm["sleeps"] == _webm["unpaced_after"]:
        m.program_write(0x14421181C, b"\x00")
    _webm_import(b"SLEP")(m, mu)


CASES.extend([
    {"name": "WebM_Capture_Frame", "ret": "void", "builds": STORE,
     "imports": {"kernel32.dll!Sleep": (_cap_sleep, 1), "kernel32.dll!SetEvent": (_webm_import(b"SETE", 1), 1),
                 "kernel32.dll!EnterCriticalSection": (_webm_import(b"ENTR"), 1),
                 "kernel32.dll!LeaveCriticalSection": (_webm_import(b"LEAV"), 1)},
     "inputs": [{"args": [], "setup": cap_setup(**kw)} for kw in (
         {}, {"enabled": 0}, {"seen": 0}, {"frame_count": 0}, {"frame_count": 1}, {"frame_count": 2},
         {"frame_count": -1}, {"width": 1, "height": 1}, {"width": -3, "height": 0},
         {"missing": (89,)}, {"missing": (73, 76)}, {"missing": (74, 75, 94)}, {"missing": (92, 91, 78)},
         {"missing": tuple(_CAP_OUTS)},
         # unpaced: the interval, then waiting for the thread
         {"unpaced": 1, "skip": 0, "interval": 2}, {"unpaced": 1, "skip": 1, "interval": 2},
         {"unpaced": 1, "skip": 5, "interval": 2}, {"unpaced": 1, "skip": -1, "interval": 0},
         {"unpaced": 1, "skip": 1, "interval": 2, "seen": 0, "seen_after": 1},
         {"unpaced": 1, "skip": 1, "interval": 2, "seen": 0, "seen_after": 3},
         {"unpaced": 1, "skip": 1, "interval": 2, "seen": 0, "unpaced_after": 2},
         {"unpaced": 1, "skip": 1, "interval": 2, "seen": 1, "frame_count": 0},
     )]},
])


# ---- WebM/vp8dec_webm.cpp: WebM_UpdateImageTexture (1404869E0), WebM_Frame (140486D00), WebM_FrameAllAutoFrames
# (140487390), WebM_Clear (1404879E0) ------------------------------------------------------------------------------
PLAY_BASE = OBJECTS + 0x120000
PLAY_IMAGE = PLAY_BASE               # a GfxImage (0x68 bytes)
PLAY_PLAYBACK = PLAY_BASE + 0x1000   # a webmPlayback (0xE9F8 bytes)
PLAY_FRAMES = PLAY_BASE + 0x10000    # webmFrame entries, 0x40 apart
PLAY_PIXELS = PLAY_BASE + 0x11000    # each frame's planes, 0x400 apart
PLAY_MAPPED = PLAY_BASE + 0x14000    # what Map hands out (compared memory)
PLAY_LOG = PLAY_BASE + 0x1F000       # the imports' and callbacks' log, in order (compared memory)
PLAY_SIGS = {("ID3D11Device", 5 * 8): "ppp", ("ID3D11Device", 7 * 8): "ppp",
             ("ID3D11DeviceContext", 14 * 8): "piiip", ("ID3D11DeviceContext", 15 * 8): "pi",
             ("ID3D11View", 7 * 8): "p", ("ID3D11View", 2 * 8): "", ("ID3D11Resource", 10 * 8): "p",
             ("ID3D11Resource", 2 * 8): ""}
PLAY_DUMPS = {("ID3D11Device", 5 * 8): {0: 0x2c}, ("ID3D11Device", 7 * 8): {1: 0x18}}
_play = {}


def _play_log(tag, value=0):
    n = _play["log"]
    _play["log"] = n + 1
    _play["m"].program_write(PLAY_LOG + 0x10 * (n % 0x100), tag + struct.pack("<IQ", n, value & ((1 << 64) - 1)))


def _play_import(tag):
    def model(m, mu):
        _play_log(tag, mu.reg_read(X.UC_X86_REG_RCX))
        if tag == b"SLEP":
            _play["sleeps"] += 1
            if _play["sleeps"] >= _play["sleeps_until_free"]:
                for va in _play["free_on_sleep"]:
                    m.program_write(va, bytes(4))
                for va in _play.get("free_lock", ()):
                    m.program_write(va, bytes(8))
        if tag == b"LEAV":
            for va in _play.get("contend_on_leave", ()):
                m.program_write(va, struct.pack("<i", 1))
        mu.reg_write(X.UC_X86_REG_RAX, 0)
    return model


PLAY_IMPORTS = {"kernel32.dll!Sleep": (_play_import(b"SLEP"), 1),
                "kernel32.dll!EnterCriticalSection": (_play_import(b"ENTR"), 1),
                "kernel32.dll!LeaveCriticalSection": (_play_import(b"LEAV"), 1)}


def _play_counter(mu):
    n = _play["ticks"]
    _play["ticks"] = n + 1
    ticks = _play["tick_values"]
    return ticks[min(n, len(ticks) - 1)]


def _play_time_callback(mu):
    _play_log(b"TIME", mu.reg_read(X.UC_X86_REG_RCX))
    n = _play["callback_times"]
    _play["callback_index"] += 1
    return n[min(_play["callback_index"] - 1, len(n) - 1)]


def _play_clip_callback(mu):
    _play_log(b"CLIP", mu.reg_read(X.UC_X86_REG_RDX))


def play_model(w, desc=None, map_hr=0, pitch=16, dumps=None, sigs=None):
    """The image's view, its texture (GetDesc reports desc: (cpu flags, width, height), or the image's own size with
    CPU write access), the device's creates and the context's Map / Unmap."""
    model = ComModel({**PLAY_SIGS, **(sigs or {})}, dumps=dumps or PLAY_DUMPS)
    model.install(w.m)

    def get_desc(call):
        if desc is None:
            width, height = struct.unpack("<HH", bytes(call.mu.mem_read(PLAY_IMAGE + 0x18, 4)))
            cpu = 0x10000
        else:
            cpu, width, height = desc
        call.write(call.arg(0), struct.pack("<11I", width, height, 1, 1, 0x41, 1, 0, 2, 8, cpu, 0))
        return None
    model.results[("ID3D11View", 7 * 8)] = lambda call: (call.out_object(0, "ID3D11Resource"), 0)[1]
    model.results[("ID3D11Resource", 10 * 8)] = get_desc
    model.results[("ID3D11Device", 5 * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), 0)[1]
    model.results[("ID3D11Device", 7 * 8)] = lambda call: (call.out_object(2, "ID3D11View"), 0)[1]
    model.results[("ID3D11DeviceContext", 14 * 8)] = lambda call: (
        call.write(call.arg(4), struct.pack("<QII", PLAY_MAPPED, pitch, 0)), map_hr)[1]
    w.write(DX_VA + 0x8, struct.pack("<Q", model.new("ID3D11Device")))
    w.write(DX_VA + 0x10, struct.pack("<Q", model.new("ID3D11DeviceContext")))
    return model


def _play_reset(w, sleeps_until_free=1, free_on_sleep=(), ticks=(1000,), callback_times=(0,)):
    _play.update(m=w.m, log=0, sleeps=0, sleeps_until_free=sleeps_until_free, free_on_sleep=list(free_on_sleep),
                 ticks=0, tick_values=list(ticks), callback_times=list(callback_times), callback_index=0)
    w.write(PLAY_LOG, bytes(0x1000))
    w.write(PLAY_MAPPED, bytes((i * 29 + 3) & 0xFF for i in range(0x800)))


def play_image(w, model, width=12, height=4, view=True):
    w.write(PLAY_IMAGE, bytes(0x68))
    if view:
        w.write(PLAY_IMAGE, struct.pack("<Q", model.new("ID3D11View")))
    w.write(PLAY_IMAGE + 0x18, struct.pack("<HH", width & 0xFFFF, height & 0xFFFF))


CASES.extend([
    {"name": "WebM_UpdateImageTexture", "ret": "void", "builds": STORE, "imports": PLAY_IMPORTS,
     "inputs": [{"args": [PLAY_IMAGE if kw.get("image", True) else 0],
                 "setup": (lambda kw: lambda w: (_play_reset(w), play_image(
                     w, play_model(w, desc=kw.get("desc")), width=kw.get("width", 12), height=kw.get("height", 4),
                     view=kw.get("view", True))))(kw)} for kw in (
         {}, {"image": False}, {"view": False}, {"desc": (0, 12, 4)}, {"desc": (0x10000, 11, 4)},
         {"desc": (0x10000, 12, 5)}, {"desc": (0x30000, 12, 4)}, {"desc": (0x10000, 0, 0)}, {"width": 0, "height": 0},
         {"width": 0xFFFF, "height": 0x8001, "desc": (0x10000, 0xFFFF, 0x8001)}, {"width": 0xFFFF, "height": 2},
     )]},
])


def play_frame_setup(frames=((10, True),), stopped=0, playing=1, last_frame=-1, frame_num=3, image=True, clip=0,
                     start=900, fixed=0, desired=0, tolerance=0, time_callback=False, clip_callback=False,
                     shown=0, free=1, decoded_count=5, frame_time=0.5, ticks=(1000,), callback_times=(0,), width=8,
                     height=4, stride=10, pitch=16, desc=None, contended=False, ticks_per_ms=1.0, map_hr=0,
                     no_queue=False, write_held=False, contend_on_leave=False, write_on_leave=False):
    """frames: (time ms, has pixels[, clip[, width, height, stride]]) oldest first. shown / free: how many entries
    the shown and free lists start with."""
    def setup(w):
        _play_reset(w, sleeps_until_free=2, free_on_sleep=(PLAY_PLAYBACK + 0xE9EC,) if contended else (),
                    ticks=ticks, callback_times=callback_times)
        _play.update(free_lock=(PLAY_PLAYBACK + 0xE9EC,) if write_held or contend_on_leave or write_on_leave else (),
                     contend_on_leave=((PLAY_PLAYBACK + 0xE9EC,) if contend_on_leave else ())
                     + ((PLAY_PLAYBACK + 0xE9F0,) if write_on_leave else ()))
        model = play_model(w, desc=desc, map_hr=map_hr, pitch=pitch)
        play_image(w, model, width=6, height=2)
        w.write(PLAY_PIXELS, bytes((i * 7 + 1) & 0xFF for i in range(0x2000)))
        w.write(PLAY_FRAMES, bytes(0x1000))
        pb = bytearray(0xE9F8)
        pb[8:16] = b"movie\0\0\0"
        pb[0x2845] = stopped
        pb[0x2846] = playing
        struct.pack_into("<i", pb, 0x2848, last_frame)
        pb[0x284D] = 0x5A
        struct.pack_into("<Q", pb, 0x28C8, PLAY_IMAGE if image else 0)
        struct.pack_into("<q", pb, 0x28D8, fixed)
        struct.pack_into("<i", pb, 0x28EC, clip)
        struct.pack_into("<q", pb, 0x28F0, start)
        struct.pack_into("<q", pb, 0x28F8, -7)
        struct.pack_into("<i", pb, 0x2918, decoded_count)
        struct.pack_into("<f", pb, 0x291C, frame_time)
        struct.pack_into("<i", pb, 0x2924, frame_num)
        struct.pack_into("<q", pb, 0x2928, desired)
        struct.pack_into("<q", pb, 0x2930, tolerance)
        struct.pack_into("<Q", pb, 0x2938, 0x1404B0F70 if time_callback else 0)   # faked: WebM_Capture_Init
        struct.pack_into("<Q", pb, 0x2940, 0x1404B15A0 if clip_callback else 0)   # faked: Sys_SetWebMStreamingEvent
        struct.pack_into("<ii", pb, 0xE9EC, 1 if contended else 0, 1 if write_held else 0)
        entry = 0

        def new_entry():
            nonlocal entry
            va = PLAY_FRAMES + 0x40 * entry
            entry += 1
            return va
        chain = []
        for spec in frames:
            t, pixels = spec[0], spec[1]
            fclip = spec[2] if len(spec) > 2 else clip
            fw, fh, fs = spec[3:6] if len(spec) > 3 else (width, height, stride)
            va = new_entry()
            px = PLAY_PIXELS + 0x400 * (len(chain) % 8) if pixels else 0
            chain.append((va, struct.pack("<qQiiiiii", t, px, 0x100, 0x180, fs, fw, fh, fclip)))
        for i, (va, body) in enumerate(chain):
            nxt = chain[i + 1][0] if i + 1 < len(chain) else 0
            w.write(va, struct.pack("<Q", nxt) + body)
        struct.pack_into("<Q", pb, 0x2900, 0 if no_queue else (chain[0][0] if chain else 0))

        def make_list(n):
            vas = [new_entry() for _ in range(n)]
            for i, va in enumerate(vas):
                w.write(va, struct.pack("<Q", vas[i + 1] if i + 1 < n else 0) + struct.pack("<q", 1000 + i))
            return vas[0] if vas else 0
        struct.pack_into("<Q", pb, 0x2908, make_list(free))
        struct.pack_into("<Q", pb, 0x2910, make_list(shown))
        w.write(PLAY_PLAYBACK, bytes(pb))
        w.write(0x140A4A5C0, struct.pack("<f", ticks_per_ms))
        w.write(0x1421E1F28, struct.pack("<Q", 0x4EA9))
    return setup


PLAY_FAKES = {"Sys_PerformanceCounter": _play_counter, "WebM_Capture_Init": _play_time_callback,
              "Sys_SetWebMStreamingEvent": _play_clip_callback}

CASES.extend([
    {"name": "WebM_Frame", "ret": "bool", "builds": STORE, "imports": PLAY_IMPORTS, "fakes": PLAY_FAKES,
     "inputs": [{"args": [PLAY_PLAYBACK], "setup": play_frame_setup(**kw)} for kw in (
         {}, {"stopped": 1}, {"stopped": 1, "playing": 0}, {"stopped": 1, "playing": 0, "start": 0},
         {"playing": 0}, {"playing": 0, "start": 0}, {"playing": 0, "frame_time": -2.75},
         {"last_frame": 3}, {"image": False}, {"no_queue": True}, {"frames": ()},
         {"frames": ((10, False),)}, {"frames": ((10, False), (20, True), (30, False))},
         {"frames": ((10, True), (20, True))}, {"frames": ((10, True), (20, True), (30, True))},
         {"frames": ((10, True), (20, True), (30, True)), "shown": 1},
         {"frames": ((10, True), (20, True), (30, True)), "shown": 2},
         {"frames": ((10, True),), "shown": 1}, {"frames": ((10, True),), "shown": 2},
         {"frames": ((10, True), (20, True)), "shown": 2, "free": 0},
         {"frames": ((10, True), (200, True))}, {"start": 0}, {"start": 0, "frames": ((10, True), (200, True))},
         {"frames": ((5000, True),), "start": 0, "ticks": (100,)},
         {"start": 100, "ticks": (9000,)}, {"start": 100, "ticks": (9000,), "frames": ((10, True), (20, True))},
         {"start": 100, "ticks": (5011,)}, {"start": 100, "ticks": (5010,)},
         {"fixed": 15}, {"fixed": 5}, {"fixed": 9000, "start": 100},
         {"desired": 15, "tolerance": 100}, {"desired": 15, "tolerance": 100, "start": 0},
         {"desired": 15, "tolerance": 5}, {"desired": 5, "tolerance": 1000, "start": 990},
         {"desired": 5000, "tolerance": 10, "ticks": (9000,)}, {"desired": -50, "tolerance": 0},
         {"time_callback": True, "callback_times": (50,)}, {"time_callback": True, "callback_times": (5,)},
         {"time_callback": True, "callback_times": (5000, 6000), "frames": ((10, True), (20, True))},
         {"time_callback": True, "desired": 15, "tolerance": 3, "callback_times": (40,)},
         {"last_frame": 4, "frames": ((500, True), (600, True))}, {"last_frame": 5, "frames": ((500, True), (600, True))},
         {"last_frame": 0, "frames": ((10, True), (20, True))},
         {"frames": ((10, True, 1),)}, {"frames": ((10, True, 1),), "clip_callback": True},
         {"frames": ((10, True, 0), (20, True, 2), (30, True, 2)), "clip_callback": True},
         {"frames": ((10, True, 1), (2000, True, 1)), "clip_callback": True, "start": 100},
         {"frames": ((10, True, 0, 7, 5, 9),)}, {"frames": ((10, True, 0, 2, 2, 2),)},
         {"frames": ((10, True, 0, 1, 1, 1),)}, {"frames": ((10, True, 0, 0, 0, 4),)},
         {"frames": ((10, True, 0, 16, 6, 20),), "pitch": 24}, {"frames": ((10, True, 0, 9, 3, -9),)},
         {"frames": ((10, True, 0, 8, 4, 10),), "pitch": 64}, {"desc": (0, 6, 2)},
         {"desc": (0x10000, 12, 4), "frames": ((10, True), (20, True, 0, 4, 2, 4))},
         {"contended": True}, {"contended": True, "frames": ((10, False),)}, {"ticks_per_ms": 10.0, "ticks": (10000,)},
         {"ticks_per_ms": 1.5, "ticks": (2000,)},
         {"write_held": True}, {"write_held": True, "frames": ((10, False), (20, True))}, {"contend_on_leave": True},
         {"contend_on_leave": True, "frames": ((10, True), (20, True))},
         {"write_on_leave": True}, {"write_on_leave": True, "frames": ((10, True), (20, False), (30, True))}, {"ticks": (1 << 40,)}, {"map_hr": -1},
     )]},
])


def play_all_setup(camera=True, pixels=True, image=True, frames=3, width=4, height=3, map_hr=0, playbacks=(0, 1),
                   writer=False, pitch=64):
    """playbacks: each one's manualFrames byte, in list order."""
    def setup(w):
        _play_reset(w, sleeps_until_free=2, free_on_sleep=(0x1441FC3C4,) if writer else ())
        model = play_model(w, map_hr=map_hr, pitch=pitch)
        play_image(w, model, width=width, height=height)
        w.write(PLAY_PIXELS, bytes((i * 13 + 5) & 0xFF for i in range(0x400)))
        w.write(PLAY_FRAMES, bytes(0x100))
        w.u32(PLAY_FRAMES + 0x48, frames & 0xFFFFFFFF)
        w.write(0x1441FC9E8, struct.pack("<QQQ", PLAY_FRAMES if camera else 0, PLAY_PIXELS if pixels else 0,
                                         PLAY_IMAGE if image else 0))
        w.write(0x1441FC3C0, struct.pack("<ii", 0, 1 if writer else 0))
        head = 0
        for i, manual in reversed(list(enumerate(playbacks))):
            va = PLAY_PLAYBACK + 0x10 * i
            w.write(va, struct.pack("<Q", head))
            head = va
        for i, manual in enumerate(playbacks):     # each playback's +0x284D, in a buffer large enough
            w.u8(PLAY_PLAYBACK + 0x10 * i + 0x284D, manual)
        w.write(0x1441FC3D0, struct.pack("<Q", head))
        w.write(0x1421E1F28, struct.pack("<Q", 0x4EA9))
    return setup


CASES.extend([
    {"name": "WebM_FrameAllAutoFrames", "ret": "void", "builds": STORE, "imports": PLAY_IMPORTS,
     "fakes": {"WebM_Frame": lambda mu: 0}, "observe": {"WebM_Frame": "q"},
     "inputs": [{"args": [], "setup": play_all_setup(**kw)} for kw in (
         {}, {"camera": False}, {"pixels": False}, {"image": False}, {"frames": 0}, {"frames": -1}, {"map_hr": -1},
         {"width": 1, "height": 1}, {"width": 5, "height": 2}, {"width": 0, "height": 3}, {"width": 3, "height": 0},
         {"playbacks": ()}, {"playbacks": (1, 1)}, {"playbacks": (0, 0, 0)}, {"playbacks": (1, 0, 1)},
         {"writer": True}, {"writer": True, "camera": False},
     )]},
])


def play_clear_setup(image=True, view=True, width=12, height=4, map_hr=0, desc=None, pitch=16):
    def setup(w):
        _play_reset(w)
        model = play_model(w, desc=desc, map_hr=map_hr, pitch=pitch)
        play_image(w, model, width=width, height=height, view=view)
    return setup


CASES.extend([
    {"name": "WebM_Clear", "ret": "void", "builds": STORE, "imports": PLAY_IMPORTS,
     "inputs": [{"args": [PLAY_IMAGE if kw.pop("image", True) else 0, *[("f", float(c)) for c in kw.pop("rgb", (0, 0, 0))]],
                 "setup": play_clear_setup(**kw)} for kw in (
         {}, {"rgb": (1, 1, 1)}, {"rgb": (1, 0, 0)}, {"rgb": (0, 1, 0)}, {"rgb": (0, 0, 1)}, {"rgb": (0.5, 0.25, 0.75)},
         {"rgb": (-1, -1, -1)}, {"rgb": (4, 4, 4)}, {"rgb": (0.2, 0.9, 0.1)}, {"rgb": (0, 0, 2)}, {"rgb": (2, 0, 0)},
         {"rgb": (0.0039, 0.5, 0.5)}, {"image": False, "rgb": (1, 0, 0)}, {"view": False}, {"map_hr": -1},
         {"desc": (0, 12, 4), "rgb": (0.3, 0.3, 0.3)}, {"width": 13, "height": 5}, {"width": 1, "height": 1},
         {"width": 3, "height": 0}, {"width": 0, "height": 3}, {"width": 24, "height": 8, "pitch": 32},
     )]},
])


# ---- WebM/url_load.cpp: Url_Load_Jpeg (1404828B0) --------------------------------------------------------------------
# The loader's state is 5 MB: it is placed in an unused stretch of the exe's .data (journaled, so compared) clear of
# every global these functions read.
URL_GLOB = 0x143200000
URL_MATERIAL = PLAY_BASE + 0x2000    # a Material, then its texture table
URL_STRINGS = PLAY_BASE + 0x3000     # the URL and the material name
URL_PIXELS = PLAY_BASE + 0x4000      # what the faked operator new[] hands out
URL_DUMPS = {**PLAY_DUMPS, ("ID3D11Device", 5 * 8): {0: 0x2c, 1: 0x10}}  # and CreateTexture2D's initial data


def _url_new(mu):
    _play_log(b"NEW[", mu.reg_read(X.UC_X86_REG_RCX))
    return URL_PIXELS


def _url_delete(mu):
    _play_log(b"DELE", mu.reg_read(X.UC_X86_REG_RCX))


def _url_sprintf(mu):
    """Com_sprintf(dest, size, "%s", text): the format is logged by its text, the copy written as the program's."""
    dest, size = mu.reg_read(X.UC_X86_REG_RCX), mu.reg_read(X.UC_X86_REG_RDX) & 0xFFFFFFFF
    fmt = bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_R8), 8)).split(b"\0")[0]
    text = bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_R9), 0x600)).split(b"\0")[0][:size - 1]
    _play_log(b"SPRF", size | int.from_bytes(fmt[:4].ljust(4, b"\0"), "little") << 32)
    _play["m"].program_write(dest, text + b"\0")
    return len(text)


def _url_material(mu):
    name = bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 16)).split(b"\0")[0]
    _play_log(b"MTRL", (mu.reg_read(X.UC_X86_REG_RDX) & 0xFFFFFFFF) | (mu.reg_read(X.UC_X86_REG_R8) & 0xFF) << 32
              | (mu.reg_read(X.UC_X86_REG_R9) & 0xFFFF) << 40)
    return 0 if name == b"missing" else URL_MATERIAL


def url_setup(glob=True, name=b"loadingscreen", url=b"http://example.com/a.jpg", image=True, width=12, height=4,
              free=3, pending=0, desc=None, contended=False, next_id=7, default=True, write_held=False):
    """free: how many requests the free list starts with; pending: how many pending slots are taken."""
    def setup(w):
        _play_reset(w, sleeps_until_free=2, free_on_sleep=(URL_GLOB,) if contended else ())
        _play.update(free_lock=(URL_GLOB,) if write_held else ())
        model = play_model(w, desc=desc, dumps=URL_DUMPS)
        play_image(w, model, width=width, height=height)
        w.write(URL_MATERIAL, bytes(0x100))
        w.write(URL_MATERIAL + 0x68, struct.pack("<Q", URL_MATERIAL + 0x80))
        w.write(URL_MATERIAL + 0x80 + 0x10, struct.pack("<Q", PLAY_IMAGE if image else 0))
        w.write(0x1428382C8, struct.pack("<Q", URL_MATERIAL if default else 0))
        w.write(URL_STRINGS, url + b"\0")
        w.write(URL_STRINGS + 0x800, name + b"\0")
        w.write(URL_PIXELS, bytes([0xCC]) * 0x400)
        w.write(0x1441FBFA8, struct.pack("<Q", URL_GLOB if glob else 0))
        w.write(URL_GLOB, struct.pack("<ii", 1 if contended else 0, 1 if write_held else 0))
        w.write(URL_GLOB + 0x500008, struct.pack("<ii", next_id, 2))
        w.write(URL_GLOB + 0x500010, bytes(0x410 * 20))
        requests = [URL_GLOB + 0x500010 + 0x410 * i for i in range(20)]
        w.write(URL_GLOB + 0x505150, b"".join(struct.pack("<Q", requests[19 - i] if i < pending else 0)
                                             for i in range(20)))
        w.write(URL_GLOB + 0x5051F0, b"".join(struct.pack("<Q", requests[i] if i < free else 0) for i in range(20)))
    return setup


CASES.extend([
    {"name": "Url_Load_Jpeg", "ret": "int", "builds": STORE, "imports": PLAY_IMPORTS,
     "fakes": {"??_U@YAPEAX_K@Z": _url_new, "??3@YAXPEAX_K@Z": _url_delete,   # operator new[], operator delete
               "Material_RegisterHandle": _url_material,
               "Com_sprintf": _url_sprintf},
     "inputs": [{"args": [URL_STRINGS, URL_STRINGS + 0x800], "setup": url_setup(**kw)} for kw in (
         {}, {"glob": False}, {"name": b""}, {"name": b"", "default": False}, {"name": b"missing"},
         {"image": False}, {"width": 1}, {"width": 1, "height": 9}, {"width": 2, "height": 1},
         {"free": 0}, {"free": 1}, {"free": 20}, {"pending": 5}, {"pending": 19}, {"pending": 20},
         {"desc": (0, 12, 4)}, {"desc": (0x30000, 12, 4)}, {"desc": (0, 12, 4), "width": 30, "height": 20},
         {"desc": (0, 12, 4), "width": 0, "height": 5}, {"desc": (0x10000, 3, 3), "width": 64, "height": 64},
         {"url": b"x" * 0x500}, {"url": b""}, {"contended": True}, {"write_held": True}, {"next_id": -1}, {"next_id": 0x7FFFFFFF},
     )]},
])


# ---- WebM/WebM_camera_pc.cpp: WebM_camera_Enable (140490A30) ---------------------------------------------------------
# The DirectShow interfaces share slot numbers (ICaptureGraphBuilder2::RenderStream and IMediaControl::Run are both
# slot 7), so each is given a kind of its own from the model's spare ones: the graph (IGraphBuilder) is "IDXGIFactory",
# the capture builder "IDXGIAdapter", the media control "IDXGIOutput", the sample grabber "ID3D11Query"; filters are
# "IUnknown" objects that are only passed around.
CAM = PLAY_BASE + 0x5000             # the VideoCapture (0x58 bytes)
CAM_DEVICES = CAM + 0x100            # the device array's count, then the entries (0x18 bytes each)
CAM_HANDLER = CAM + 0x200            # the callback handler (0x18 bytes)
CAM_FORMAT = CAM + 0x300             # the connected type's VIDEOINFOHEADER
CAM_NAMES = CAM + 0x400              # the devices' names
CAM_SIGS = {("IDXGIFactory", 3 * 8): "pp", ("IDXGIFactory", 4 * 8): "p", ("IDXGIAdapter", 7 * 8): "ppppp",
            ("IDXGIAdapter", 8 * 8): "pppppii", ("IDXGIOutput", 7 * 8): "", ("IDXGIOutput", 15 * 8): "",
            ("ID3D11Query", 5 * 8): "p"}
CAM_DUMPS = {**PLAY_DUMPS, ("IDXGIFactory", 3 * 8): {1: 0x20}, ("IDXGIAdapter", 7 * 8): {0: 0x10, 1: 0x10},
             ("IDXGIAdapter", 8 * 8): {0: 0x10, 1: 0x10, 3: 8, 4: 8}}
FORMAT_VIDEOINFO = bytes.fromhex("809f5805 56c3 ce11 bf0100aa0055595a".replace(" ", ""))


def _cam_logger(tag):
    """Logs the pointer and the size, except for the frame buffer's delete: the original passes whatever rdx held
    as its size (bugs.tsv B0101)."""
    def log(mu):
        rcx, rdx = mu.reg_read(X.UC_X86_REG_RCX), mu.reg_read(X.UC_X86_REG_RDX)
        _play_log(tag, rcx if rcx in (URL_PIXELS, 0) else rcx ^ (rdx << 40))
    return log


CAM_FAKES = {"Material_RegisterHandle": _url_material, "??_U@YAPEAX_K@Z": _url_new,
             "??3@YAXPEAX_K@Z": _cam_logger(b"DELE"), "??_V@YAXPEAX_K@Z": _cam_logger(b"DEL["),
             "VideoCaptureDevice_Free": _cam_logger(b"DEVF")}


def cam_setup(camera=True, devices=1, current=None, running=0, filter0=True, handler=True, name=b"camera_image",
              image=True, width=12, height=4, run=(0,), stop=0, render=0, control=0, media=0, format_type=None,
              video=(640, 480), desc=None, pixels=True, cam_size=(320, 240)):
    """current: the index of the device already wired (None: none). run: Run's results in call order."""
    def setup(w):
        _play_reset(w)
        model = play_model(w, desc=desc, sigs=CAM_SIGS, dumps=CAM_DUMPS)
        play_image(w, model, width=width, height=height)
        w.write(URL_MATERIAL, bytes(0x100))
        w.write(URL_MATERIAL + 0x68, struct.pack("<Q", URL_MATERIAL + 0x80))
        w.write(URL_MATERIAL + 0x80 + 0x10, struct.pack("<Q", PLAY_IMAGE if image else 0))
        w.write(0x1428382C8, struct.pack("<Q", URL_MATERIAL))
        w.write(URL_STRINGS + 0x800, name + b"\0")
        runs = list(run)

        def run_result(call):
            return runs.pop(0) if len(runs) > 1 else runs[0]
        model.results[("IDXGIOutput", 7 * 8)] = run_result
        model.results[("IDXGIOutput", 15 * 8)] = lambda call: stop
        model.results[("IDXGIAdapter", 7 * 8)] = lambda call: render
        model.results[("IDXGIAdapter", 8 * 8)] = lambda call: control

        def media_type(call):
            mt = bytearray(0x58)
            mt[0x2C:0x3C] = format_type if format_type is not None else FORMAT_VIDEOINFO
            struct.pack_into("<Q", mt, 0x50, CAM_FORMAT)
            call.write(call.arg(0), bytes(mt))
            return media
        model.results[("ID3D11Query", 5 * 8)] = media_type
        cam = bytearray(0x58)
        if camera:
            struct.pack_into("<QQQQQQ", cam, 0, model.new("IDXGIFactory"), model.new("IDXGIAdapter"),
                             model.new("IDXGIOutput"), model.new("IUnknown"), model.new("IUnknown"),
                             model.new("ID3D11Query"))
            cam[0x30] = running
            entries = CAM_DEVICES + 8 if devices is not None else 0
            struct.pack_into("<QQiIQ", cam, 0x38, entries,
                             CAM_DEVICES + 8 + 0x18 * current if current is not None else 0,
                             devices or 0, 0, CAM_HANDLER if handler else 0)
            w.write(CAM_DEVICES, struct.pack("<Q", max(devices or 0, 0)))
            for i in range(max(devices or 0, 0)):
                w.write(CAM_NAMES + 0x40 * i, ("cam%d" % i).encode("utf-16-le") + b"\0\0")
                filt = model.new("IUnknown") if (filter0 or i) else 0
                w.write(CAM_DEVICES + 8 + 0x18 * i, struct.pack("<QQQ", CAM_NAMES + 0x40 * i + 0x20,
                                                                CAM_NAMES + 0x40 * i, filt))
            w.write(CAM_HANDLER, struct.pack("<QQQ", 0x1111, 0x2222, 0x3333))
        w.write(CAM, bytes(cam))
        w.write(0x1441FC9E8, struct.pack("<QQQ", CAM if camera else 0, URL_PIXELS if pixels else 0, 0x5A5A))
        w.write(0x1441FC9DC, struct.pack("<i", cam_size[0]))
        w.write(0x1441FCA00, struct.pack("<i", cam_size[1]))
        vih = bytearray(0x58)
        struct.pack_into("<ii", vih, 0x34, video[0], video[1])
        w.write(CAM_FORMAT, bytes(vih))
    return setup


CASES.extend([
    {"name": "WebM_camera_Enable", "ret": "bool", "builds": STORE, "imports": PLAY_IMPORTS, "fakes": CAM_FAKES,
     "inputs": [{"args": [URL_STRINGS + 0x800], "setup": cam_setup(**kw)} for kw in (
         {}, {"camera": False}, {"devices": 0}, {"devices": -1}, {"name": b""}, {"name": b"missing"},
         {"image": False}, {"width": 1}, {"current": 0}, {"current": 0, "running": 1}, {"running": 1},
         {"running": 1, "stop": -1}, {"running": 1, "run": (-1, 0)}, {"running": 1, "run": (0, -1)},
         {"render": 1}, {"render": -1}, {"control": -1}, {"control": 1}, {"render": 1, "running": 1},
         {"devices": 2, "current": 1}, {"devices": 2, "current": 1, "running": 1}, {"filter0": False},
         {"filter0": False, "current": None, "running": 1},
         {"run": (-1,)}, {"run": (-1,), "handler": False}, {"run": (-1,), "devices": 3}, {"run": (-1,), "devices": 2,
                                                                                        "current": 1},
         {"run": (-1,), "devices": None, "current": None}, {"run": (-1,), "pixels": False},
         {"run": (-1,), "current": 0},
         {"media": 1}, {"media": -1}, {"format_type": bytes(16)},
         {"format_type": FORMAT_VIDEOINFO[:8] + bytes(8)}, {"format_type": bytes(8) + FORMAT_VIDEOINFO[8:]},
         {"video": (0x12345, -2)}, {"video": (1, 1)}, {"desc": (0x10000, 640, 480)}, {"desc": (0x10000, 640, 481)},
         {"desc": (0x10000, 641, 480)}, {"desc": (0, 640, 480)}, {"desc": (0x10000, 12, 4), "format_type": bytes(16)},
         {"cam_size": (-3, 7), "format_type": bytes(16)},
     )]},
])


# ---- vcs/vcs_hooks.cpp: VCS_Start (140479140) ------------------------------------------------------------------------
VCS_ROM = PLAY_BASE + 0x6000         # the rawfile, its name, then the ROM bytes (up to 0x2900)
VCS_MATERIALS = PLAY_BASE + 0x9000   # vcs_1, then mc/vcs_3d and its texture table
VCS_IMAGE3D = PLAY_BASE + 0x9800     # the 3D target's image
_vcs = {}


def _vcs_find(mu):
    rdx = mu.reg_read(X.UC_X86_REG_RDX)
    name = bytes(mu.mem_read(rdx, 32)).split(b"\0")[0] if rdx else b"null"
    _play_log(b"FIND", (mu.reg_read(X.UC_X86_REG_RCX) & 0xFF) | (mu.reg_read(X.UC_X86_REG_R8) & 0xFF) << 8
              | (mu.reg_read(X.UC_X86_REG_R9) & 0xFFFF) << 16 | int.from_bytes(name[-4:].ljust(4, b"\0"), "little") << 32)
    return VCS_ROM if _vcs["found"] else 0


def _vcs_material(mu):
    name = bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 16)).split(b"\0")[0]
    _play_log(b"MTRL", (mu.reg_read(X.UC_X86_REG_RDX) & 0xFFFFFFFF) | (mu.reg_read(X.UC_X86_REG_R8) & 0xFF) << 32
              | int.from_bytes(name[-2:], "little") << 40)
    return VCS_MATERIALS if name == b"vcs_1" else VCS_MATERIALS + 0x100


def _vcs_time(m, mu):
    t = _vcs["times"]
    _vcs["time_index"] += 1
    if _vcs["time_index"] in _vcs.get("uninit_after", ()):    # clears Sys_Milliseconds's initialized flag
        m.program_write(0x14449E974, bytes(4))
    mu.reg_write(X.UC_X86_REG_RAX, t[min(_vcs["time_index"] - 1, len(t) - 1)])


def _vcs_sleep(m, mu):
    _play_log(b"SLEP", mu.reg_read(X.UC_X86_REG_RCX))
    _vcs["sleeps"] += 1
    if _vcs["sleeps"] in _vcs["submit_on"]:
        old = struct.unpack("<I", bytes(mu.mem_read(0x140A7B60C, 4)))[0]
        m.program_write(0x140A7B60C, struct.pack("<I", old + 1))
    if _vcs["sleeps"] == _vcs["exit_on"]:
        m.program_write(0x140A7B608, struct.pack("<i", 1))
    mu.reg_write(X.UC_X86_REG_RAX, 0)


VCS_IMPORTS = {**PLAY_IMPORTS, "kernel32.dll!Sleep": (_vcs_sleep, 1), "winmm.dll!timeGetTime": (_vcs_time, 0)}
VCS_FAKES = {"DB_FindXAssetHeader": _vcs_find, "Material_RegisterHandle": _vcs_material,
             "??_U@YAPEAX_K@Z": _url_new, "??3@YAXPEAX_K@Z": _cam_logger(b"DELE")}


def vcs_start_setup(found=True, size=0x1000, rom_name=b"vcs/pitfall.bin", semantics=(13,), image3d=True, width=160,
                    height=210, desc=None, pixels=False, old_size=(160, 210), initialized=1, time_base=1000,
                    times=(5000,), submitted=7, submit_on=(1, 2), exit_on=0, thread_exit=0, reset=(0x00, 0xF0)):
    def setup(w):
        _play_reset(w)
        _vcs.update(found=found, times=list(times), time_index=0, sleeps=0, submit_on=set(submit_on), exit_on=exit_on,
                    uninit_after=set())
        model = play_model(w, desc=desc)
        play_image(w, model, width=width, height=height)
        for i in range(4):                         # one image per texture table entry, 0x80 apart
            w.write(VCS_IMAGE3D + 0x80 * i, struct.pack("<Q", model.new("ID3D11View")) + bytes(0x60))
            w.write(VCS_IMAGE3D + 0x80 * i + 0x18, struct.pack("<HH", width + 1 + i, height + 1))
        rom = bytes((i * 37 + 11) & 0xFF for i in range(max(size, 0) if size < 0x3000 else 0x2900))
        rom = bytearray(rom.ljust(0x2900, b"\0"))
        if size >= 4:                              # the reset vector at the end of the ROM's last 4K (or 2K) bank
            for bank in (0x800, 0x1000):
                if size >= bank:
                    rom[bank - 4], rom[bank - 3] = reset
            rom[min(size, 0x2900) - 4], rom[min(size, 0x2900) - 3] = reset
        w.write(VCS_ROM, struct.pack("<QQQ", VCS_ROM + 0x20, size & 0xFFFFFFFF, VCS_ROM + 0x40))
        w.write(VCS_ROM + 0x20, rom_name + b"\0")
        w.write(VCS_ROM + 0x40, bytes(rom))
        w.write(VCS_MATERIALS, bytes(0x200))
        w.write(VCS_MATERIALS + 0x68, struct.pack("<Q", VCS_MATERIALS + 0x80))
        w.write(VCS_MATERIALS + 0x80 + 0x10, struct.pack("<Q", PLAY_IMAGE))
        w.u8(VCS_MATERIALS + 0x100 + 0x54, len(semantics))
        w.write(VCS_MATERIALS + 0x100 + 0x68, struct.pack("<Q", VCS_MATERIALS + 0x180))
        for i, semantic in enumerate(semantics):
            entry = VCS_MATERIALS + 0x180 + 0x18 * i
            w.u8(entry + 7, semantic)
            w.write(entry + 0x10, struct.pack("<Q", VCS_IMAGE3D + 0x80 * i if image3d else 0))
        w.write(0x1444DB230, bytes([0x5A]) * 0x13B8)
        w.write(0x1421E1B58, bytes([0xA5]) * 0x20)
        w.write(0x1441FBF88, struct.pack("<QQ", 0x77, 0x88))
        w.write(0x1441FBFA0, struct.pack("<Q", URL_PIXELS if pixels else 0))
        w.write(0x1441FB40C, struct.pack("<i", old_size[0]))
        w.write(0x1441FBF98, struct.pack("<iI", old_size[1], 0x12345))
        w.write(0x1441D92FC, struct.pack("<i", 3))
        w.write(0x140D240F8, struct.pack("<Q", 0x99))
        w.write(0x140A7B608, struct.pack("<iI", thread_exit, submitted))
        w.write(0x14449E974, struct.pack("<i", initialized))
        w.write(0x1421E448C, struct.pack("<i", time_base))
    return setup


CASES.extend([
    {"name": "VCS_Start", "ret": "void", "builds": STORE, "imports": VCS_IMPORTS, "fakes": VCS_FAKES,
     "inputs": [{"args": [kw.pop("client", 1), VCS_ROM + 0x20 if kw.pop("rom", True) else 0, kw.pop("target3D", 0)],
                 "setup": vcs_start_setup(**kw)} for kw in (
         {}, {"found": False}, {"size": 0x800}, {"size": 0x2000}, {"size": 0x28FF}, {"size": 0x2900},
         {"size": 0x1001}, {"size": 0x7FF}, {"size": 0x1800}, {"rom_name": b"vcs/kaboom.bin"},
         {"rom_name": b"VCS/KaBoom.BIN"}, {"rom_name": b"vcs/kaboom.bi"}, {"rom_name": b"vcs/kaboom.binx"},
         {"client": 0}, {"client": -1},
         {"target3D": 1}, {"target3D": 1, "semantics": (2, 13)}, {"target3D": 1, "semantics": (13, 13)},
         {"target3D": 7, "semantics": (5, 6, 13, 13)},
         {"desc": (0x10000, 160, 210)}, {"desc": (0x30000, 160, 210)}, {"pixels": True},
         {"pixels": True, "old_size": (161, 210)}, {"pixels": True, "old_size": (160, 211)},
         {"pixels": True, "width": 300, "height": 100, "old_size": (160, 210)}, {"width": 0, "height": 7},
         {"initialized": 0, "times": (300, 900)}, {"time_base": 9000, "times": (1000,)}, {"times": (0x7FFFFFFF,)},
         {"submit_on": ()}, {"submit_on": (5, 9)}, {"submit_on": (1,), "exit_on": 3}, {"thread_exit": 1},
         {"submitted": 0xFFFFFFFF}, {"submitted": 0xFFFFFFFE, "submit_on": (1, 2, 3)},
         {"reset": (0x34, 0x12)}, {"reset": (0xFF, 0xFF), "size": 0x800}, {"rom": False},
     )]},
])


# ---- vcs/vcs_hooks.cpp: VCS_Frame (1404797C0) ------------------------------------------------------------------------
def _vcs_axis(mu):
    _play_log(b"AXIS", mu.reg_read(X.UC_X86_REG_RCX) & 0xFFFFFFFF | (mu.reg_read(X.UC_X86_REG_RDX) & 0xFF) << 32)
    axes = _vcs["axes"]
    _vcs["axis_index"] += 1
    value = axes[min(_vcs["axis_index"] - 1, len(axes) - 1)]
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", value))[0])
    return 0


def _vcs_run(mu):
    _play_log(b"RUNF", 0)
    _vcs["runs"] += 1


VCS_FRAME_FAKES = {"CL_GamepadAxisValue": _vcs_axis, "VCS_RunFrame": _vcs_run}


def vcs_frame_setup(machine=True, client=0, keys=(), paddles=False, axes=(0.0,), times=(1000,), machine_time=2000,
                    width=160, height=4, pitch=640, map_hr=0, swcha=0x5A, swchb=0xFF, regs=(0x11, 0x99),
                    initialized=1, uninit_after=()):
    """keys: (key, down) pairs for the local client. times: timeGetTime's results in call order (Sys_Milliseconds is
    timeGetTime - 1000 here)."""
    def setup(w):
        _play_reset(w)
        _vcs.update(times=list(times), time_index=0, axes=list(axes), axis_index=0, runs=0,
                    uninit_after=set(uninit_after))
        model = play_model(w, map_hr=map_hr, pitch=pitch)
        play_image(w, model, width=width, height=height)
        w.write(PLAY_IMAGE + 0x28, struct.pack("<Q", 0x6666))
        w.write(URL_PIXELS, bytes((i * 3 + 1) & 0xFF for i in range(0x800)))
        w.write(0x140E5D240, bytes(0x1128 * 2))
        for key, down in keys:
            w.write(0x140E5D240 + 0x1128 * client + 0x124 + 0x10 * key, struct.pack("<i", down))
        w.write(0x1441D92FC, struct.pack("<i", client))
        m = bytearray([0x3C]) * 0x13B8
        m[0x12] = swcha
        m[0x13] = swchb
        m[0x1328], m[0x1329] = regs
        w.write(0x1444DB230, bytes(m))
        w.write(0x1441FBF88, struct.pack("<QQ", PLAY_IMAGE, 0x1444DB230 if machine else 0))
        w.write(0x1441FBFA0, struct.pack("<Q", URL_PIXELS))
        w.write(0x1441FBF9C, struct.pack("<I", machine_time & 0xFFFFFFFF))
        w.u8(0x1421E1B74, 1 if paddles else 0)
        w.write(0x14449E974, struct.pack("<i", initialized))
        w.write(0x1421E448C, struct.pack("<i", 1000))
    return setup


CASES.extend([
    {"name": "VCS_Frame", "ret": "void", "builds": STORE, "imports": VCS_IMPORTS, "fakes": VCS_FRAME_FAKES,
     "inputs": [{"args": [], "setup": vcs_frame_setup(**kw)} for kw in (
         {}, {"machine": False}, {"client": 1, "keys": ((0x14, 1),)},
         {"keys": ((0x14, 1),)}, {"keys": ((0x1d, 1),)}, {"keys": ((0x9c, 5),)}, {"keys": ((0x17, 1), (0x1c, 1))},
         {"keys": ((0x9a, 1), (0x9b, 1), (0x9c, 1), (0x9d, 1))}, {"keys": ((0x15, -1), (0x1e, 0), (0x9d, 2))},
         {"keys": ((1, 1),)}, {"keys": ((1, 2),)}, {"keys": ((0x20, 1),)}, {"keys": ((0x20, 3), (1, -1))},
         {"keys": ((0x0e, 1),)}, {"keys": ((0x0d, 1),)}, {"keys": ((0x0f, 1),)}, {"keys": ((0x7f, 1),)},
         {"keys": ((0x0e, 1), (0x0f, 7)), "swchb": 0x03},
         {"paddles": True}, {"paddles": True, "keys": ((1, 1), (0x16, 1))}, {"paddles": True, "keys": ((0x20, 1),)},
         {"axes": (0.5, -0.5)}, {"axes": (1.0, -1.0)}, {"axes": (2.0, -3.0)}, {"axes": (-0.0, 0.0)},
         {"axes": (float("nan"), float("inf"))}, {"axes": (-0.6, 0.999)}, {"axes": (-1e-30, 1e-30)},
         {"times": (1000,), "machine_time": 0}, {"times": (2000, 2000, 2010)},
         {"times": (2000, 2000, 2010, 2000, 2000, 2016, 2000)}, {"times": (2000, 2000, 2017)},
         {"times": (1700, 1700, 1700, 1700, 1700, 1700, 1700, 1700, 1700, 1700)},
         {"times": (2000,), "machine_time": 0xFFFFFFFF}, {"times": (1000 + 0x55555556,), "machine_time": 5},
         {"width": 3, "height": 5, "pitch": 64}, {"width": 0}, {"map_hr": -1},
         {"swcha": 0x00, "regs": (0x00, 0xFF)}, {"swcha": 0xFF, "regs": (0x80, 0x7F), "keys": ((1, 1),)},
         {"initialized": 0, "times": (1500, 2000, 2000, 2010)},
         {"times": (2000, 2000, 2010, 2000, 2000, 2010, 2000), "uninit_after": (1, 3)},
     )]},
])


# ---- WebM/url_load.cpp: Url_Load_Work (140482C20) --------------------------------------------------------------------
# The URL object's function table points at two functions faked here by name (its close at Sys_SetWebMStreamingEvent,
# its read at WebM_Capture_Init); the decoded planes come from the faked load_jpeg_image_yuv.
WORK_FUNCS = PLAY_BASE + 0xA000      # the URL function table
WORK_YUV = PLAY_BASE + 0xA100        # the decoded planes
_work = {}


def _work_open(mu):
    this = mu.reg_read(X.UC_X86_REG_RCX)
    url = bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 64)).split(b"\0")[0]
    opens = _work["opens"]
    n = _work["open_index"]
    _work["open_index"] += 1
    ok, length, impl = opens[min(n, len(opens) - 1)]
    _play_log(b"OPEN", int.from_bytes(url[-6:].ljust(6, b"\0"), "little") | (mu.reg_read(X.UC_X86_REG_R8) & 0xFF) << 48)
    if ok or impl:
        _play["m"].program_write(this, struct.pack("<iIQQ", length, 0, WORK_FUNCS if impl != 2 else 0,
                                                   0x7000 + n if impl else 0))
    return 1 if ok else 0


def _work_read(mu):
    impl, buf = mu.reg_read(X.UC_X86_REG_RCX), mu.reg_read(X.UC_X86_REG_RDX)
    size, wait = mu.reg_read(X.UC_X86_REG_R8) & 0xFFFFFFFF, mu.reg_read(X.UC_X86_REG_R9) & 0xFF
    _play_log(b"READ", impl | size << 16 | wait << 48)
    reads = _work["reads"]
    n = _work["read_index"]
    _work["read_index"] += 1
    result = reads[min(n, len(reads) - 1)]
    if 0 < result < 0x7FFFFFFF:
        _play["m"].program_write(buf, bytes((n * 17 + i) & 0xFF for i in range(min(result, 64))))
    return result & 0xFFFFFFFF


def _work_close(mu):
    _play_log(b"CLOS", mu.reg_read(X.UC_X86_REG_RCX))


def _work_counter(mu):
    t = _work["ticks"]
    _work["tick_index"] += 1
    return t[min(_work["tick_index"] - 1, len(t) - 1)]


def _work_decode(mu):
    ctx = mu.reg_read(X.UC_X86_REG_RCX)
    _play_log(b"JPEG", ctx)
    w, h, uvw, uvh = _work["decoded"]
    rsp = mu.reg_read(X.UC_X86_REG_RSP)
    out = [mu.reg_read(X.UC_X86_REG_RDX), mu.reg_read(X.UC_X86_REG_R8), mu.reg_read(X.UC_X86_REG_R9),
           struct.unpack("<Q", bytes(mu.mem_read(rsp + 0x28, 8)))[0]]
    for ptr, value in zip(out, (w, h, uvw, uvh)):
        _play["m"].program_write(ptr, struct.pack("<i", value))
    return WORK_YUV if _work["decode_ok"] else 0


def _work_time(m, mu):
    _play_log(b"TIME", mu.reg_read(X.UC_X86_REG_RCX))
    mu.reg_write(X.UC_X86_REG_RAX, 0x65000000 + _work["time_calls"])
    _work["time_calls"] += 1


WORK_IMPORTS = {**PLAY_IMPORTS, "api-ms-win-crt-time-l1-1-0.dll!_time64": (_work_time, 1)}
WORK_FAKES = {"?Open@WebM_Url@@QEAA_NPEBD_N@Z": _work_open, "WebM_Capture_Init": _work_read,
              "Sys_SetWebMStreamingEvent": _work_close, "Sys_PerformanceCounter": _work_counter,
              "load_jpeg_image_yuv": _work_decode}


def work_setup(glob=True, bandwidth=False, pending=1, destroying=False, opens=((True, 3000, 1),), reads=(3000,),
               ticks=(0,), decoded=(8, 4, 4, 2), decode_ok=True, width=12, height=4, desc=None, pitch=16,
               free=17, read_locked=False, write_held=False, reader_on_glob=False, ticks_per_ms=1.0,
               glob_write_held=False, contend_on_leave=False, write_on_leave=False, map_hr=0):
    """pending: how many requests are queued (each with its own image). map_hr: what Map returns. opens: (ok, length, impl: 0 none, 1 set,
    2 set without a function table) per Open. reads: each Read's result. ticks: the performance counter's values."""
    def setup(w):
        _play_reset(w, sleeps_until_free=2, free_on_sleep=(0x1441FC3B4,) if write_held else ())
        _play.update(free_lock=(URL_GLOB,) if reader_on_glob or glob_write_held or contend_on_leave
                     or write_on_leave else (),
                     contend_on_leave=((URL_GLOB,) if contend_on_leave else ())
                     + ((URL_GLOB + 4,) if write_on_leave else ()))
        _work.update(opens=list(opens), open_index=0, reads=list(reads), read_index=0, ticks=list(ticks),
                     tick_index=0, decoded=decoded, decode_ok=decode_ok, time_calls=0)
        model = play_model(w, desc=desc, pitch=pitch, map_hr=map_hr)
        play_image(w, model, width=width, height=height)
        w.write(WORK_FUNCS, bytes(0x48) + struct.pack("<QQ", 0x1404B15A0, 0x1404B0F70))
        w.write(WORK_YUV, bytes((i * 11 + 7) & 0xFF for i in range(0x200)))
        w.write(0x1441FBFA8, struct.pack("<Q", URL_GLOB if glob else 0))
        w.write(0x1441FC3B0, struct.pack("<ii", 0, 1 if write_held else 0))
        w.u8(0x14413FEEE, 1 if destroying else 0)
        w.write(URL_GLOB, struct.pack("<ii", 1 if reader_on_glob else 0, 1 if glob_write_held else 0))
        w.write(URL_GLOB + 8, bytes(0x80))
        w.write(URL_GLOB + 0x500008, struct.pack("<ii", 40, 2))
        requests = [URL_GLOB + 0x500010 + 0x410 * i for i in range(20)]
        for i in range(20):
            w.write(requests[i], struct.pack("<iIQ", 100 + i, 0, PLAY_IMAGE) + b"http://x/%d.jpg\0" % i)
        w.write(URL_GLOB + 0x505150, b"".join(struct.pack("<Q", requests[i] if i < pending else 0)
                                             for i in range(20)))
        w.write(URL_GLOB + 0x5051F0, b"".join(struct.pack("<Q", requests[19 - i] if i < free else 0)
                                             for i in range(20)))
        w.write(URL_GLOB + 0x505290, (b"http://speed/test\0" if bandwidth else b"\0").ljust(0x20, b"\0"))
        w.write(URL_GLOB + 0x505490, struct.pack("<iIq", 77, 0, 5))
        w.write(0x14438BD10, bytes([0x33]) * 0x3798)
        w.write(0x140A4A5C0, struct.pack("<f", ticks_per_ms))
    return setup


CASES.extend([
    {"name": "Url_Load_Work", "ret": "void", "builds": STORE, "imports": WORK_IMPORTS, "fakes": WORK_FAKES,
     "inputs": [{"args": [], "setup": work_setup(**kw)} for kw in (
         {}, {"glob": False}, {"pending": 0}, {"destroying": True}, {"pending": 3},
         {"pending": 3, "opens": ((True, 3000, 1), (False, 0, 0), (True, 50, 1))},
         {"opens": ((False, 0, 0),)}, {"opens": ((False, 0, 1),)}, {"opens": ((True, 3000, 0),)},
         {"opens": ((False, 0, 2),)}, {"reads": (0,)}, {"reads": (-1,)}, {"reads": (0x7FFFFFFF,)},
         {"decode_ok": False}, {"decoded": (9, 4, 4, 2)}, {"decoded": (8, 5, 4, 2)}, {"decoded": (8, 4, 4, 3)},
         {"decoded": (6, 2, 3, 1)}, {"decoded": (0, 0, 0, 0)}, {"decoded": (12, 4, 0, 0)},
         {"decoded": (8, 4, 4, 2), "pitch": 32}, {"desc": (0x10000, 12, 4)}, {"desc": (0, 12, 4)},
         {"desc": (0x10000, 11, 4)}, {"width": 20, "height": 8, "decoded": (8, 4, 4, 2)},
         {"free": 20}, {"free": 0}, {"write_held": True}, {"reader_on_glob": True},
         {"bandwidth": True, "pending": 0, "opens": ((False, 0, 0),)},
         {"bandwidth": True, "pending": 0, "opens": ((False, 0, 1),)},
         {"bandwidth": True, "pending": 0, "reads": (1000,), "ticks": (0, 100, 600, 700, 900, 1800)},
         {"bandwidth": True, "pending": 0, "reads": (0x7FFFFFFF, 1000, 0x7FFFFFFF, 50, 50),
          "ticks": (0, 100, 501, 600, 700, 1200, 1700)},
         {"bandwidth": True, "pending": 0, "reads": (-1, 10, 10), "ticks": (0, 10, 20, 2000)},
         {"bandwidth": True, "pending": 0, "reads": (10, 10, -1), "ticks": (0, 501, 600, 700)},
         {"bandwidth": True, "pending": 0, "opens": ((True, 0, 0),)},
         {"bandwidth": True, "pending": 0, "opens": ((False, 0, 2),)},
         {"glob_write_held": True}, {"contend_on_leave": True}, {"contend_on_leave": True, "pending": 2},
         {"write_on_leave": True},
         # limits between 2^63 and 2^64: the first phase's (x500) with the second ended by a failed read before
         # its limit (x1000, past 2^64) is computed, then the second phase's alone
         {"bandwidth": True, "pending": 0, "reads": (10, -1), "ticks": (0, -1, 0), "ticks_per_ms": 1.9e16},
         {"bandwidth": True, "pending": 0, "reads": (10, 10), "ticks": (0, -1, 0, -1), "ticks_per_ms": 1.0e16},
         {"bandwidth": True, "pending": 1, "opens": ((True, 0, 1), (True, 3000, 1)), "reads": (5, 5, 3000),
          "ticks": (0, 501, 0, 1001)},
     )]},
])


# ---- ui_mp/ui_main_mp.cpp: UI_GeneratePlaylistPopulationTextureInternal (140405380) ----------------------------------
# The 4 MB picture is mapped onto the unused .data stretch at 0x143200000 (compared); zlib's inflate runs for real on
# data compressed here, its allocations served from a compared region by the faked zcalloc.
POP_PIXELS = 0x143200000
POP_DATA = OBJECTS + 0x150000        # the compressed population file (0x10000 bytes readable)
POP_HEAP = OBJECTS + 0x160000        # zcalloc's allocations
_pop = {}


def _pop_zcalloc(mu):
    items, size = mu.reg_read(X.UC_X86_REG_RDX) & 0xFFFFFFFF, mu.reg_read(X.UC_X86_REG_R8) & 0xFFFFFFFF
    _play_log(b"ZALC", mu.reg_read(X.UC_X86_REG_RCX) | items << 32 | size << 40)
    if _pop["alloc_fail"]:
        return 0
    at = _pop["heap"]
    _pop["heap"] = at + ((items * size + 15) & ~15)
    return at


def _pop_zcfree(mu):
    _play_log(b"ZFRE", mu.reg_read(X.UC_X86_REG_RDX))


def _pop_thread_id(m, mu):
    _play_log(b"THRD", 0)
    mu.reg_write(X.UC_X86_REG_RAX, _pop["thread_id"])


def _pop_qsort(m, mu):
    """The CRT's qsort for CompareGeoPoint's order (x, then y): a stable sort, the same in both runs."""
    base, num, width = (mu.reg_read(X.UC_X86_REG_RCX), mu.reg_read(X.UC_X86_REG_RDX),
                        mu.reg_read(X.UC_X86_REG_R8))
    _play_log(b"SORT", num | width << 32)
    if width != 6 or num > 0x10000:
        return
    raw = bytes(mu.mem_read(base, num * 6))
    items = sorted((raw[i:i + 6] for i in range(0, len(raw), 6)), key=lambda e: struct.unpack("<HH", e[:4]))
    m.program_write(base, b"".join(items))


POP_IMPORTS = {**PLAY_IMPORTS, "kernel32.dll!GetCurrentThreadId": (_pop_thread_id, 0),
               "api-ms-win-crt-utility-l1-1-0.dll!qsort": (_pop_qsort, 4)}
POP_FAKES = {"zcalloc": _pop_zcalloc, "zcfree": _pop_zcfree}


def pop_payload(points, count=None, tail=b""):
    """points: (latitude, longitude, players) in hundredths of a degree; count: the header's count."""
    raw = struct.pack("<I", len(points) if count is None else count)
    raw += b"".join(struct.pack("<hhB", lat, lon, n) for lat, lon, n in points) + tail
    return zlib.compress(raw)


def pop_setup(data, main_thread=True, cached_id=True, desc=None, map_hr=0, create_hr=0, width=1024, height=1024,
              alloc_fail=False, positions=(0x100, 0x7F000), thread_id=0x2222):
    def setup(w):
        _play_reset(w)
        _pop.update(heap=POP_HEAP, alloc_fail=alloc_fail, thread_id=thread_id)
        model = play_model(w, desc=desc, map_hr=map_hr)
        model.results[("ID3D11DeviceContext", 14 * 8)] = lambda call: (
            call.write(call.arg(4), struct.pack("<QII", POP_PIXELS, width * 4, 0)), map_hr)[1]
        model.results[("ID3D11Device", 5 * 8)] = lambda call: (call.out_object(2, "ID3D11Resource"), create_hr)[1]
        play_image(w, model, width=width, height=height)
        w.write(PLAY_IMAGE + 0x28, struct.pack("<Q", POP_PIXELS))   # the old pixel pointer, used if Map fails
        w.write(POP_PIXELS, bytes([0x5A]) * 0x40)
        w.write(POP_DATA, data.ljust(0x400, b"\0"))
        w.write(POP_HEAP, bytes(0x100))
        w.write(0x14406FBF0, struct.pack("<I", thread_id if main_thread else 0x3333))
        w.write(0x1441B24F8, struct.pack("<i", positions[0]))
        w.write(0x140A63A58, struct.pack("<i", positions[1]))
        w.write(TLS_BLOCK + 0x3C, struct.pack("<I", thread_id if cached_id else 0))   # g_currentThreadId's cache
    return setup


_POP_POINTS = [(4000, -7400, 3), (4000, -7400, 5), (5150, -12, 9), (-3380, 15100, 1), (3560, 13970, 20),
               (4000, -7400, 1), (0, 0, 0), (-9000, -18000, 7), (9000, 18000, 2), (5150, -12, 4), (1, 2, 255)]
CASES.extend([
    {"name": "UI_GeneratePlaylistPopulationTextureInternal", "ret": "void", "builds": STORE, "imports": POP_IMPORTS,
     "fakes": POP_FAKES,
     "inputs": [{"args": [PLAY_IMAGE, POP_DATA], "setup": pop_setup(data, **kw)} for data, kw in (
         (pop_payload(_POP_POINTS), {}), (pop_payload([]), {}), (pop_payload(_POP_POINTS[:1]), {}),
         (pop_payload(_POP_POINTS[:2]), {}), (pop_payload(_POP_POINTS[:3]), {}),
         (pop_payload([(100, 100, 4)] * 6), {}), (pop_payload([(100, 100, 4), (200, 200, 4)] * 3), {}),
         (pop_payload(_POP_POINTS, count=len(_POP_POINTS) + 5), {}),
         (pop_payload(_POP_POINTS, count=4), {}), (pop_payload(_POP_POINTS[:4], count=0xFFFFFFFF), {}),
         (pop_payload([(32767, -32768, 1), (-32768, 32767, 200), (12345, -2345, 9)]), {}),
         (b"\x78\x9c\xff\xff garbage", {}), (zlib.compress(b"\x05\0\0\0")[:-6] + b"\0" * 8, {}),
         (pop_payload(_POP_POINTS)[:25] + b"\x13\x37" * 8, {}), (b"", {}),
         (pop_payload(_POP_POINTS), {"main_thread": False}), (pop_payload(_POP_POINTS), {"cached_id": False}),
         (pop_payload(_POP_POINTS), {"main_thread": False, "cached_id": False}),
         (pop_payload(_POP_POINTS), {"desc": (0x10000, 1024, 1024)}), (pop_payload(_POP_POINTS), {"create_hr": -1}),
         (pop_payload(_POP_POINTS), {"map_hr": -1}), (pop_payload(_POP_POINTS), {"desc": (0, 1024, 1024)}),
         (pop_payload(_POP_POINTS), {"desc": (0, 1024, 1024), "create_hr": -1}),
         (zlib.compress(struct.pack("<I", 3)), {}),                  # the stream ends with the count
         (pop_payload(_POP_POINTS), {"cached_id": False, "thread_id": 0}),
         (pop_payload(_POP_POINTS), {"cached_id": False, "thread_id": 0, "main_thread": False}),
         (pop_payload(_POP_POINTS), {"width": 600, "height": 1024}),
         (pop_payload([(i * 37 % 9000, i * 91 % 18000 - 9000, i % 7) for i in range(60)]), {}),
     )]},
])
