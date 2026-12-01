"""gfx_d3d/r_state.cpp: R_DX11_ReleaseSamplerStates (server; the Store build inlines it into RB_SwapBuffers). Each
sampler state is a com.py object, so every Release is compared, and the table's cleared slots are compared writes.
"""
import random
import struct

from com import ComModel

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
from harness import OBJECTS  # noqa: E402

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
    ("ID3D11DeviceContext", 44 * 8): {1: 24},
}


def write_dvar(w, slot_va, obj_va, enabled, dtype=1, val=0):
    if not enabled:
        w.write(slot_va, struct.pack("<Q", 0))
        return
    w.write(obj_va + 0x18, struct.pack("<i", dtype))
    if dtype == 2:
        w.write(obj_va + 0x20, struct.pack("<f", float(val)) + bytes(12))
    else:
        w.write(obj_va + 0x20, struct.pack("<i", int(val)) + bytes(12))
    w.write(slot_va, struct.pack("<Q", obj_va))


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
    {"name": "Store_CreateStateBits", "ret": "void", "builds": STORE,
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
    {"name": "Store_SetState", "ret": "void", "builds": STORE,
     "inputs": [{"args": [CMD_STATE_OBJ, MAT_STATES_OBJ], "setup": pass_decl_setup(True, True, True, True, 0, 0, 0)}]},
    {"name": "Store_SetStreamSource", "ret": "void", "builds": STORE,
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
    {"name": "Store_SetVertexData", "ret": "int", "builds": STORE, "imports": CRIT_IMPORTS,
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


def debug_features_setup(c_idx, a_idx, n_val, s_idx, g_idx, o_idx):
    def run(w):
        write_dvar(w, DVAR_COLOR_MAP_VA, DVAR_DBG_BASE + 0x80, True, 6, c_idx)
        write_dvar(w, DVAR_ALPHA_MAP_VA, DVAR_DBG_BASE + 0x100, True, 6, a_idx)
        write_dvar(w, DVAR_NORMAL_MAP_VA, DVAR_DBG_BASE + 0x180, True, 2, n_val)
        write_dvar(w, DVAR_SPECULAR_MAP_VA, DVAR_DBG_BASE + 0x200, True, 6, s_idx)
        write_dvar(w, DVAR_GLOSS_MAP_VA, DVAR_DBG_BASE + 0x280, True, 6, g_idx)
        write_dvar(w, DVAR_OCCLUSION_MAP_VA, DVAR_DBG_BASE + 0x300, True, 6, o_idx)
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


CASES += [
    {"name": "R_InitCmdBufSourceState", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ, CMD_INPUT_VA if g else INPUT_ARG_OBJ, cv],
                 "setup": init_source_setup(g, dbg, cv)}
                for g in (False, True) for dbg in (0, 2, 6) for cv in (0, 1)]},
    {"name": "R_SetDebugShaderFeatures", "ret": "void", "builds": STORE,
     "inputs": [{"args": [SOURCE_STATE_OBJ], "setup": debug_features_setup(c, a, n, 1, 3, 2)}
                for c, a, n in ((0, 0, 0.0), (2, 1, 1.0), (4, 2, 0.5))]},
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
                for c in (False, True)]},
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
     "fakes": {"R_UpdateVertexDecl": lambda mu: None, "Store_SetStreamSource": lambda mu: None,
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
               "R_SetIndexDataIndexCount": lambda mu: 4, "Store_SetVertexData": lambda mu: 8,
               "Store_SetStreamSource": lambda mu: None, "R_DrawIndexedPrimitive": lambda mu: None},
     "inputs": [{"args": [SMODEL_LIST_OBJ, CMD_CTX_OBJ], "setup": smodel_nonopt_setup(c)} for c in (0, 2)]},
]
