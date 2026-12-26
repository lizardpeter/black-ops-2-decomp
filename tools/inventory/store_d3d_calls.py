#!/usr/bin/env python3
"""Every Direct3D 11 / DXGI call the Store exe makes, by engine function: the surface a native renderer replaces.

    python3 tools/inventory/store_d3d_calls.py <t6mp_msstore.exe> [--build t6mp_msstore]
    -> analysis/<build>/d3d/calls.tsv        one row per COM call site
       analysis/<build>/d3d/functions.tsv    one row per engine function that calls Direct3D
       analysis/<build>/d3d/methods.tsv      one row per interface method, with its call and function counts

The Store build is LTCG: there is no D3D wrapper layer left, each engine function calls the COM vtables itself
(`mov rax,[obj]; call [rax+slot*8]`). A site is found from the call and classified by where its receiver came from:

  receiver                                  interface                       confidence
  dx.device (global)                        ID3D11Device                    high
  dx.context, dx.cmdBuf[].context (global)  ID3D11DeviceContext             high
  dx.swapChain, dx.windows[].swapChain      IDXGISwapChain                  high
  gfxCmdBufState.prim.device (global)       ID3D11DeviceContext             high (the render thread's state, read
                                                                            directly by code outside the renderer)
  Release (slot 2) in an asset type's        IUnknown                        medium (DB_RemoveXAssetHandler's
  remove handler                                                            functions release what the loaders made)
  [reg+0xD0] / [reg+0] loads (prim.device,  ID3D11DeviceContext             medium: slot > 42, or the same receiver
  GfxCmdBuf.device), arguments                                              also makes a call only a context has
  the render targets' views and the capture's  IUnknown                        high (OBJECT_GLOBALS, by their names
  objects (globals)                                                         in records/names.tsv)
  anything else                             by slot within renderer code    low (listed for review, not guessed)

A function is listed when it has a high-confidence site, when records/names.tsv gives it a gfx_d3d source file, or
when it lies in the renderer's own object files (the address span of the functions named from gfx_d3d sources) and
has a context site. Sites elsewhere with an unknown receiver are other C++ virtual calls (Demonware, GDK, XAudio2)
and are left out. Only the exe is read; names and statuses come from records/ and analysis/.

    python3 tools/inventory/store_d3d_calls.py <exe> --check
compares with the committed tables instead of writing them, ignoring the columns that only repeat records/ (names,
sources, statuses): CI's check that the tables are what this tool produces.
"""
import csv
import difflib
import hashlib
import sys
import tomllib
from collections import Counter, defaultdict
from pathlib import Path

import capstone
import capstone.x86_const as x86
import pefile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
csv.field_size_limit(1 << 30)

DEVICE = """QueryInterface AddRef Release CreateBuffer CreateTexture1D CreateTexture2D CreateTexture3D
CreateShaderResourceView CreateUnorderedAccessView CreateRenderTargetView CreateDepthStencilView CreateInputLayout
CreateVertexShader CreateGeometryShader CreateGeometryShaderWithStreamOutput CreatePixelShader CreateHullShader
CreateDomainShader CreateComputeShader CreateClassLinkage CreateBlendState CreateDepthStencilState
CreateRasterizerState CreateSamplerState CreateQuery CreatePredicate CreateCounter CreateDeferredContext
OpenSharedResource CheckFormatSupport CheckMultisampleQualityLevels CheckCounterInfo CheckCounter CheckFeatureSupport
GetPrivateData SetPrivateData SetPrivateDataInterface GetFeatureLevel GetCreationFlags GetDeviceRemovedReason
GetImmediateContext SetExceptionMode GetExceptionMode""".split()
CONTEXT = """QueryInterface AddRef Release GetDevice GetPrivateData SetPrivateData SetPrivateDataInterface
VSSetConstantBuffers PSSetShaderResources PSSetShader PSSetSamplers VSSetShader DrawIndexed Draw Map Unmap
PSSetConstantBuffers IASetInputLayout IASetVertexBuffers IASetIndexBuffer DrawIndexedInstanced DrawInstanced
GSSetConstantBuffers GSSetShader IASetPrimitiveTopology VSSetShaderResources VSSetSamplers Begin End GetData
SetPredication GSSetShaderResources GSSetSamplers OMSetRenderTargets OMSetRenderTargetsAndUnorderedAccessViews
OMSetBlendState OMSetDepthStencilState SOSetTargets DrawAuto DrawIndexedInstancedIndirect DrawInstancedIndirect
Dispatch DispatchIndirect RSSetState RSSetViewports RSSetScissorRects CopySubresourceRegion CopyResource
UpdateSubresource CopyStructureCount ClearRenderTargetView ClearUnorderedAccessViewUint ClearUnorderedAccessViewFloat
ClearDepthStencilView GenerateMips SetResourceMinLOD GetResourceMinLOD ResolveSubresource ExecuteCommandList
HSSetShaderResources HSSetShader HSSetSamplers HSSetConstantBuffers DSSetShaderResources DSSetShader DSSetSamplers
DSSetConstantBuffers CSSetShaderResources CSSetUnorderedAccessViews CSSetShader CSSetSamplers CSSetConstantBuffers
VSGetConstantBuffers PSGetShaderResources PSGetShader PSGetSamplers VSGetShader PSGetConstantBuffers IAGetInputLayout
IAGetVertexBuffers IAGetIndexBuffer GSGetConstantBuffers GSGetShader IAGetPrimitiveTopology VSGetShaderResources
VSGetSamplers GetPredication GSGetShaderResources GSGetSamplers OMGetRenderTargets
OMGetRenderTargetsAndUnorderedAccessViews OMGetBlendState OMGetDepthStencilState SOGetTargets RSGetState
RSGetViewports RSGetScissorRects HSGetShaderResources HSGetShader HSGetSamplers HSGetConstantBuffers
DSGetShaderResources DSGetShader DSGetSamplers DSGetConstantBuffers CSGetShaderResources CSGetUnorderedAccessViews
CSGetShader CSGetSamplers CSGetConstantBuffers ClearState Flush GetType GetContextFlags FinishCommandList""".split()
SWAPCHAIN = """QueryInterface AddRef Release SetPrivateData SetPrivateDataInterface GetPrivateData GetParent GetDevice
Present GetBuffer SetFullscreenState GetFullscreenState GetDesc ResizeBuffers ResizeTarget GetContainingOutput
GetFrameStatistics GetLastPresentCount""".split()
assert len(DEVICE) == 43 and len(CONTEXT) == 115 and len(SWAPCHAIN) == 18
METHODS = {"ID3D11Device": DEVICE, "ID3D11DeviceContext": CONTEXT, "IDXGISwapChain": SWAPCHAIN}

# The Store's dx (include/gfx_d3d/r_dx.h): offsets of the COM pointers it holds (the same in both Store builds); its
# address is the build's records/names.tsv row, set by main()
DX = None
DX_SIZE = 0x3C810


def dx_field(off):
    """(field name, interface) for a pointer loaded from dx+off, or None."""
    if off == 0x8:
        return "dx.device", "ID3D11Device"
    if off == 0x10:
        return "dx.context", "ID3D11DeviceContext"
    if 0x18 <= off < 0x38:
        return f"dx.constBuffer[{(off - 0x18) // 8}]", "ID3D11Buffer"
    if 0x498 <= off < 0x498 + 4 * 0x298:
        idx, rel = divmod(off - 0x498, 0x298)
        if 0x88 <= rel < 0x190:
            return f"dx.cmdBuf[{idx}].context[{(rel - 0x88) // 8}]", "ID3D11DeviceContext"
        if rel >= 0x190:
            return f"dx.cmdBuf[{idx}].list[{(rel - 0x190) // 8}]", "ID3D11CommandList"
    if 0x3C768 <= off < 0x3C7A8:
        return f"dx.fencePool[{(off - 0x3C768) // 8}]", "ID3D11Query"
    if off == 0x3C7E0:
        return "dx.windows[0].swapChain", "IDXGISwapChain"
    if off == 0x3C7E8:
        return "dx.windows[0].view", "ID3D11View"
    if off == 0x3C7F8:
        return "dx.swapChain", "IDXGISwapChain"
    if off == 0x3C800:
        return "dx.backBuffer", "ID3D11Texture2D"
    if off == 0x3C808:
        return "dx.flushGpuQuery", "ID3D11Query"
    return None


def full_reg(md, reg):
    """The 64-bit register a (sub)register belongs to, by name."""
    n = md.reg_name(reg)
    if not n:
        return None
    table = {"eax": "rax", "ebx": "rbx", "ecx": "rcx", "edx": "rdx", "esi": "rsi", "edi": "rdi", "ebp": "rbp",
             "esp": "rsp"}
    if n in table:
        return table[n]
    if n.startswith("r") and n[-1] in "dwb" and n[1:-1].isdigit():
        return n[:-1]
    return n


def writes(md, insn, reg_name):
    """True when insn's first operand is a write to reg_name (mov/lea/xor/... dst)."""
    if not insn.operands:
        return False
    op = insn.operands[0]
    if op.type != x86.X86_OP_REG or not (op.access & capstone.CS_AC_WRITE):
        return False
    return full_reg(md, op.reg) == reg_name


# Whether the function being read keeps a frame pointer in rbp (it sets rbp from rsp near its entry). LTCG code
# without one uses rbp as an ordinary register, receivers included.
FRAME = [False]


def frame_pointer(md, insns):
    for insn in insns[:24]:
        if insn.id in (x86.X86_INS_MOV, x86.X86_INS_LEA) and writes(md, insn, "rbp"):
            src = insn.operands[1]
            reg = src.reg if src.type == x86.X86_OP_REG else src.mem.base if src.type == x86.X86_OP_MEM else 0
            return bool(reg) and full_reg(md, reg) == "rsp"
    return False


def define(md, insns, i, reg_name, depth=0):
    """Where the value in reg_name at instruction index i came from: a provenance string.

    Follows register copies and stack spills backwards through the linear listing (LTCG code keeps receivers in
    callee-saved registers, so this resolves most sites; anything crossing a join it cannot see says "unknown")."""
    if depth > 6:
        return "unknown"
    for j in range(i - 1, max(-1, i - 400), -1):
        insn = insns[j]
        if insn.id == x86.X86_INS_CALL and reg_name in ("rax", "rcx", "rdx", "r8", "r9", "r10", "r11"):
            return "result" if reg_name == "rax" else "unknown"
        if not writes(md, insn, reg_name):
            continue
        if insn.id not in (x86.X86_INS_MOV, x86.X86_INS_LEA, x86.X86_INS_MOVZX, x86.X86_INS_MOVSXD):
            return "unknown"
        src = insn.operands[1]
        if src.type == x86.X86_OP_REG:
            return define(md, insns, j, full_reg(md, src.reg), depth + 1)
        if src.type != x86.X86_OP_MEM or src.mem.index:
            return "unknown"
        base = full_reg(md, src.mem.base) if src.mem.base else None
        if base == "rip":
            target = insn.address + insn.size + src.mem.disp
            return f"{'&' if insn.id == x86.X86_INS_LEA else ''}global:{target:X}"
        if insn.id == x86.X86_INS_LEA:
            inner = define(md, insns, j, base, depth + 1)
            if inner.startswith("&global:"):
                return f"&global:{int(inner[8:], 16) + src.mem.disp:X}"
            return "unknown"
        if base == "rsp" or (base == "rbp" and FRAME[0]):
            # a spilled value: find the store to the same slot
            for k in range(j - 1, max(-1, j - 400), -1):
                st = insns[k]
                if st.id == x86.X86_INS_MOV and st.operands[0].type == x86.X86_OP_MEM:
                    m = st.operands[0].mem
                    if (m.base and full_reg(md, m.base) == base and not m.index and m.disp == src.mem.disp
                            and st.operands[1].type == x86.X86_OP_REG):
                        return define(md, insns, k, full_reg(md, st.operands[1].reg), depth + 1)
            return "unknown"
        inner = define(md, insns, j, base, depth + 1)
        if inner.startswith("&global:"):
            return f"global:{int(inner[8:], 16) + src.mem.disp:X}"
        return f"[{inner}+{src.mem.disp:#x}]"
    # not written in the function before i: an argument if it is an argument register
    return {"rcx": "arg0", "rdx": "arg1", "r8": "arg2", "r9": "arg3"}.get(reg_name, "unknown")


# GfxCmdBufState.prim.device's offset (include/gfx_d3d/r_state_store.h); the global's address is records/names.tsv's
STATE_PRIM_DEVICE = 0xD0
STATE_GLOBALS = set()  # gfxCmdBufState's prim.device, set by main() from records/names.tsv
REMOVE_HANDLERS_COUNT = 0x3C  # ASSET_TYPE_COUNT (the server PDB's XAssetType): DB_RemoveXAssetHandler's entries


def remove_handlers(pe, base, table_va):
    """The functions DB_RemoveXAssetHandler points at, through the one-jump thunks LTCG leaves for some."""
    out = set()
    for k in range(REMOVE_HANDLERS_COUNT):
        target = pe.get_qword_at_rva(table_va - base + 8 * k)
        if not target:
            continue
        code = pe.get_data(target - base, 5)
        if code[0] == 0xE9:
            target = target + 5 + int.from_bytes(code[1:5], "little", signed=True)
        out.add(target)
    return out


# the exe's own globals that hold Direct3D objects, by their name in records/names.tsv: the pointers' offsets in each
OBJECT_GLOBALS = {"store_renderTargets": [32 * i + k for i in range(72) for k in (8, 16)],  # colour and depth views
                  "store_webmCaptureTexture": [0], "store_webmCaptureStaging": [0, 8], "store_webmCaptureView": [0]}
OBJECTS = {}  # filled in by main: address -> receiver name


def classify_receiver(prov):
    """(receiver name, interface, confidence) from a provenance string."""
    if prov.startswith("global:"):
        va = int(prov[7:], 16)
        if va in OBJECTS:
            return OBJECTS[va], "IUnknown", "high"
        if va in STATE_GLOBALS:
            return "gfxCmdBufState.prim.device", "ID3D11DeviceContext", "high"
        if DX is not None and DX <= va < DX + DX_SIZE:
            f = dx_field(va - DX)
            if f:
                return f[0], f[1], "high"
            return f"dx+{va - DX:#x}", "", "low"
        return prov, "", "low"
    return prov, "", "low"


def main():
    exe = Path(sys.argv[1])
    build = sys.argv[sys.argv.index("--build") + 1] if "--build" in sys.argv else "t6mp_msstore"
    cfg = tomllib.loads((ROOT / "target.toml").read_text())
    spec = next(b for b in cfg["build"] if b["id"] == build)
    data = exe.read_bytes()
    if hashlib.sha256(data).hexdigest() != spec["exe"]["sha256"]:
        sys.exit("exe sha256 does not match target.toml")
    if build not in ("t6mp_msstore", "t6zm_msstore", "t6sp_msstore"):
        sys.exit("dx offsets are mapped for the Store builds only")
    pe = pefile.PE(data=data, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    text = next(s for s in pe.sections if s.Name.rstrip(b"\0") == b".text")
    text_va = base + text.VirtualAddress
    text_bytes = text.get_data()

    fns = []
    root = {}  # a chained .pdata part's function
    listing = ROOT / "analysis" / build / "functions.tsv"
    if listing.exists():  # Ghidra's functions
        with open(listing, newline="") as f:
            for r in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
                va, size = int(r["va"], 16), int(r["size"])
                if text_va <= va < text_va + len(text_bytes) and size:
                    fns.append((va, size))
    else:  # a build without a Ghidra analysis (t6zm_msstore): .pdata, every non-leaf function and its chained parts
        parent = {}
        with open(ROOT / "analysis" / build / "pdata.tsv", newline="") as f:
            for r in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
                va, size = int(r["va"], 16), int(r["size"])
                if text_va <= va < text_va + len(text_bytes) and size:
                    fns.append((va, size))
                    if r.get("part_of"):
                        parent[va] = int(r["part_of"], 16)
        for va in parent:
            top = va
            while top in parent:
                top = parent[top]
            root[va] = top
    names, sources = {}, {}
    handler_table = None
    with open(ROOT / "records" / "names.tsv", newline="") as f:
        for r in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
            if r["build"] == build and r["kind"] == "function":
                names[int(r["va"], 16)] = r["name"]
                sources[int(r["va"], 16)] = r["source"]
            if r["build"] == build and r["kind"] == "data" and r["name"] == "gfxCmdBufState":
                STATE_GLOBALS.add(int(r["va"], 16) + STATE_PRIM_DEVICE)
            if r["build"] == build and r["kind"] == "data" and r["name"] == "dx":
                global DX
                DX = int(r["va"], 16)
            if r["build"] == build and r["kind"] == "data" and r["name"] in OBJECT_GLOBALS:
                for offset in OBJECT_GLOBALS[r["name"]]:
                    OBJECTS[int(r["va"], 16) + offset] = r["name"] + (f"+{offset:#x}" if offset else "")
            if r["build"] == build and r["kind"] == "data" and r["name"] == "DB_RemoveXAssetHandler":
                handler_table = int(r["va"], 16)
    status = {}
    with open(ROOT / "records" / "functions.tsv", newline="") as f:
        for r in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
            if r["build"] == build:
                status[int(r["va"], 16)] = r["status"]

    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.detail = True
    sites = []  # (fn, site, slot, receiver, interface, confidence, provenance)
    for va, size in fns:
        code = text_bytes[va - text_va:va - text_va + size]
        insns = list(md.disasm(code, va))
        FRAME[0] = frame_pointer(md, insns)
        per_fn = []
        for i, insn in enumerate(insns):
            if insn.id != x86.X86_INS_CALL or insn.operands[0].type != x86.X86_OP_MEM:
                continue
            m = insn.operands[0].mem
            if not m.base or m.index or m.disp < 0 or m.disp % 8 or m.disp > 0x400:
                continue
            vt = full_reg(md, m.base)
            if vt in ("rip", "rsp") or (vt == "rbp" and FRAME[0]):
                continue
            # the vtable register must have been loaded from [receiver]
            recv_reg = None
            for j in range(i - 1, max(-1, i - 60), -1):
                d = insns[j]
                if d.id == x86.X86_INS_CALL:
                    break
                if writes(md, d, vt):
                    if (d.id == x86.X86_INS_MOV and d.operands[1].type == x86.X86_OP_MEM
                            and d.operands[1].mem.base and not d.operands[1].mem.index
                            and d.operands[1].mem.disp == 0
                            and full_reg(md, d.operands[1].mem.base) not in ("rip", "rsp")
                            and not (full_reg(md, d.operands[1].mem.base) == "rbp" and FRAME[0])):
                        recv_reg = (j, full_reg(md, d.operands[1].mem.base))
                    break
            if not recv_reg:
                continue
            prov = define(md, insns, recv_reg[0], recv_reg[1])
            recv, iface, conf = classify_receiver(prov)
            per_fn.append([va, insn.address, m.disp // 8, recv, iface, conf, prov])
        sites += per_fn
    if DX is None:
        sys.exit(f"records/names.tsv has no dx row for {build}")
    for s_ in sites:
        s_[0] = root.get(s_[0], s_[0])

    # The renderer's own object files: the span holding the middle 90% of the functions records/names.tsv attributes
    # to gfx_d3d sources, widened to 64 KiB (the outliers are inlined helpers the linker placed elsewhere). Other
    # C++ code with large vtables (1406xxxxx) must stay out: its calls look like context calls by slot alone.
    gfx = sorted(va for va, src in sources.items() if src.startswith("gfx_d3d/"))
    cut = max(1, len(gfx) // 20)
    span = (gfx[cut] & ~0xFFFF, (gfx[-cut - 1] | 0xFFFF) + 1)
    by_fn = defaultdict(list)
    for s in sites:
        by_fn[s[0]].append(s)
    renderer = {s[0] for s in sites if s[5] == "high"}
    renderer |= {va for va in gfx if va in by_fn}
    # an asset type's remove handler releases what that type's loader made: for the renderer's types (models,
    # materials, technique sets, images) Direct3D objects
    for va in (remove_handlers(pe, base, handler_table) if handler_table else ()):
        for s in by_fn.get(va, []):
            if not s[4] and s[2] == 2:
                s[3], s[4], s[5] = "asset object", "IUnknown", "medium"
                renderer.add(va)
    for va, ss in by_fn.items():
        in_span = span[0] <= va < span[1]
        # state->prim.device (GfxCmdBufState + 0xD0, include/gfx_d3d/r_state_store.h): the state's context
        for s in ss:
            if not s[4] and s[6].endswith("+0xd0]") and (in_span or va in renderer) and s[2] < 115:
                s[3], s[4], s[5] = "state.prim.device", "ID3D11DeviceContext", "medium"
        if not (in_span or va in renderer):
            continue
        # an argument or a field that makes a call only a context has (slot > 42) is a context at its other sites
        ctx_like = {s[6] for s in ss if not s[4] and 42 < s[2] < 115 and s[6] != "unknown"}
        for s in ss:
            if not s[4] and s[6] in ctx_like:
                s[4], s[5] = "ID3D11DeviceContext", "medium"
        if in_span and any(s[4] for s in ss):
            renderer.add(va)
    print(f"gfx_d3d span {span[0]:X}-{span[1]:X}")

    out = ROOT / "analysis" / build / "d3d"
    check = "--check" in sys.argv
    if check:
        import tempfile
        committed, out = out, Path(tempfile.mkdtemp())
    out.mkdir(parents=True, exist_ok=True)
    rows = []
    for fn, site, slot, recv, iface, conf, prov in sorted(sites):
        if fn not in renderer:
            continue
        if iface in METHODS:
            method = METHODS[iface][slot] if slot < len(METHODS[iface]) else f"slot{slot}"
        elif slot <= 2:
            method = ("QueryInterface", "AddRef", "Release")[slot]
            iface = iface or "IUnknown"
            conf = conf if conf == "high" else "medium"
        else:
            method = f"slot{slot}"
            iface = "" if iface == "IUnknown" else iface  # an object whose interface isn't known
        rows.append({"function": f"{fn:X}", "name": names.get(fn, ""), "site": f"{site:X}", "slot": slot,
                     "interface": iface, "method": method, "receiver": recv, "confidence": conf})
    with open(out / "calls.tsv", "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n")
        w.writeheader()
        w.writerows(rows)

    per = defaultdict(list)
    for r in rows:
        per[r["function"]].append(r)
    with open(out / "functions.tsv", "w", newline="") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(["function", "name", "source", "status", "sites", "unclassified", "methods"])
        for fn in sorted(per):
            va = int(fn, 16)
            rs = per[fn]
            meth = Counter(f"{r['interface'].replace('ID3D11', '').replace('IDXGI', '')}::{r['method']}" for r in rs
                           if not r["method"].startswith("slot"))
            w.writerow([fn, names.get(va, ""), sources.get(va, ""), status.get(va, "located"), len(rs),
                        sum(r["method"].startswith("slot") for r in rs),
                        " ".join(f"{k}x{v}" if v > 1 else k for k, v in sorted(meth.items()))])
    meth = defaultdict(lambda: [0, set()])
    for r in rows:
        k = (r["interface"], r["method"])
        meth[k][0] += 1
        meth[k][1].add(r["function"])
    with open(out / "methods.tsv", "w", newline="") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(["interface", "method", "sites", "functions"])
        for (iface, method), (n, fs) in sorted(meth.items(), key=lambda kv: (kv[0][0], -kv[1][0])):
            w.writerow([iface, method, n, len(fs)])
    if check:
        def table(path, drop):
            with open(path, newline="") as f:
                return [{k: v for k, v in r.items() if k not in drop} for r in csv.DictReader(f, delimiter="\t")]
        stale = []
        for name, drop in (("calls.tsv", {"name"}), ("functions.tsv", {"name", "source", "status"}), ("methods.tsv", set())):
            if table(out / name, drop) != table(committed / name, drop):
                stale.append(name)
        if stale:
            # Report all three generated files together so a changed site can be checked against
            # its function and method totals. Keep the comparison above independent of labels.
            for name in ("calls.tsv", "functions.tsv", "methods.tsv"):
                path = committed / name
                before = path.read_text().splitlines()
                after = (out / name).read_text().splitlines()
                rel = path.relative_to(ROOT).as_posix()
                for line in difflib.unified_diff(before, after, "a/" + rel, "b/" + rel, n=2, lineterm=""):
                    print(line)
                print(f"{rel} generated sha256 {hashlib.sha256((out / name).read_bytes()).hexdigest()}")
            # Keep the stderr failure message out of the last buffered diff hunk in CI.
            sys.stdout.flush()
            sys.exit(f"{build}: stale {', '.join(stale)}. Run without --check and commit the generated tables.")
        print("the committed tables match")
    done = sum(1 for fn in per if status.get(int(fn, 16), "located") in ("matches", "integrated"))
    print(f"{len(rows)} sites in {len(per)} functions ({done} of them reconstructed and matching); "
          f"{sum(r['method'].startswith('slot') for r in rows)} sites unclassified")


if __name__ == "__main__":
    main()
