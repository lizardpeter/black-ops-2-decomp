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
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def table(path, start):
    """The numbers of the C array that follows `start` in a source file."""
    text = path.read_text()
    body = text[text.index(start):]
    body = body[body.index("{") + 1:body.index("};")]
    return [int(n, 0) for n in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", body)]


def tables_agree():
    """The Vulkan renderer's copies of the engine's state tables (vk_sampler.cpp, vk_pipeline.cpp) are the faithful
    source's (include/gfx_d3d/r_store_local.h): (faithful name, Vulkan file, Vulkan name, length)."""
    faithful = ROOT / "include" / "gfx_d3d" / "r_store_local.h"
    vk = ROOT / "enhanced" / "gfx_vk"
    pairs = [("s_samplerFilterTable[36]", vk / "vk_sampler.cpp", "FILTERS[SAMPLER_QUALITIES][12]", 36),
             ("s_cullTable[4]", vk / "vk_pipeline.cpp", "CULL_TABLE[4]", 4),
             ("s_blendTable[16]", vk / "vk_pipeline.cpp", "BLEND_TABLE[16]", 16),
             ("s_blendOpTable[8]", vk / "vk_pipeline.cpp", "BLEND_OP_TABLE[8]", 8),
             ("s_depthTestTable[4]", vk / "vk_pipeline.cpp", "DEPTH_TEST_TABLE[4]", 4),
             ("s_stencilOpTable[8]", vk / "vk_pipeline.cpp", "STENCIL_OP_TABLE[8]", 8),
             ("s_stencilFuncTable[8]", vk / "vk_pipeline.cpp", "STENCIL_FUNC_TABLE[8]", 8)]
    return all(len(table(faithful, a)) == n and table(faithful, a) == table(path, b) for a, path, b, n in pairs)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--work", type=Path)
    parser.add_argument("--require-validation", action="store_true")
    args = parser.parse_args()
    work = args.work or Path(tempfile.mkdtemp(prefix="vkdevice-"))
    work.mkdir(parents=True, exist_ok=True)
    runner = work / "device_runner"
    subprocess.run(["clang++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror", "-Wno-missing-field-initializers",
                    "-DT6_VULKAN", "-DT6_EXPLICIT", f"-I{ROOT / 'enhanced' / 'include'}", ROOT / "tests" / "vulkan" / "device_runner.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_device.cpp", ROOT / "enhanced" / "gfx_vk" / "vk_memory.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_resources.cpp", ROOT / "enhanced" / "gfx_vk" / "vk_sampler.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_context.cpp", ROOT / "enhanced" / "gfx_vk" / "vk_pipeline.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_texture.cpp", ROOT / "enhanced" / "gfx_vk" / "vk_shader.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "dxbc_spirv.cpp", ROOT / "enhanced" / "gfx_vk" / "vk_buffer.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_renderer.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_target.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_query.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_pass.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_draw.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_state.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_latch.cpp",
                    ROOT / "enhanced" / "gfx_vk" / "vk_latency.cpp", "-lvulkan",
                    "-pthread", "-o", runner], check=True)
    # the pipeline test's shaders, bound as the game's are (vk_pipeline.h)
    for stage in ("vert", "frag"):
        for name in ("pipeline_test", "latch_test"):
            subprocess.run(["glslangValidator", "-V", ROOT / "tests" / "vulkan" / f"{name}.{stage}", "-o",
                            work / f"{name}.{stage}.spv"], check=True, capture_output=True)
    environment = dict(os.environ, GFXVK_TEST_SHADERS=str(work))
    failed = False
    agree = tables_agree()
    print(f"{'ok  ' if agree else 'FAIL'} the samplers' and pipelines' tables are the engine's (r_store_local.h)")
    failed |= not agree
    plain = subprocess.run([runner], capture_output=True, text=True, env=environment)
    print(plain.stdout, end="")
    failed |= plain.returncode != 0
    layers = subprocess.run(["vulkaninfo", "--summary"], capture_output=True, text=True).stdout
    if "VK_LAYER_KHRONOS_validation" in layers:
        print("-- under the validation layers")
        validated = subprocess.run([runner, "--validate"], capture_output=True, text=True, env=environment)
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
