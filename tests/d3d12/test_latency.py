#!/usr/bin/env python3
"""NVIDIA Reflex, AMD Anti-Lag 2 and Intel XeLL in the Direct3D 12 renderer (enhanced/gfx_dx12/dx_latency.cpp): the calls
each library gets, their order and their structures, against stand-ins for the three (tests/d3d12/latency/).

dx_latency.cpp is compiled as the game's build does it (clang, the repo's own Windows headers); the rest with mingw-w64.
Runs on Windows, or on Linux under Wine."""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import build_recon  # noqa: E402

HERE = ROOT / "tests" / "d3d12" / "latency"
GCC = "x86_64-w64-mingw32-g++"
FLAGS = ("--target=x86_64-pc-windows-msvc -fms-compatibility-version=19.29 -O2 -fno-exceptions -fms-extensions -ffreestanding "
         "-fno-builtin -Wall -Werror -std=c++17 -DT6_NO_ASSERTS -DT6_STORE -DT6_D3D12 -DT6_EXPLICIT -mno-stack-arg-probe").split()


def main():
    with tempfile.TemporaryDirectory() as folder:
        out = Path(folder)
        (out / "vendors").mkdir()
        includes = [f"-I{ROOT / 'include'}", f"-I{ROOT / 'enhanced' / 'include'}"]
        includes += [f"-isystem{p}" for p in (ROOT / "tools/recon/include", ROOT / "tools/recon/include/com", build_recon.d3d12_headers(out))]
        objects = []
        for source in (ROOT / "enhanced/gfx_dx12/dx_latency.cpp", HERE / "probe.cpp"):
            objects.append(str(out / f"{source.stem}.o"))
            subprocess.run(["clang++", *FLAGS, *includes, "-c", str(source), "-o", objects[-1]], check=True)
        gcc = [GCC, "-std=c++20", "-O2", "-Wall", "-Werror", "-static"]
        subprocess.run([*gcc, str(HERE / "main.cpp"), *objects, "-o", str(out / "probe.exe")], check=True)
        for macro, name in (("NVAPI", "vendors/nvapi64.dll"), ("AMD", "vendors/amdxc64.dll"), ("XELL", "libxell.dll")):
            subprocess.run([*gcc, "-shared", f"-D{macro}", str(HERE / "vendors.cpp"), "-o", str(out / name)], check=True)
        shutil.copy(out / "libxell.dll", out / "vendors")
        wine = [] if os.name == "nt" else [os.environ.get("WINE") or shutil.which("wine64") or "wine"]
        env = dict(os.environ, WINEDEBUG="-all")
        return subprocess.run([*wine, str(out / "probe.exe")], cwd=out, env=env).returncode


if __name__ == "__main__":
    sys.exit(main())
