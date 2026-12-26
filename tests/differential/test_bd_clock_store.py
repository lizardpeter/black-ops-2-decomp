"""Cached stopwatch reads and 32-bit millisecond wraparound."""
import symbols
from harness import OBJECTS
from test_service_lifecycle import get32

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
START = OBJECTS + 0x7b000
FREQUENCY = START + 8
CASES = []


def state(build, start, now, frequency):
    def write(w):
        w.u32(START, start)
        w.u32(symbols.resolve(build, "BdCachedMilliseconds")[0], now)
        w.u32(FREQUENCY, frequency)
    return write


def add(name, ret, args):
    hooks = {"BdPerformanceCounter": lambda _: 0x123456789abc, "BdPerformanceFrequency": lambda mu: get32(mu, FREQUENCY)}
    CASES.append({"name": "Bd" + name, "builds": STORES, "ret": ret, "fakes": hooks,
                  "observe": {k: "" for k in hooks},
                  "by_build": {b: {"inputs": [{"args": args(start, now), "setup": state(b, start, now, f)}
                                              for f in (10000000, 3579545, 1000000000)
                                              for start in (0, 1, 3000, 0xffffffff)
                                              for now in (0, 1, 1234, 0xffffffff)]} for b in STORES}})


for method, result in (("ConstructCachedStopwatch", "ptr"), ("CachedStopwatchStart", "void"),
                       ("CachedStopwatchElapsed", "float"), ("CachedStopwatchReset", "void")):
    add(method, result, lambda start, now: [START])
add("UpdateCachedClock", "void", lambda start, now: [])
add("ClockMilliseconds", "uint", lambda start, now: [])
add("ElapsedMillisecondsAsSeconds", "float", lambda start, now: [start, now])
