"""Store 3x3 and 4x3 matrix operations and homogeneous point projection."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["MatrixMultiply", "MatrixVecMultiplyProject", "MatrixMultiplyEquals",
         "MatrixMultiply43", "MatrixInverse", "MatrixInverseOrthogonal43"]
RVAS = {
    "t6mp_msstore": [0x461740, 0x4618D0, 0x461A50, 0x461CB0, 0x461ED0, 0x462080],
    "t6zm_msstore": [0x462430, 0x4625C0, 0x462740, 0x4629A0, 0x462BC0, 0x462D70],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("store_matrix_probe.cpp", tmp, ["universal/com_matrix_store.cpp"], defines)
        lib.CompareMatrices.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 6)(*RVAS[build])
        for seed in range(32768):
            failed = lib.CompareMatrices(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
