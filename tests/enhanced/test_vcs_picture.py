"""P0106 (B0102, B0104): the Atari emulator without a picture to show itself in (Store MP, Direct3D build)."""
import struct

import faithful_cases as fc
import test_r_state as rs
from test_video_textures import MAPPED, failing, play, written

BUILDS = ["t6mp_msstore"]
PATCH = "P0106"
MACHINE = 0x1441FBF90
SOUND = 0x140D240F8  # the mixer's emulator callback


def check_vcs_the_rest_is_the_original(ctx):
    assert fc.same(ctx, rs, "VCS_Start") > 30
    # all but the input whose rows aren't the texture's pitch and the failed Map
    inputs = fc.case(rs, "VCS_Frame")["inputs"]
    other = {}
    for i, inp in enumerate(inputs):
        try:
            other[i] = fc.same(ctx, rs, "VCS_Frame", lambda k, _: k != i)
        except AssertionError:
            other[i] = 0
    assert [i for i, n in other.items() if not n] == [35, 37], other


def check_vcs_without_an_image(ctx):
    rom = rs.VCS_ROM + 0x20
    cases = [([1, rom, 1], rs.vcs_start_setup(semantics=(2, 5))), ([1, rom, 1], rs.vcs_start_setup(semantics=())),
             ([1, rom, 1], rs.vcs_start_setup(image3d=False)),
             ([1, rom, 0], failing(rs.vcs_start_setup(desc=(0, 160, 210)), 5)),
             ([1, rom, 0], failing(rs.vcs_start_setup(desc=(0, 160, 210)), 7))]
    for args, setup in cases:
        got = play(ctx, "VCS_Start", args, setup)
        assert written(got, MACHINE, 8) == [b"\0"] * 8  # stopped, so VCS_Frame and the sound callback do nothing
        assert written(got, SOUND, 1) == [b""]
    got = play(ctx, "VCS_Start", [1, rom, 0], rs.vcs_start_setup())
    assert written(got, SOUND, 1) != [b""]


def check_vcs_rows_and_map(ctx):
    pixels = [bytes([(i * 3 + 1) & 0xFF]) for i in range(60)]
    got = play(ctx, "VCS_Frame", [], rs.vcs_frame_setup(width=3, height=5, pitch=64))
    for row in range(5):
        assert written(got, MAPPED + 64 * row, 12) == pixels[12 * row:12 * row + 12], row
    got = play(ctx, "VCS_Frame", [], rs.vcs_frame_setup(map_hr=-1))
    before = [bytes([(i * 29 + 3) & 0xFF]) for i in range(0x40)]
    assert [w or b for w, b in zip(written(got, MAPPED, 0x40), before)] == before


CHECKS = [check_vcs_the_rest_is_the_original, check_vcs_without_an_image, check_vcs_rows_and_map]
