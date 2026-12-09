#!/usr/bin/env python3
"""What the game's shaders use: the instruction set, operand kinds and declarations the Vulkan renderer's shader
compiler (enhanced/gfx_vk/dxbc_spirv.cpp) has to handle exactly.

    python3 tools/shaders/dxbc_census.py <dxbc-dir> [--build t6mp_msstore]
    -> analysis/<build>/shaders/census.tsv   kind, name, shaders using it, uses

<dxbc-dir> is tools/shaders/extract.py's output. Kinds: `shader` (program type and version), `chunk`, `opcode`,
`operand` (operand types), `index` (how registers are indexed: immediate or relative), `texture` (dimension and
return type), `sampler` (default or comparison), `interpolation`, `system_value`, `constant_buffer` (the largest
size declared per register), `test` (zero / non-zero tests), `extended` (sample offsets, operand modifiers).
"""
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "shaders"))
import sm4  # noqa: E402

TEXTURE = {1: "buffer", 2: "1d", 3: "2d", 4: "2dms", 5: "3d", 6: "cube", 7: "1darray", 8: "2darray", 9: "2dmsarray"}
INTERPOLATION = {1: "constant", 2: "linear", 3: "linear_centroid", 4: "linear_noperspective",
                 5: "linear_noperspective_centroid", 6: "linear_sample", 7: "linear_noperspective_sample"}
MODIFIER = {1: "neg", 2: "abs", 3: "absneg"}


def main():
    src = Path(sys.argv[1])
    build = sys.argv[sys.argv.index("--build") + 1] if "--build" in sys.argv else "t6mp_msstore"
    uses, users = Counter(), defaultdict(set)
    cb_size = Counter()
    files = sorted(src.glob("*.dxbc"))

    def note(kind, name, f):
        uses[kind, name] += 1
        users[kind, name].add(f)

    def operand(o, f):
        note("operand", o.type, f)
        if o.modifier:
            note("extended", "operand_" + MODIFIER.get(o.modifier, str(o.modifier)), f)
        for d, (_, rel) in enumerate(o.indices):
            note("index", f"{o.type}[{d}] {'relative' if rel is not None else 'immediate'}", f)
            if rel is not None:
                operand(rel, f)

    for path in files:
        data = path.read_bytes()
        f = path.name
        for tag in sm4.chunks(data):
            note("chunk", tag.decode(), f)
        code = sm4.chunks(data)[b"SHDR"]
        version = struct.unpack_from("<I", code)[0]
        note("shader", f"{ {0: 'ps', 1: 'vs', 2: 'gs'}.get(version >> 16, version >> 16)}_{version >> 4 & 15}_{version & 15}", f)
        s = sm4.Shader(data)
        if s.icb is not None:
            note("extended", "immediate_constant_buffer", f)
        for ins in s.declarations + s.code:
            note("opcode", ins.name, f)
            for o in ins.operands:
                operand(o, f)
            if ins.offsets:
                note("extended", "sample_offset", f)
            if ins.name == "DCL_RESOURCE":
                note("texture", f"{TEXTURE.get(ins.token >> 11 & 31, ins.token >> 11 & 31)} return {ins.extra:#06x}", f)
            elif ins.name == "DCL_SAMPLER":
                note("sampler", "comparison" if ins.token >> 11 & 15 == 1 else "default", f)
            elif ins.name.startswith("DCL_INPUT_PS"):
                note("interpolation", INTERPOLATION.get(ins.token >> 11 & 15, str(ins.token >> 11 & 15)), f)
            if ins.name in sm4.NAMED_DECLARATIONS:
                note("system_value", f"{ins.name} {ins.extra}", f)
            if ins.name in ("IF", "BREAKC", "CONTINUEC", "RETC", "DISCARD"):
                note("test", f"{ins.name} {'nonzero' if ins.nonzero else 'zero'}", f)
            if ins.saturate and not ins.name.startswith("DCL_"):
                note("extended", "saturate", f)
        for reg, size in s.constant_buffers.items():
            note("constant_buffer", f"cb{reg}", f)
            cb_size[reg] = max(cb_size[reg], size)

    out = ROOT / "analysis" / build / "shaders"
    out.mkdir(parents=True, exist_ok=True)
    with open(out / "census.tsv", "w") as w:
        w.write("kind\tname\tshaders\tuses\n")
        w.write(f"shader\tall\t{len(files)}\t{len(files)}\n")
        for (kind, name), n in sorted(uses.items(), key=lambda kv: (kv[0][0], -kv[1], kv[0][1])):
            label = f"{name} (largest {cb_size[int(name[2:])]} float4)" if kind == "constant_buffer" else name
            w.write(f"{kind}\t{label}\t{len(users[kind, name])}\t{n}\n")
    print(f"{len(files)} shaders -> {out / 'census.tsv'}")


if __name__ == "__main__":
    main()
