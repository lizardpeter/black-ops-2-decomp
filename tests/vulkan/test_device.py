#!/usr/bin/env python3
"""The Vulkan renderer's device layer on a Vulkan device (docs/vulkan-renderer.md, milestone 3).

Builds tests/vulkan/device_runner.cpp with enhanced/gfx_vk/vk_device.cpp, vk_memory.cpp and vk_resources.cpp for the host and runs it: instance, device,
a headless surface's swapchain in several sizes and present modes, frames cleared and read back, the memory
allocator under thousands of random allocations (one thread, then four), images and buffers in the engine's
formats uploaded and read back exactly (vk_resources.cpp), and teardown. With
the Khronos validation layers installed (vulkan-validationlayers) the run is repeated under them and any warning or
error fails the test; --require-validation makes their absence a failure too (CI passes it).

    python3 tests/vulkan/test_device.py [--work DIR] [--require-validation]
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def filter_tables_agree():
    """The Vulkan renderer's copy of R_HW_ForceSamplerState's filter table (vk_sampler.cpp) is the faithful source's
    (include/gfx_d3d/r_store_local.h)."""
    def numbers(path, start, end):
        text = path.read_text()
        body = text[text.index(start):]
        body = body[body.index("{") + 1:body.index(end)]
        return [int(n, 16) for n in re.findall(r"0x[0-9A-Fa-f]+", body)]
    faithful = numbers(ROOT / "include" / "gfx_d3d" / "r_store_local.h", "s_samplerFilterTable[36]", "};")
    vulkan = numbers(ROOT / "enhanced" / "gfx_vk" / "vk_sampler.cpp", "FILTERS[SAMPLER_QUALITIES][12]", "};")
    return len(faithful) == 36 and faithful == vulkan


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--work", type=Path)
    parser.add_argument("--require-validation", action="store_true")
    args = parser.parse_args()
    work = args.work or Path(tempfile.mkdtemp(prefix="vkdevice-"))
    work.mkdir(parents=True, exist_ok=True)
    runner = work / "device_runner"
    subprocess.run(["clang++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror", "-Wno-missing-field-initializers",
                    "-DT6_VULKAN", f"-I{ROOT / 'enhanced' / 'include'}", ROOT / "tests" / "vulkan" / "device_runner.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_device.cpp", ROOT / "enhanced" / "gfx_vk" / "vk_memory.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_resources.cpp", ROOT / "enhanced" / "gfx_vk" / "vk_sampler.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_context.cpp", "-lvulkan",
                    "-pthread", "-o", runner], check=True)
    failed = False
    agree = filter_tables_agree()
    print(f"{'ok  ' if agree else 'FAIL'} the samplers' filter table is the engine's (r_store_local.h)")
    failed |= not agree
    plain = subprocess.run([runner], capture_output=True, text=True)
    print(plain.stdout, end="")
    failed |= plain.returncode != 0
    layers = subprocess.run(["vulkaninfo", "--summary"], capture_output=True, text=True).stdout
    if "VK_LAYER_KHRONOS_validation" in layers:
        print("-- under the validation layers")
        validated = subprocess.run([runner, "--validate"], capture_output=True, text=True)
        print(validated.stdout, end="")
        failed |= validated.returncode != 0
    elif args.require_validation:
        print("FAIL the Khronos validation layers are not installed")
        failed = True
    else:
        print("(validation layers not installed: that run was skipped)")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
