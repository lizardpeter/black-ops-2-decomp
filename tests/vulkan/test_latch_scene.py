#!/usr/bin/env python3
"""The late latch (P0165, docs/late-latch.md) in the game's own terms, on the Vulkan build's DLL in emulation.

    python3 tests/vulkan/test_latch_scene.py --build t6mp_msstore

What the latch promises: the camera it gives for mouse counts that arrive late is the camera the game itself would have had with
those counts in the frame. For random views, sensitivities, inversions and mouse movements:
- CL_MouseMove (the enhanced one) takes a frame's counts and says what more of them would do;
- the game's own R_SetViewParmsForScene makes the scene's view from the angles;
- CameraLatch_BeginScene takes that view and gives the parameters, and a wider view to cull with;
- the view-projection matrix turned by the latch for `d` more counts is the one R_SetViewParmsForScene makes from the angles
  CL_MouseMove gives when the frame has those counts too; and so is its inverse;
- every corner of the turned view is inside the view culled with.
And where the camera isn't the mouse's to turn (frozen, deployed, linked, a speed limit, strafing, a menu, a demo, a view that
isn't the player's, a projection that isn't the scene's, a view kept by r_lockPvs), it isn't marked and is culled as it is.
"""
import argparse
import ctypes
import math
import random
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
for part in ("tests/enhanced", "tests/differential", "tools"):
    sys.path.insert(0, str(ROOT / part))

SET_VIEW_PARMS = {"t6mp_msstore": 0x14070CD10, "t6zm_msstore": 0x14070A8C0}  # R_SetViewParmsForScene (not yet a named function)
VIEW_PARMS_AT, VIEW_PARMS_SIZE = 0xDC000, 0x150    # GfxBackEndData::viewParms
TAG = 0x4843544C


class Failure(Exception):
    pass


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--build", default="t6mp_msstore")
    p.add_argument("--count", type=int, default=150)
    build = p.parse_args().build
    count = p.parse_args().count
    import store_globals
    store_globals.BUILD = build
    from store_globals import at
    import run as differential
    import symbols
    from harness import OBJECTS, Image, Machine, original_exe
    import test_cl_input as tc
    import test_mouse as tm

    out = ROOT / "build" / build / "enhanced-vulkan"
    recon = Image(out / "recon.dll")
    m = Machine(Image(original_exe(build)), recon)

    class Context:
        pass
    ctx = Context()
    ctx.build, ctx.recon, ctx.m = build, recon, m
    ctx.hooks = lambda spec: differential.resolve_hooks(spec, build, m, recon)

    def enhanced(name):
        return next(va for e, va in recon.exports.items() if symbols.scoped_name(e) == name)
    where = {}
    for line in (out / "recon.map").read_text().splitlines():
        hit = re.match(r"^\s*\w+:\w+\s+(\S+)\s+([0-9a-fA-F]{16})\s", line)
        if hit:
            where[hit.group(1)] = int(hit.group(2), 16)

    def data(name):
        """A variable of the DLL by its plain name, in an unnamed namespace or not."""
        return next(va for s, va in where.items() if s == name or s.startswith(f"?{name}@"))

    with tempfile.TemporaryDirectory() as tmp:
        lib = Path(tmp) / "latch.so"
        subprocess.run(["clang++", "-std=c++17", "-O1", "-ffp-contract=off", "-shared", "-fPIC", f"-I{ROOT / 'enhanced/include'}",
                        ROOT / "tests/vulkan/camera_latch_lib.cpp", "-o", lib], check=True)
        latch = ctypes.CDLL(str(lib))

    fakes, observe = tm.mouse_hooks(ctx)
    from unicorn import x86_const as x86

    def crt(function):
        def call(mu):
            x = struct.unpack("<f", struct.pack("<I", mu.reg_read(x86.UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
            mu.reg_write(x86.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", function(x)))[0])
        return call
    for name, function in (("sinf", math.sin), ("cosf", math.cos), ("asinf", math.asin)):
        m.on_import(f"api-ms-win-crt-math-l1-1-0.dll!{name}", crt(function), 0)
    REFDEF, VIEW = OBJECTS + 0x4A000, OBJECTS + 0x4B100
    LATCH_DVAR = OBJECTS + 0x4C000
    RECENTER = at(0x1421E4510) + 0x28
    FRONT_END = at(0x1427E7320)
    DELTA_ANGLES = tc.S_PS + 0x98
    taken, mouse_state = (data("s_takenX"), data("s_takenY")), data("s_mouse")

    def result(got, va, size, before=bytes(4096)):
        return b"".join(got[2].get(va + i, before[i:i + 1]) if isinstance(got[2].get(va + i, b""), bytes) else b"\0" for i in range(size))

    def mouse_move(angles, counts, dvars, sens, totals, client=None, globals_=None, kb=None, frame=16):
        """CL_MouseMove: the angles after it, and what it told the latch (s_mouse's bytes)."""
        tm.SENS["value"] = sens
        cl = {tc.S_VIEWANGLES: struct.pack("<ff", *angles), tc.S_FOV_SCALE: struct.pack("<f", 1.0),
              tc.S_MAX_YAW_SPEED: struct.pack("<f", 0.0), tc.S_MAX_PITCH_SPEED: struct.pack("<f", 0.0), **(client or {})}
        g = {tc.S_MOUSE_IN: struct.pack("<5i", counts[0], 0, counts[1], 0, 0), tc.S_CLIENT_GAME_STATES: struct.pack("<6i", 0, 0, 0, 0, 0, 1),
             tc.S_DEMO_STATE: 0, tc.S_AA_GLOB + 0x6C: struct.pack("<B", 0), RECENTER: 1, **(globals_ or {})}
        base = tc.setup(kb=kb or {tc.KB["MLOOK"]: tc.kbutton(active=False)}, client=cl, globals_=g, frame_msec=frame,
                        dvars={tc.M_FILTER: 0, tc.MOUSE_ACCEL: 0.0, tc.M_SIDE: 0.25, tc.M_YAW: 0.022, tc.M_PITCH: 0.022,
                               tc.M_FORWARD: 0.25, tc.FREELOOK: 1, **dvars}, sens=5.0, update_view=1)

        def setup(w):
            base(w)
            for va, v in zip(taken, totals):
                w.write(va, struct.pack("<q", v))
        cmd = bytes(0x3C)
        got = m.call(enhanced("CL_MouseMove"), [0, cmd, ("f", 16.0)], "void", setup, fakes, observe)
        if isinstance(got[0], str):
            raise Failure(got[0])
        after = struct.unpack("<ff", result(got, tc.CLIENTS + tc.S_VIEWANGLES, 8, struct.pack("<ff", *angles)))
        return after, result(got, mouse_state, 28)

    def axis_of(pitch, yaw):
        sp, cp, sy, cy = math.sin(math.radians(pitch)), math.cos(math.radians(pitch)), math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
        return [[cp * cy, cp * sy, -sp], [-sy, cy, 0.0], [sp * cy, sp * sy, cp]]  # forward, left, up (AngleVectors, no roll)

    def view_parms(angles, tan, origin):
        def setup(w):
            refdef = bytearray(0x80)
            struct.pack_into("<2f", refdef, 0x20, *tan)
            struct.pack_into("<3f", refdef, 0x34, *origin)
            struct.pack_into("<9f", refdef, 0x44, *sum(axis_of(*angles), []))
            struct.pack_into("<f", refdef, 0x70, 4.0)
            w.write(REFDEF, bytes(refdef))
            w.write(VIEW, bytes(VIEW_PARMS_SIZE))
        got = m.call(SET_VIEW_PARMS[build], [REFDEF, VIEW], "void", setup, {}, {})
        if isinstance(got[0], str):
            raise Failure(got[0])
        return result(got, VIEW, VIEW_PARMS_SIZE)

    def begin_scene(view, mouse, angles, delta=(0.0, 0.0), mode=1, inside=True, hires=0):
        """CameraLatch_BeginScene: the mode it marked, its parameters, the view it culls with."""
        front = VIEW - VIEW_PARMS_AT - (0 if inside else VIEW_PARMS_SIZE * 9)

        def setup(w):
            w.write(VIEW, view)
            w.write(FRONT_END, struct.pack("<Q", front))
            w.write(mouse_state, mouse)
            w.write(data("s_scenes"), bytes(4 * 72))
            w.write(data("g_renderer"), struct.pack("<Q", at(0x1427E7320)))  # anything mapped: only the GPU mode uses it
            w.write(data("r_lateLatch"), struct.pack("<Q", LATCH_DVAR))
            w.write(LATCH_DVAR, bytes(0x80))
            w.write(LATCH_DVAR + 0x18, struct.pack("<i", 6))  # DVAR_TYPE_INT
            w.write(LATCH_DVAR + 0x20, struct.pack("<i", mode))
            w.write(at_hires, struct.pack("<B", hires))
            tc.setup(client={tc.S_VIEWANGLES: struct.pack("<ff", *angles), DELTA_ANGLES: struct.pack("<ff", *delta)})(w)
        got = m.call(enhanced("CameraLatch_BeginScene"), [VIEW], "uint64", setup, {}, {})
        if isinstance(got[0], str):
            raise Failure(got[0])
        tag, marked = struct.unpack("<II", result(got, VIEW + 0x144, 8, view[0x144:]))
        params = result(got, data("s_scenes") + 8, 64)
        cull = view if got[0] == VIEW else result(got, got[0], VIEW_PARMS_SIZE)
        return (marked if tag == TAG else None), params, cull, got[0] == VIEW

    at_hires = symbols.resolve(build, "s_hiResShot")[0]
    matrix = lambda raw, i: np.frombuffer(raw, "<f4", 16, 64 * i).reshape(4, 4).astype(float)
    rng = random.Random(161)
    failed = 0

    def check(ok, what):
        nonlocal failed
        print(f"{'ok  ' if ok else 'FAIL'} {what}")
        failed += not ok

    worst = worst_inverse = worst_clip = 0.0
    outside = marked_all = turned = 0
    for i in range(count):
        sens = tm.F32(rng.uniform(0.2, 6.0))
        pitch_sign = rng.choice([0.022, 0.022, -0.022, 0.0])
        delta = (rng.uniform(-20, 20), rng.uniform(-180, 180))
        angles = (rng.uniform(-60, 60) - delta[0], rng.uniform(-180, 180))
        counts = (rng.randrange(-60, 60), rng.randrange(-60, 60))
        # no more than the culling allows for (1.5 degrees and twice the frame's turn)
        late = [rng.randrange(-200, 200) for _ in range(2)]
        allowed = 1.5 + 2 * max(abs(c) for c in counts) * sens * 0.0066
        late = [int(math.copysign(min(abs(c), allowed / (sens * 0.0066) - 1), c)) for c in late]
        totals = (rng.randrange(-2**33, 2**33), rng.randrange(-2**33, 2**33))
        tan = (rng.uniform(0.2, 1.6), 0.0)
        tan = (tan[0], tan[0] * 9 / 16)
        origin = [rng.uniform(-4000, 4000) for _ in range(3)]
        dvars = {tc.M_PITCH: pitch_sign}
        now, mouse = mouse_move(angles, counts, dvars, sens, totals)
        then, _ = mouse_move(angles, (counts[0] + late[0], counts[1] + late[1]), dvars, sens, totals)
        seen = lambda a: (a[0] + delta[0], a[1] + delta[1])
        view, want = view_parms(seen(now), tan, origin), view_parms(seen(then), tan, origin)
        mode, params, cull, same = begin_scene(view, mouse, now, delta)
        marked_all += mode == 1 and not same
        block = (ctypes.c_float * 32)()
        raw = ctypes.create_string_buffer(params, 64)
        low = lambda v: (v + 2**31) % 2**32 - 2**31
        latch.Matrices(raw, ctypes.c_int(low(totals[0] + late[0])), ctypes.c_int(low(totals[1] + late[1])), block)
        m32 = np.array(block, dtype=float).reshape(8, 4)
        clip, inverse = m32[:4].T, m32[4:]
        # view projection without the eye's position, which costs a float its precision far from the origin (the game's
        # shaders take positions relative to the eye)
        view_only = lambda p: np.vstack([matrix(p, 0)[:3], [0, 0, 0, 1]]) @ matrix(p, 1)
        a, b = view_only(view) @ clip, view_only(want)
        worst = max(worst, np.abs(a - b).max() / np.abs(b).max())
        worst_inverse = max(worst_inverse, np.abs(clip @ inverse - np.eye(4)).max())
        turned += np.abs(view_only(view) - b).max() > 1e-3
        # the turned view's corners, through the culled one
        for x in (-1, 1):
            for y in (-1, 1):
                ray = np.linalg.solve(view_only(want)[:3, [0, 1, 3]].T, [x, y, 1.0])
                c = np.append(ray, 0) @ view_only(cull)
                outside += not (c[3] > 0 and abs(c[0]) <= c[3] and abs(c[1]) <= c[3])
        wide = np.append(np.array([1.0, 2.0, 3.0]) + origin, 1) @ matrix(cull, 2)
        direct = np.append(np.array([1.0, 2.0, 3.0]), 1) @ view_only(cull)
        worst_clip = max(worst_clip, np.abs(wide - direct).max())
    check(marked_all == count and turned > count * 0.9, f"{count} views marked for the latch ({turned} turned by the late counts)")
    check(worst < 2e-5, f"the latched view is the one the game makes from the same counts (largest difference {worst:.1e})")
    check(worst_inverse < 1e-5, f"  and the inverse undoes it ({worst_inverse:.1e})")
    check(outside == 0, "every corner of the turned view is inside the view that was culled with")
    check(worst_clip < 0.05, f"  whose matrices agree with each other (off by {worst_clip:.3f} at most, 4000 units out)")

    # where it must keep its hands off
    quiet = dict(dvars={}, sens=1.5, totals=(0, 0))
    now, mouse = mouse_move((10.0, 20.0), (5, 5), **quiet)
    view = view_parms(now, (1.0, 0.5625), (0, 0, 0))
    check(begin_scene(view, mouse, now)[0] == 1, "the player's plain view is latched")
    cases = {
        "a frozen player": dict(client={tc.S_PS + tc.PS_PM_FLAGS: 0x800}),
        "a deployed weapon": dict(client={tc.S_PS + tc.PS_WEAPONSTATE: 0x2C}),
        "no movement allowed": dict(client={tc.S_PS + tc.PS_OTHER_FLAGS: 0x400}),
        "a locked view": dict(client={tc.S_PS + tc.PS_EFLAGS2: 0x40000}),
        "a linked player": dict(client={tc.S_PS + tc.PS_PM_TYPE: 1}),
        "an intermission": dict(client={tc.S_PS + tc.PS_PM_TYPE: 6}),
        "a yaw speed limit": dict(client={tc.S_MAX_YAW_SPEED: struct.pack("<f", 90.0)}),
        "a pitch speed limit": dict(client={tc.S_MAX_PITCH_SPEED: struct.pack("<f", 90.0)}),
        "a menu with the mouse": dict(globals_={RECENTER: 0}),
        "a demo": dict(globals_={tc.S_DEMO_STATE: 2}),
        "strafing with the mouse": dict(kb={tc.KB["STRAFE"]: tc.kbutton(active=True)}),
        "no free look": dict(dvars={tc.FREELOOK: 0}),
    }
    for what, change in cases.items():
        _, told = mouse_move((10.0, 20.0), (5, 5), **{**quiet, **change})
        mode, _, _, same = begin_scene(view, told, now)
        check(mode == 0 and same, f"{what}: not latched, culled as it is")
    later, held = mouse_move((10.0, 20.0), (5, 5), **quiet, frame=0)
    check(later == (10.0, 20.0) and held[0] == 1 and held[1:] == bytes(27), "a frame of 0 ms keeps what the last one said")
    for what, args in {"off": dict(mode=0), "a view r_lockPvs kept": dict(inside=False), "a screenshot's tile": dict(hires=1)}.items():
        mode, _, _, same = begin_scene(view, mouse, now, **args)
        check(mode == 0 and same, f"{what}: not latched")
    check(begin_scene(view, b"\0" + mouse[1:], now)[0] == 0, "a scene the mouse wasn't read for: not latched")
    check(begin_scene(view, mouse, (10.0, 60.0))[0] == 0, "another player's eyes: not latched")
    tilted = bytearray(view)
    struct.pack_into("<f", tilted, 64 + 4 * 8, 0.01)  # projection m[2][0]
    check(begin_scene(bytes(tilted), mouse, now)[0] == 0, "another projection: not latched")
    print("PASS" if not failed else f"{failed} FAILED")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
