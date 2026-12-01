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
