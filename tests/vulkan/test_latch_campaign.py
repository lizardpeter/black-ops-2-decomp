#!/usr/bin/env python3
"""The late latch (P0165) in the campaign's Vulkan build: whose eyes the scene is seen through.

    python3 tests/vulkan/test_latch_campaign.py

CameraLatch_BeginScene latches a scene seen along the player's own view angles and leaves any other alone. It reads the
angles from the campaign's clientActive_t, which isn't Store MP's (test_latch_scene.py has the arithmetic, on MP and ZM).
Where they are is taken from the campaign's own code: 1400DED60 sets the view angles (0x1CC0) to the predicted player
state's (0x9C430) less its delta angles (0x9C328; the state starts at 0x9C290, so 0x98), and CL_MouseMove's player state
is at 0xB8.
"""
import math
import random
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
for part in ("tests/enhanced", "tests/differential", "tools"):
    sys.path.insert(0, str(ROOT / part))

import pefile  # noqa: E402
import symbols  # noqa: E402
from harness import OBJECTS, Image, Machine, original_exe  # noqa: E402
from unicorn import x86_const as x86  # noqa: E402

BUILD = "t6sp_msstore"
VIEWANGLES, DELTA_ANGLES = 0x1CC0, 0xB8 + 0x98
VIEW_PARMS_AT, AXIS, TAG = 0xDC000, 0x110, 0x4843544C


def check_original_layout():
    """The instructions the offsets come from."""
    code = pefile.PE(str(original_exe(BUILD)), fast_load=True).get_data(0xDEE06, 0x30)
    want = (b"\xf3\x0f\x5c\x8a" + struct.pack("<I", 0x9C32C) + b"\xf3\x0f\x5c\x82" + struct.pack("<I", 0x9C330) +
            b"\xf3\x0f\x5c\x92" + struct.pack("<I", 0x9C328) + b"\xf3\x0f\x11\x88" + struct.pack("<I", VIEWANGLES + 4) +
            b"\xf3\x0f\x11\x80" + struct.pack("<I", VIEWANGLES + 8) + b"\xf3\x0f\x11\x90" + struct.pack("<I", VIEWANGLES))
    assert code == want, code.hex()


def main():
    out = ROOT / "build" / BUILD / "enhanced-vulkan"
    recon = Image(out / "recon.dll")
    m = Machine(Image(original_exe(BUILD)), recon)
    check_original_layout()
    where = {}
    for line in (out / "recon.map").read_text().splitlines():
        hit = re.match(r"^\s*\w+:\w+\s+(\S+)\s+([0-9a-fA-F]{16})\s", line)
        if hit:
            where[hit.group(1)] = int(hit.group(2), 16)
    data = lambda name: next(va for s, va in where.items() if s == name or s.startswith(f"?{name}@"))
    begin = next(va for e, va in recon.exports.items() if symbols.scoped_name(e) == "CameraLatch_BeginScene")
    game = lambda name: symbols.resolve(BUILD, name)[0]

    def crt(function):
        def call(mu):
            x = struct.unpack("<f", struct.pack("<I", mu.reg_read(x86.UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
            mu.reg_write(x86.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", function(x)))[0])
        return call
    for name, function in (("sinf", math.sin), ("cosf", math.cos), ("asinf", math.asin)):
        m.on_import(f"api-ms-win-crt-math-l1-1-0.dll!{name}", crt(function), 0)
    CLIENT, DVAR, VIEW = OBJECTS, OBJECTS + 0x4C000, OBJECTS + 0x4B100

    # Exercise the actual enhanced campaign gate against the Store globals. The
    # campaign does not use MP's migration fields or cl_fixedMovement.
    gate = next(va for e, va in recon.exports.items() if symbols.scoped_name(e) == "Com_CanDrawSubframe")
    for blocked in (None, "disabled", "loading", "renderer", "error", "remote", "server"):
        def setup_gate(w):
            for slot, ptr, on in ((data("com_submillisecondFrames"), DVAR, blocked != "disabled"),
                                  (game("sv_running"), DVAR + 0x80, blocked != "server")):
                w.write(slot, struct.pack("<Q", ptr))
                w.write(ptr + 0x18, struct.pack("<i", 1))
                w.write(ptr + 0x20, struct.pack("<i", int(on)))
            for name, value in (("store_140E61798", 8 if blocked == "loading" else 10),
                                ("campaign_rendererStarted", blocked != "renderer"),
                                ("campaign_errorEntered", blocked == "error"),
                                ("campaign_updateNesting", blocked == "remote")):
                w.write(game(name), struct.pack("<i", int(value)))

        result = m.call(gate, [], "uint64", setup_gate, {}, {})[0]
        assert isinstance(result, int) and (result & 255) == int(blocked is None), (blocked, result)

    def marked(looking, angles, delta, mode=1):
        """The mode BeginScene marks a view looking along `looking` with, for a player at angles + delta."""
        pitch, yaw = map(math.radians, looking)
        sp, cp, sy, cy = math.sin(pitch), math.cos(pitch), math.sin(yaw), math.cos(yaw)
        view = bytearray(0x150)
        struct.pack_into("<16f", view, 64, 0.8, 0, 0, 0, 0, 1.4, 0, 0, 0, 0, 0, 1, 0, 0, 4.0, 0)  # projectionMatrix
        struct.pack_into("<9f", view, AXIS, cp * cy, cp * sy, -sp, -sy, cy, 0, sp * cy, sp * sy, cp)

        def setup(w):
            w.write(VIEW, bytes(view))
            w.write(game("frontEndDataOut"), struct.pack("<Q", VIEW - VIEW_PARMS_AT))
            w.write(data("s_mouse"), struct.pack("<BBxxiifff", 1, 1, 0, 0, -0.0002, 0.0002, 0.01))
            w.write(data("s_scenes"), bytes(4 * 72))
            w.write(data("g_renderer"), struct.pack("<Q", OBJECTS))  # anything mapped: only the GPU mode uses it
            w.write(data("r_lateLatch"), struct.pack("<Q", DVAR))
            w.write(DVAR + 0x18, struct.pack("<i", 6))
            w.write(DVAR + 0x20, struct.pack("<i", mode))
            w.write(game("s_hiResShot"), b"\0")
            w.write(game("cl_maxLocalClients"), struct.pack("<i", 1))
            w.write(game("clients"), struct.pack("<Q", CLIENT))
            w.write(CLIENT + VIEWANGLES, struct.pack("<ff", *angles))
            w.write(CLIENT + DELTA_ANGLES, struct.pack("<ff", *delta))
        got = m.call(begin, [VIEW], "uint64", setup, {}, {})
        assert not isinstance(got[0], str), got[0]
        raw = b"".join(got[2].get(VIEW + i, bytes(view[i:i + 1])) for i in range(0x144, 0x14C))
        tag, how = struct.unpack("<II", raw)
        return how if tag == TAG else None

    rng = random.Random(289)
    for _ in range(200):
        look = (rng.uniform(-70, 70), rng.uniform(-180, 180))
        delta = (rng.uniform(-30, 30), rng.uniform(-180, 180))
        angles = (look[0] - delta[0], look[1] - delta[1])
        assert marked(look, angles, delta) == 1, ("the player's view isn't latched", look, delta)
        assert marked(look, angles, delta, 0) == 0
        assert marked(look, (angles[0], angles[1] + rng.choice([-1, 1]) * rng.uniform(60, 180)), delta) == 0
    print("PASS: 200 views latched for the player's eyes, and only for them")


if __name__ == "__main__":
    main()
