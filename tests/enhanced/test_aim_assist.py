"""P0088: AimAssist_UpdateMouseInput always defines the melee-charge output (B0016).

The Store inlines AimAssist_UpdateMouseInput into CL_MouseMove, and the enhanced CL_MouseMove that replaces the
Store function calls the (overridden) AimAssist_UpdateMouseInput as a real function. The faithful function leaves
meleeChargeYaw/meleeChargeEnt/meleeChargeDist to AimAssist_ApplyAutoMelee, which it skips when aim assist isn't
initialized for the client or the weapon is low-ready/crawl (weaponstate 0x38-0x3A); CL_MouseMove's SetMeleeChargeCmd
then sends whatever was in the (uninitialised) output. The override writes the "no charge" default
(meleeChargeEnt 0x3FF, meleeChargeDist 0, meleeChargeYaw 0) before either skip, so the output is never stale.

The output buffer is pre-filled with 0x41 garbage; the check is that the melee fields come back as the sentinel (not
the garbage) whenever ApplyAutoMelee is skipped, and that pitch/yaw always pass through from the input.
"""
import struct

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0088"
NAME = "AimAssist_UpdateMouseInput"

AA_GLOB = {"t6mp_msstore": 0x142C64990, "t6zm_msstore": 0x142C62A10}  # aaGlobArray[0]
WS_SKIP = (0x38, 0x39, 0x3A)      # low-ready loop, low-ready drop, crawl in
WS_MELEE = (0, 0x2C, 0x37, 0x3B)  # states where ApplyAutoMelee runs
ENT_NONE = 0x3FF


def aim_input(pitch, yaw, bits=(0x12345678, 0x9ABCDEF0)):
    # x64 AimInput (0x40): 9 floats, button_bits (2 u32), localClientNum=0, ps=0, adsFrac=0
    return struct.pack("<9f2IiQf4x", 0.016, pitch, 0.0, 0.0, yaw, 0.0, 0.0, 0.0, 0.0, bits[0], bits[1], 0, 0, 0.0)


def glob(build, initialized, weaponstate):
    base = AA_GLOB[build]

    def setup(m):
        m.u32(base + 0x48, weaponstate & 0xFFFFFFFF)  # ps.weaponstate
        m.write(base + 0x6C, bytes([initialized]))     # initialized
        m.write(base + 0x12B0, b"\xAA" * 8)            # prev_button_bits (written by the real path)
    return setup


def melee_fields(out):
    pitch, yaw, meleeYaw = struct.unpack_from("<3f", out, 0)
    ent = struct.unpack_from("<H", out, 0xC)[0]
    dist = out[0xE]
    return pitch, yaw, meleeYaw, ent, dist


def run(ctx, initialized, weaponstate, melee_called):
    va = ctx.enhanced(NAME)
    calls = []
    fakes = {"AimAssist_UpdateTweakables": lambda mu: None, "AimAssist_UpdateAdsLerp": lambda mu: None,
             "AimAssist_ApplyAutoMelee": lambda mu: calls.append("melee"), "Assert_MyHandler": lambda mu: 1}
    observe = {"AimAssist_UpdateTweakables": "q", "AimAssist_UpdateAdsLerp": "", "AimAssist_ApplyAutoMelee": "qq",
               "Assert_MyHandler": "siiss"}
    pitch_in, yaw_in = 12.5, -170.25
    ret = ctx.m.call(va, [aim_input(pitch_in, yaw_in), b"\x41" * 16], "void",
                     glob(ctx.build, initialized, weaponstate), ctx.hooks(fakes), ctx.hooks(observe))
    out = ret[1][1]  # the output buffer after the call
    pitch, yaw, meleeYaw, ent, dist = melee_fields(out)
    assert abs(pitch - pitch_in) < 1e-3 and abs(yaw - yaw_in) < 1e-3, f"pitch/yaw not passed through: {pitch} {yaw}"
    assert ent == ENT_NONE and dist == 0 and meleeYaw == 0.0, \
        f"melee output not the 'none' default (init={initialized} ws={weaponstate:#x}): ent={ent:#x} dist={dist}"
    melee_ran = bool(calls)
    assert melee_ran == melee_called, \
        f"ApplyAutoMelee {'ran' if melee_ran else 'skipped'}, expected {'ran' if melee_called else 'skipped'}"


def check_not_initialized_defines_melee(ctx):
    # aim assist not initialized: the function returns early, but the melee output is now defined, not garbage
    for ws in (0,) + WS_SKIP + WS_MELEE:
        run(ctx, initialized=0, weaponstate=ws, melee_called=False)


def check_lowready_states_define_melee(ctx):
    # initialized, but a low-ready/crawl weapon state skips ApplyAutoMelee: the melee output is still defined
    for ws in WS_SKIP:
        run(ctx, initialized=1, weaponstate=ws, melee_called=False)


def check_melee_states_still_run_applyautomelee(ctx):
    # initialized and a normal weapon state: ApplyAutoMelee still runs (and the default is set before it)
    for ws in WS_MELEE:
        run(ctx, initialized=1, weaponstate=ws, melee_called=True)


CHECKS = [check_not_initialized_defines_melee, check_lowready_states_define_melee,
          check_melee_states_still_run_applyautomelee]
