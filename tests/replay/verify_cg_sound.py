"""Client origin selection and playback dispatch on Store MP, Zombies and Campaign."""
import ctypes as ct
import random
import shutil

import replay

# CG_PlaySound, CG_PlaySoundWithHandle, cg_entitiesArray, store_world, and callees in hook order.
BUILDS = {
    "t6mp_msstore": (0x15E6D0, 0x15E870, 0xE4F8E0, 0x28383F8, 0x15E5E0, 0x56C8F0, 0x56CD10, 0xA9960, 0x39AEB0),
    "t6zm_msstore": (0x161850, 0x1619F0, 0xE4D960, 0x2836478, 0x161760, 0x56DC50, 0x56E070, 0xA9960, 0x39B150),
    "t6sp_msstore": (0x15A6B0, 0x15A820, 0x1E032A8, 0x23811F8, 0x15A5D0, 0x4F6B30, 0x4F6F90),
}
FUNCTIONS = [(build, f"{0x140000000 + offsets[i]:X}", name)
             for build, offsets in BUILDS.items() for i, name in enumerate(("CG_PlaySound", "CG_PlaySoundWithHandle"))]
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}


def sound_defines(build):
    defines = ["T6_STORE"]
    if not shutil.which("clang++"):
        # GCC cannot parse the MS declarations or the Clang-only thread attribute in bg_animation_store.h.
        defines += ["__int64=long long", "__declspec(x)=", "require_constant_initialization=unused"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    return defines


def main(exe, build=None):
    build = build or exe.stem
    play, playback, entities, world, *callees = BUILDS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("cg_sound_probe.cpp", tmp, ["cgame/cg_sound_store.cpp"], defines=sound_defines(build))
        for rva, name in zip(callees, ("handle", "play", "playback", "dedicated", "error")):
            replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        lib.setup(ct.c_void_p(mem.addr + entities), ct.c_void_p(mem.addr + world))
        rnd = random.Random(0x4B5DB0)
        for with_handle, entry in enumerate((play, playback)):
            for i in range(512):
                flags = i & 7  # explicit origin, dedicated-server guard, notify
                alias = (0, 1, 0xFFFFFFFF, 0x89012345)[i >> 3 & 3]
                solid = (0, 0xFFFFFF, 0xFFFFFE, -1)[i >> 5 & 3]
                ent = rnd.choice((0, 1, 17, 1022))
                model = rnd.randrange(4)
                values = (ct.c_float * 12)(*(rnd.uniform(-1e4, 1e4) for _ in range(12)))
                volume = ct.c_float(rnd.choice((-0.0, 1.0, 0.625, -4.25)))
                if lib.compare(ct.c_void_p(mem.addr + entry), with_handle, ent, solid, model, flags, ct.c_uint(alias),
                               rnd.choice((-123, 0, 12345)), volume, values):
                    raise AssertionError(f"{build} {entry:X} case {i}: {flags=} {alias=} {solid=} {ent=} {model=}")
