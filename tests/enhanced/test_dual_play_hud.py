"""P0192 (B0409): the field of view scale and the grenade icons stay as the player set them (Store MP and ZM;
enhanced/cgame_mp/cg_dual_play.cpp).

The exe's own function writes seven settings whichever way it is called. The enhanced one, called as the client game
starts (off, and never on), writes none; turned on it writes what the original writes for two players on one screen,
with the scale three quarters of the player's; turned off again it puts the player's back.
"""
import struct

from unicorn import x86_const as x86

from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0192"
ORIGINAL = {"t6mp_msstore": 0x140101410, "t6zm_msstore": 0x140103B80}
OWN = {"cg_hudGrenadeIconHeight": 20.0, "cg_hudGrenadeIconWidth": 21.0, "cg_hudGrenadeIconOffset": 60.0,
       "cg_hudGrenadePointerHeight": 10.0, "cg_hudGrenadePointerWidth": 22.0, "cg_fovScale": 1.4}
SHARED = {"cg_hudGrenadeIconHeight": 37.5, "cg_hudGrenadeIconWidth": 37.5, "cg_hudGrenadeIconOffset": 75.0,
          "cg_hudGrenadePointerHeight": 18.0, "cg_hudGrenadePointerWidth": 37.5, "cg_fovScale": 1.05}
PIVOT, OWN_PIVOT, SHARED_PIVOT = "cg_hudGrenadePointerPivot", (11.0, 26.0), (18.0, 40.5)
NAMES = [*OWN, PIVOT]


def close(a, b):
    return all(abs(x - y) < 1e-5 for x, y in zip(a, b))


def check_settings_kept(ctx):
    values = {name: (value, 0.0) for name, value in OWN.items()} | {PIVOT: OWN_PIVOT}
    memory = {}
    written = []

    def at(name):
        return OBJECTS + 0x100 * NAMES.index(name)

    def xmm(mu, reg):
        return struct.unpack("<f", mu.reg_read(reg).to_bytes(16, "little")[:4])[0]

    def find(mu):
        va, name = mu.reg_read(x86.UC_X86_REG_RCX), b""
        while (c := bytes(mu.mem_read(va + len(name), 1))) != b"\0":
            name += c
        mu.reg_write(x86.UC_X86_REG_RAX, at(name.decode()))

    def store(mu, pair):
        name = NAMES[(mu.reg_read(x86.UC_X86_REG_RCX) - OBJECTS) // 0x100]
        values[name] = pair
        written.append(name)

    hooks = ctx.hooks({
        "Dvar_FindVar": find,
        "Dvar_SetFloatFromSource": lambda mu: store(mu, (xmm(mu, x86.UC_X86_REG_XMM1), 0.0)),
        "Dvar_SetVec2": lambda mu: store(mu, (xmm(mu, x86.UC_X86_REG_XMM1), xmm(mu, x86.UC_X86_REG_XMM2)))})

    def turn(function, on):
        del written[:]

        def setup(w):
            for address, value in memory.items():
                w.write(address, value)
            for name in NAMES:
                w.write(at(name) + 0x20, struct.pack("<ff", *values[name]))
        got = ctx.m.call(function, [int(on)], "void", setup, hooks)
        assert not (isinstance(got[0], str) and got[0]), got[0]
        memory.update({a: v if isinstance(v, bytes) else bytes([v]) for a, v in got[2].items()})
        return list(written)

    enhanced = ctx.enhanced("CG_SetDualPlayHud")
    assert turn(enhanced, False) == [] and close(values["cg_fovScale"], (1.4, 0))
    for _ in range(2):
        assert sorted(turn(enhanced, True)) == sorted(NAMES)
        assert all(close(values[n], (v, 0)) for n, v in SHARED.items()) and close(values[PIVOT], SHARED_PIVOT), values
        assert turn(enhanced, True) == []
        assert sorted(turn(enhanced, False)) == sorted(NAMES)
        assert all(close(values[n], (v, 0)) for n, v in OWN.items()) and close(values[PIVOT], OWN_PIVOT), values


CHECKS = [check_settings_kept]
