"""P0208. Run the real Store and explicit-renderer BSP loops with recording draw callbacks."""
import os
from pathlib import Path
import subprocess
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0208"


def check_bsp_batches(ctx):
    root = Path(__file__).resolve().parents[2]
    host = root / "tests/enhanced/renderer_host"
    signature = "void R_DrawBspDrawSurfsLit("

    def body(path):
        source = (root / path).read_text()
        start = source.index(signature)
        return source[start:source.index("\n}", start) + 2]

    stock = body("src/gfx_d3d/r_draw_bsp_store.cpp").replace("R_DrawBspDrawSurfsLit", "OriginalBsp")
    enhanced = body("enhanced/gfx_vk/r_draw_bsp.cpp")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "bsp"
        (Path(tmp) / "loops.inc").write_text(stock + "\n" + enhanced + "\n")
        flags = {"t6sp_msstore": ["-DT6_STORE_SP"], "t6zm_msstore": ["-DT6_STORE_ZM"]}.get(ctx.build, [])
        subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-DT6_STORE",
                        "-fno-strict-aliasing", "-ffp-contract=off", *flags, "-I", root / "include",
                        "-I", host, "-I", tmp, host / "bsp.cpp", "-o", exe], check=True)
        subprocess.run([exe], check=True)


CHECKS = [check_bsp_batches]
