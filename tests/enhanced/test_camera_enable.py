"""P0053 (B0098): WebM_camera_Enable returns true once the camera runs and its image is set up (Store MP, Direct3D).

On every input of tests/differential/test_r_state.py's WebM_camera_Enable case (no camera, no devices, no or a
missing material, a placeholder image, devices switched while running or not, the graph refusing to run, the media
type failing or not VIDEOINFO, the texture kept or remade), the original and the enhanced build make the same writes
and the same calls. The original returns false every time; the enhanced build returns true exactly when the call got
to the end: when it set webm_cameraImage.
"""
import struct

import test_r_state as rs

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machine is the MP build's
PATCH = "P0053"
NAME = "WebM_camera_Enable"
CAMERA_IMAGE = 0x1441FC9F8  # webm_cameraImage


def case():
    return next(c for c in rs.CASES if c["name"] == NAME)


def check_true_when_the_camera_is_on(ctx):
    c = case()
    ctx.imports(c["imports"])
    fakes = ctx.hooks(c["fakes"])
    on = 0
    for i, inp in enumerate(c["inputs"]):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "bool", inp["setup"], fakes, {})
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "bool", inp["setup"], fakes, {})
        assert not isinstance(want[0], str) and not isinstance(got[0], str), (i, want[0], got[0])
        assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), i
        assert got[3] == want[3], i
        assert not want[0], i
        reached_end = all(CAMERA_IMAGE + k in want[2] for k in range(8))
        assert bool(got[0]) == reached_end, (i, got[0], reached_end)
        on += reached_end
    assert on > 0 and on < len(c["inputs"]), on


CHECKS = [check_true_when_the_camera_is_on]
