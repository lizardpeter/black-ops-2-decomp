#!/usr/bin/env python3
"""The Vulkan renderer's shaders against Direct3D's semantics, on every shader of the given zones.

    python3 tests/vulkan/test_shaders.py <dxbc-dir> [--work DIR] [--limit N] [--seeds N]

<dxbc-dir> holds the shaders tools/shaders/extract.py took out of the zones. For each one:

1. enhanced/gfx_vk/dxbc_spirv.cpp compiles it and spirv-val accepts the module for Vulkan 1.3;
2. it runs on a Vulkan device (tests/vulkan/shader_runner.cpp; lavapipe in CI) with random constants, inputs and
   texture colours, and tools/shaders/sm4.py (the reference interpreter, written from the Direct3D specification)
   runs the bytecode on the same values. Every output component the shader writes must agree: bit for bit when the
   bits aren't a float the device could round differently, otherwise within the tolerance below.

Where the reference's own result is a NaN or an infinity (log2 of a negative random colour and the like), or swings
with the last bits of a logarithm (see FUNCTION_ERROR below), the component is skipped for that run; every
output component a shader writes must be compared in at least one run, or the shader is "undecided". The runs use
different input ranges (signed, then two positive ranges) so that few results are undefined in all of them.

Every shader is compiled as the game compiles it, with the late latch's camera block (docs/late-latch.md). The first run
of each gives it the identity, the others a random turn of clip space; the reference runs the bytecode on constants whose camera matrices
have the turn already in them, which is what the compiled shader must amount to. Before that, every vertex shader's
reflection data is checked: the camera matrices are where CameraRow (dxbc_spirv.h) says, no other constant is there, and
every vertex shader makes its position with one of them.

Fails if any shader doesn't compile, validate or agree, or is undecided (also a loop that doesn't end on random inputs)
without being listed in tests/vulkan/undecided.txt.
"""
import argparse
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "shaders"))
import sm4  # noqa: E402

SENTINEL = np.float32(-12345.0)
# No device rounds log2, exp2, sin, cos, rsq and sqrt exactly, and one may fuse or reorder mad, dot and div. What that
# does to a shader's result depends on the shader: specular code raises to powers up to 8192. So the reference runs
# three times, exactly and with those results pushed up and down by the errors below, and the device must be inside
# the span of the three, widened by MARGIN on each side, plus REL / ABS. A component whose span is wider than
# ILL_CONDITIONED of its value says nothing either way on those inputs and is skipped like a non-finite one.
FUNCTION_ERROR, ARITHMETIC_ERROR = 1e-5, 3e-7
MARGIN, REL, ABS = 4.0, 2e-5, 2e-6
ILL_CONDITIONED = 0.02


def build(work: Path):
    work.mkdir(parents=True, exist_ok=True)
    common = ["-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror", "-Wno-missing-field-initializers", "-DT6_VULKAN", "-DT6_EXPLICIT", "-ffp-contract=off", f"-I{ROOT / 'enhanced' / 'include'}"]
    compiler = ROOT / "enhanced" / "gfx_vk" / "dxbc_spirv.cpp"
    subprocess.run(["clang++", *common, ROOT / "tests" / "vulkan" / "dxbc_spirv_tool.cpp", compiler, "-o", work / "dxbc_spirv_tool"], check=True)
    subprocess.run(["clang++", *common, ROOT / "tests" / "vulkan" / "shader_runner.cpp", compiler, "-lvulkan", "-o", work / "shader_runner"], check=True)
    subprocess.run(["glslangValidator", "-V", "--quiet", ROOT / "tests" / "vulkan" / "passthrough.vert", "-o", work / "passthrough.spv"], check=True)


def make_inputs(rng, seed):
    """Random values. Run 0: constants mostly in [0, 1) with some signed rows, inputs signed. Later runs: everything
    positive, in [0.05, 1) and then [0.3, 0.7), where logarithms and square roots of differences are mostly defined."""
    textures = rng.random((32, 4), dtype=np.float32)
    if seed % 3 == 0:
        constants = rng.random((4, 256, 4), dtype=np.float32)
        signed = rng.random((4, 256, 1)) < 0.3
        constants = np.where(signed, constants * 2 - 1, constants).astype(np.float32)
        inputs = (rng.random((16, 4), dtype=np.float32) * 2 - 1).astype(np.float32)
        inputs[:, 3] = np.abs(inputs[:, 3]) + 0.25  # w components away from zero
        return constants, inputs, textures
    low, high = (0.05, 1.0) if seed % 3 == 1 else (0.3, 0.7)
    constants = (low + rng.random((4, 256, 4), dtype=np.float32) * (high - low)).astype(np.float32)
    inputs = (low + rng.random((16, 4), dtype=np.float32) * (high - low)).astype(np.float32)
    textures = (low + textures * (high - low)).astype(np.float32)
    return constants, inputs, textures


# dxbc_spirv.h's CameraRow: (cb register, first row) of each matrix that ends (or starts) in clip space
TO_CLIP = {"projectionMatrix": (0, 32), "viewProjectionMatrix": (0, 36), "worldViewProjectionMatrix": (1, 4)}
FROM_CLIP = {"inverseViewProjectionMatrix": (0, 44)}


def make_camera(rng, seed):
    """The camera block: clip' = clip @ turn (columns), its inverse (rows). Clip z is never moved."""
    turn = np.eye(4)
    if seed:
        keep = np.array([0, 1, 3])
        turn[np.ix_(keep, keep)] += rng.random((3, 3)) * 0.4 - 0.2
    return np.concatenate([turn.T, np.linalg.inv(turn)]).astype(np.float32)


def turned_constants(constants, camera):
    out = constants.copy()
    to_clip, from_clip = camera[:4].astype(np.float64), camera[4:].astype(np.float64)
    for cb, row in TO_CLIP.values():
        out[cb, row:row + 4] = to_clip @ constants[cb, row:row + 4]        # row j holds column j of the matrix
    for cb, row in FROM_CLIP.values():
        out[cb, row:row + 4] = constants[cb, row:row + 4] @ from_clip.T
    return out


def constant_names(dxbc):
    """{name: (cb register, byte offset, size)} of the constants the shader uses, from its RDEF chunk."""
    r = sm4.chunks(dxbc)[b"RDEF"]
    text = lambda at: r[at:r.index(b"\0", at)].decode()
    buffers, buffers_at, bindings, bindings_at = struct.unpack_from("<4I", r, 0)
    registers, out = {}, {}
    for i in range(bindings):
        name, kind, _, _, _, register, _, _ = struct.unpack_from("<8I", r, bindings_at + 32 * i)
        if kind == 0:
            registers[text(name)] = register
    for i in range(buffers):
        name, count, variables_at, _, _, _ = struct.unpack_from("<6I", r, buffers_at + 24 * i)
        for j in range(count):
            variable, offset, size, flags = struct.unpack_from("<4I", r, variables_at + 24 * j)
            if flags & 2:
                out[text(variable)] = (registers.get(text(name)), offset, size)
    return out


def check_camera_places(files):
    """Every vertex shader's camera matrices where the compiler turns them, and nothing else there."""
    places = {**TO_CLIP, **FROM_CLIP}
    wrong, shaders = [], 0
    for f in files:
        if not f.stem.startswith("vs_"):
            continue
        shaders += 1
        names = constant_names(f.read_bytes())
        for name, (cb, offset, size) in names.items():
            at = next((n for n, (c, row) in places.items() if c == cb and offset < (row + 4) * 16 and offset + size > row * 16), None)
            if at != name and (at is not None or name in places):
                wrong.append(f"{f.stem}: {name} at cb{cb} byte {offset}")
        if not names.keys() & TO_CLIP.keys():
            wrong.append(f"{f.stem}: no matrix to clip space")
    print(f"{shaders} vertex shaders: {len(wrong)} with a camera matrix out of place")
    for line in wrong[:20]:
        print(line)
    return wrong


def expected(shader, constants, inputs, textures, function_error=0.0, arithmetic_error=0.0):
    """(values [32, 4] float32 as the runner lays them out, compare mask [32, 4] bool)."""
    values = np.zeros((32, 4), dtype=np.float32)
    mask = np.zeros((32, 4), dtype=bool)
    consts = {r: constants[r] for r in shader.constant_buffers}
    tex = {r: textures[r] for r in shader.textures}
    if shader.stage == "ps":
        ins = {}
        for reg, decl in shader.input_decls.items():
            if decl["position"]:
                ins[reg] = np.array([[x + 0.5, y + 0.5, 0.5, 2.0] for y in (0, 1) for x in (0, 1)], dtype=np.float32)
            else:
                ins[reg] = np.tile(inputs[reg], (4, 1))
        run = sm4.Interpreter(shader, 4, function_error, arithmetic_error).run(ins, consts, tex)
        for reg, out in run.outputs.items():
            for pixel in range(4):
                row = reg * 4 + pixel
                if run.discarded[pixel]:
                    values[row] = SENTINEL
                    mask[row] = True
                else:
                    values[row] = out[pixel].view(np.float32)
                    mask[row] = [bool(run.written[reg] >> c & 1) for c in range(4)]
    else:
        types = {e["register"]: e["component_type"] for e in shader.inputs}
        ins = {}
        for reg in shader.input_decls:
            raw = inputs[reg].reshape(1, 4)
            ins[reg] = raw if types.get(reg, 3) == 3 else raw.view(np.uint32)  # integer attributes: the same bits
        run = sm4.Interpreter(shader, 1, function_error, arithmetic_error).run(ins, consts, tex)
        for reg, out in run.outputs.items():
            row = 0 if shader.output_decls[reg]["position"] else 1 + reg
            values[row] = out[0].view(np.float32)
            mask[row] = [bool(run.written[reg] >> c & 1) for c in range(4)]
    return values, mask


def agree(got, want, low, high):
    """The device's component against the exact reference value and the span of the perturbed runs."""
    if got.view(np.uint32) == want.view(np.uint32):
        return True
    # bit patterns that are not ordinary floats (integers, masks, denormals) must match exactly
    if abs(float(want)) < 1e-30 and want.view(np.uint32) != 0 or abs(float(got)) < 1e-30 and got.view(np.uint32) != 0:
        return False
    if not np.isfinite(got):
        return False
    span = float(high) - float(low)
    slack = MARGIN * span + max(ABS, REL * abs(float(want)))
    return float(low) - slack <= float(got) <= float(high) + slack


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dxbc", type=Path)
    ap.add_argument("--work", type=Path, default=ROOT / "build" / "vulkan-shaders")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--seeds", type=int, default=4)
    ap.add_argument("--only", default="", help="comma-separated shader file stems")
    args = ap.parse_args()
    build(args.work)
    files = sorted(args.dxbc.glob("*.dxbc"))
    if args.only:
        files = [f for f in files if f.stem in args.only.split(",")]
    if args.limit:
        files = files[:args.limit]
    if not files:
        sys.exit("no shaders")

    misplaced = check_camera_places(files)

    # 1. compile and validate
    spv = args.work / "spv"
    spv.mkdir(exist_ok=True)
    failures = []
    variants = []
    for i in range(0, len(files), 500):
        r = subprocess.run([args.work / "dxbc_spirv_tool", spv, *files[i:i + 500]], capture_output=True, text=True)
        failures += [line for line in r.stdout.splitlines() if line.startswith("error")]
        if r.returncode and not failures:
            sys.exit(f"shader compiler failed: {r.stderr[-500:]}")
        variants += [spv / (line[6:] + ".spv.model") for line in r.stdout.splitlines() if line.startswith("model ")]
    for line in failures[:20]:
        print(line)
    invalid = 0
    modules = [spv / (f.stem + ".spv") for f in files] + variants
    print(f"Validating {len(variants)} additional static model vertex variants", flush=True)
    for i in range(0, len(modules), 64):
        batch = modules[i:i + 64]
        procs = [(m, subprocess.Popen(["spirv-val", "--target-env", "vulkan1.3", m], stderr=subprocess.PIPE, text=True))
                 for m in batch]
        for m, p in procs:
            err = p.communicate()[1]
            if p.returncode:
                invalid += 1
                if invalid <= 10:
                    print(f"invalid {m.name}: {err.splitlines()[0] if err else ''}")
    print(f"{len(files)} shaders: {len(failures)} not compiled, {invalid} invalid SPIR-V")

    # 2. run on the device and in the interpreter
    shaders, undecided = {}, []
    for f in files:
        try:
            shaders[f] = sm4.Shader(f.read_bytes())
        except sm4.Unsupported as e:
            undecided.append((f.name, f"decode: {e}"))
    cases = []
    with open(args.work / "cases.bin", "wb") as out:
        out.write(struct.pack("<II", 0x43533654, len(shaders) * args.seeds))
        for seed in range(args.seeds):
            for f in shaders:
                # per shader and run, so a shader's inputs don't depend on which others are tested
                rng = np.random.default_rng([seed, int(f.stem.split("_")[1], 16)])
                constants, inputs, textures = make_inputs(rng, seed)
                path = str(f.resolve()).encode()
                camera = make_camera(rng, seed)
                out.write(struct.pack("<I", len(path)) + path + constants.tobytes() + inputs.tobytes() + textures.tobytes()
                          + camera.tobytes())
                if shaders[f].stage == "vs":
                    constants = turned_constants(constants, camera)
                cases.append((f, constants, inputs, textures))
    r = subprocess.run([args.work / "shader_runner", args.work / "cases.bin", args.work / "results.bin", args.work / "passthrough.spv"],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-2000:])
        sys.exit("shader_runner failed")
    results = np.frombuffer((args.work / "results.bin").read_bytes(), dtype=np.dtype([("status", "<u4"), ("values", "<f4", (32, 4))]))
    mismatched, not_run, compared, skipped, written, covered, undefined = {}, 0, 0, 0, {}, {}, {}
    for (f, constants, inputs, textures), res in zip(cases, results):
        if res["status"]:
            not_run += 1
            continue
        try:
            want, mask = expected(shaders[f], constants, inputs, textures)
            up, _ = expected(shaders[f], constants, inputs, textures, FUNCTION_ERROR, ARITHMETIC_ERROR)
            down, _ = expected(shaders[f], constants, inputs, textures, -FUNCTION_ERROR, -ARITHMETIC_ERROR)
        except sm4.Unsupported as e:
            undecided.append((f.name, str(e)))
            continue
        got = res["values"]
        with np.errstate(all="ignore"):
            low, high = np.minimum(np.minimum(want, up), down), np.maximum(np.maximum(want, up), down)
            defined = np.isfinite(want) & np.isfinite(up) & np.isfinite(down)
            conditioned = (high - low) <= ILL_CONDITIONED * np.maximum(np.abs(want), 1e-3)
        finite = mask & defined & conditioned
        skipped += int(mask.sum() - finite.sum())
        for row, c in zip(*np.nonzero(mask & ~defined)):
            undefined.setdefault(f.name, set()).add((row // (4 if shaders[f].stage == "ps" else 1) if shaders[f].stage == "ps" else row, c))
        lanes = 4 if shaders[f].stage == "ps" else 1
        for row, c in zip(*np.nonzero(mask)):
            written.setdefault(f.name, set()).add((row // lanes if lanes == 4 else row, c))
        for row, c in zip(*np.nonzero(finite)):
            covered.setdefault(f.name, set()).add((row // lanes if lanes == 4 else row, c))
        mask = finite
        bad = [(row, c) for row, c in zip(*np.nonzero(mask)) if not agree(got[row, c], want[row, c], low[row, c], high[row, c])]
        if bad:
            # A disagreement counts only where the reference is stable: noise functions (frac(sin(x) * 42178) < k)
            # flip on an error far below what the span above shows. Push the same results a hundred times harder; a
            # component that moves then is ill-conditioned on these inputs and is skipped, not compared.
            far = [expected(shaders[f], constants, inputs, textures, sign * 100 * FUNCTION_ERROR, sign * 100 * ARITHMETIC_ERROR)[0]
                   for sign in (1, -1)]
            with np.errstate(all="ignore"):
                moved = np.maximum(np.abs(far[0] - want), np.abs(far[1] - want))
                unstable = ~(moved <= ILL_CONDITIONED * np.maximum(np.abs(want), 1e-3))
            for row, c in [b for b in bad if unstable[b]]:
                mask[row, c] = False
                covered[f.name].discard((row // lanes if lanes == 4 else row, c))
                skipped += 1
            bad = [b for b in bad if not unstable[b]]
            recovered = {(row // lanes if lanes == 4 else row, c) for row, c in zip(*np.nonzero(mask))}
            covered[f.name] |= recovered
        compared += int(mask.sum())
        if bad and f.name not in mismatched:
            row, c = bad[0]
            mismatched[f.name] = f"{len(bad)} components, first [{row}][{c}]: device {got[row, c]!r} reference {want[row, c]!r}"
    for name in sorted(written):
        missing = written[name] - covered.get(name, set())
        if missing:
            nan = len(missing & undefined.get(name, set()))
            undecided.append((name, f"{len(missing)} written output components skipped in every run "
                                    f"({nan} with an undefined reference value, {len(missing) - nan} unstable)"))
    # Shaders known to stay undecided: hash-noise generators and the like, whose value on random inputs is undefined
    # or unstable by construction (tests/vulkan/undecided.txt). Anything else undecided fails.
    known = {line.split()[0] for line in (ROOT / "tests" / "vulkan" / "undecided.txt").read_text().splitlines()
             if line.strip() and not line.startswith("#")}
    expected_undecided = [(n, why) for n, why in undecided if Path(n).stem in known]
    undecided = [(n, why) for n, why in undecided if Path(n).stem not in known]
    if not args.only and not args.limit:
        for name in sorted(known - {Path(n).stem for n, _ in expected_undecided}):
            print(f"note: {name} is listed in undecided.txt but was decided")
    (args.work / "undecided.txt").write_text("".join(f"{Path(n).stem}  {why}\n" for n, why in sorted(set(undecided + expected_undecided))))
    for name, why in list(mismatched.items())[:25]:
        print(f"mismatch {name}: {why}")
    for name, why in undecided[:10]:
        print(f"undecided {name}: {why}")
    print(f"{len(cases)} runs ({args.seeds} per shader): {not_run} not run, {len(mismatched)} shaders disagree, "
          f"{len({n for n, _ in undecided})} undecided ({len({n for n, _ in expected_undecided})} more listed in undecided.txt), {compared} components compared, {skipped} skipped (reference undefined or ill-conditioned on those inputs)")
    sys.exit(1 if misplaced or failures or invalid or not_run or mismatched or undecided else 0)


if __name__ == "__main__":
    main()
