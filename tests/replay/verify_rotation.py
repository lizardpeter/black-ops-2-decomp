"""Store MP's axis conversions and skinning matrices, compared bit for bit with the original."""
import ctypes as C
import sys

import replay

FUNCTIONS = [("t6mp_msstore", va, name) for va, name in (
    ("140464D00", "AnglesToAxis"), ("140462D70", "AxisToAngles"), ("140463190", "AxisToQuat"),
    ("140241470", "Store_QuatToSkinMatrix"), ("1402415D0", "Store_QuatToInverseSkinMatrix"),
    ("140778D90", "Store_ComposeSkinMatrix"))]


def main(exe):
    with replay.tempdir() as tmp, replay.map_image(exe) as mem:
        lib = replay.build("rotation_probe.cpp", tmp, ["universal/com_math.cpp", "universal/com_rotation_store.cpp",
                                                      "gfx_d3d/r_model_skin_store.cpp"])
        replay.set_pointer(mem, 0x8A7F60, C.cast(lib.HostAtan, C.c_void_p).value)
        lib.RunRotation.argtypes = [C.c_void_p, C.c_uint]
        for seed in range(16384):
            failed = lib.RunRotation(replay.base_of(mem), seed)
            assert not failed, (seed, FUNCTIONS[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
