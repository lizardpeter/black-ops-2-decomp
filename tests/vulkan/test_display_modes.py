#!/usr/bin/env python3
"""The Vulkan renderer's display mode lists on the host (enhanced/include/enhanced/gfx_vk/vk_display_modes.h; bugs.tsv
B0129, B0131; patches.tsv P0028).

Builds tests/vulkan/display_modes_runner.cpp for the host and gives it mode lists shaped like what Windows reports:
- a monitor with more modes than dx.displayModes holds (512), listed smallest first as Windows and DXGI list them:
  every size is kept, each with its highest rates first, so the native size (the largest, last in the list) is there,
  where the original's cut of the first 512 (shown here on the same list) loses it and every size near it;
- the same mode listed again (Windows does for each orientation and fixed output) is kept once;
- a list that fits is kept whole, sorted by width, height and rate;
- the rates at one size are its progressive rates, highest first, each once, without the default rate (0 or 1).

    python3 tests/vulkan/test_display_modes.py [--work DIR]
"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# a high-refresh 1440p monitor with a long list of sizes (EDID standard and established timings, TV modes, sizes CRU
# adds): 40 sizes, up to 18 rates each, 682 modes
SIZES = [(640, 480), (720, 480), (720, 576), (800, 600), (1024, 768), (1152, 864), (1176, 664), (1280, 720),
         (1280, 768), (1280, 800), (1280, 960), (1280, 1024), (1360, 768), (1366, 768), (1440, 900), (1440, 1080),
         (1600, 900), (1600, 1024), (1600, 1200), (1680, 1050), (1720, 1080), (1768, 992), (1792, 1344), (1856, 1392),
         (1920, 1080), (1920, 1200), (1920, 1440), (2048, 1152), (2048, 1280), (2048, 1536), (2160, 1200),
         (2176, 1224), (2304, 1296), (2400, 1350), (2432, 1368), (2496, 1404), (2512, 1413), (2520, 1418),
         (2544, 1431), (2560, 1440)]
RATES = [24, 25, 30, 50, 60, 72, 75, 85, 100, 120, 144, 165, 180, 200, 240, 280, 360, 500]
NATIVE = (2560, 1440)


def mode(w, h, hz, interlaced=False):
    return f"{w}x{h}@{hz}" + ("i" if interlaced else "")


def parse(block):
    kept, rates = [], {}
    for line in block:
        if line.startswith("kept:"):
            for word in line[5:].split():
                size, hz = word.split("@")
                w, h = map(int, size.split("x"))
                kept.append((w, h, int(hz.rstrip("i")), hz.endswith("i")))
        elif line.startswith("rates "):
            size, values = line[6:].split(":")
            w, h = map(int, size.split("x"))
            rates[(w, h)] = [int(v) for v in values.split()]
    return kept, rates


def run(binary, lists):
    text = "".join(f"{cap} {' '.join(modes)}\n" for cap, modes in lists)
    out = subprocess.run([str(binary)], input=text, capture_output=True, text=True, timeout=60, check=True).stdout
    blocks, current = [], []
    for line in out.splitlines():
        if line == "end":
            blocks.append(parse(current))
            current = []
        else:
            current.append(line)
    assert len(blocks) == len(lists), out
    return blocks


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--work")
    args = parser.parse_args()
    work = Path(args.work) if args.work else Path(tempfile.mkdtemp(prefix="display_modes_"))
    work.mkdir(parents=True, exist_ok=True)
    binary = work / "display_modes_runner"
    subprocess.run(["clang++", "-std=c++17", "-O1", "-Wall", "-Werror", f"-I{ROOT / 'enhanced' / 'include'}",
                    str(ROOT / "tests" / "vulkan" / "display_modes_runner.cpp"), "-o", str(binary)], check=True)

    # Windows' order: smallest size first, each size's rates rising; every mode twice (two fixed-output variants),
    # some sizes also interlaced
    windows = []
    for w, h in SIZES:
        for hz in RATES:
            if (w, h) != NATIVE and hz > 240 and (w * h) % 3:
                continue  # not every size has every rate
            windows += [mode(w, h, hz)] * 2
        if h in (480, 576, 1080):
            windows.append(mode(w, h, 60, True))
    distinct = sorted(set(windows))
    assert len(distinct) > 512, len(distinct)

    # what the original keeps: the first 512 of the list as reported (DXGI's own list is in the same order)
    first512 = []
    for m in windows:
        if m not in first512:
            first512.append(m)
        if len(first512) == 512:
            break
    assert not any(m.startswith(f"{NATIVE[0]}x{NATIVE[1]}@") for m in first512), "the example no longer shows B0129"

    small = [mode(1920, 1080, 60), mode(1920, 1080, 144), mode(1280, 720, 60), mode(1920, 1080, 60), mode(1920, 1080, 1),
             mode(1920, 1080, 60, True), mode(2560, 1440, 165), mode(2560, 1440, 0)]
    (big_kept, big_rates), (small_kept, small_rates), (one_kept, _) = run(binary, [
        (512, windows), (512, small), (3, [mode(1920, 1080, 60)] * 5)])

    failures, checks = [], [0]

    def check(ok, what):
        checks[0] += 1
        print(("ok   " if ok else "FAIL ") + what)
        if not ok:
            failures.append(what)

    sizes = {(w, h) for w, h, _, _ in big_kept}
    check(len(big_kept) == 512, f"a long list fills the 512 entries ({len(big_kept)})")
    check(sizes == set(SIZES), "every size is kept, the native 2560x1440 included")
    native = sorted(hz for w, h, hz, i in big_kept if (w, h) == NATIVE and not i)
    check(native[-4:] == [240, 280, 360, 500], f"the native size keeps its highest rates, 500 Hz included ({native[-4:]})")
    check(big_kept == sorted(big_kept, key=lambda m: (m[0], m[1], m[2], m[3])), "the kept modes are sorted")
    check(len(set(big_kept)) == len(big_kept), "no mode is kept twice")
    # rank order: a size never loses a rate while a lower rate of it is kept
    lowest_dropped_ok = True
    for w, h in SIZES:
        listed = sorted({int(m.split("@")[1].rstrip("i")) for m in distinct if m.startswith(f"{w}x{h}@") and not m.endswith("i")})
        kept = sorted(hz for kw, kh, hz, i in big_kept if (kw, kh) == (w, h) and not i)
        if kept != listed[len(listed) - len(kept):]:
            lowest_dropped_ok = False
    check(lowest_dropped_ok, "within a size the lowest rates are the ones dropped")
    check(big_rates[NATIVE] == sorted(RATES, reverse=True), f"the native size's rates, highest first ({big_rates[NATIVE][:4]} ...)")

    check(small_kept == [(1280, 720, 60, False), (1920, 1080, 1, False), (1920, 1080, 60, False), (1920, 1080, 60, True),
                         (1920, 1080, 144, False), (2560, 1440, 0, False), (2560, 1440, 165, False)],
          f"a list that fits is kept whole, sorted, each once ({small_kept})")
    check(small_rates[(1920, 1080)] == [144, 60], "rates: progressive, highest first, each once, no default rate")
    check(small_rates[(2560, 1440)] == [165], "rates: the default rate (0) is left out")
    check(one_kept == [(1920, 1080, 60, False)], "the same mode listed five times is one")

    print(f"display modes: {checks[0] - len(failures)} checks passed, {len(failures)} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
