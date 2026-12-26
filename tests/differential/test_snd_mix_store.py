"""Store fader steps and distance attenuation, including collapsed distance ranges."""
import struct

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]


def curve(xs):
    ys = (0.93, 1.0, 0.81, 0.67, 0.25, 0.42, 0.1, 0.0)
    return struct.pack("<36x16f", *(v for p in zip(xs, ys) for v in p))


CASES = [
    dict(name="SND_FaderUpdate", builds=BUILDS, ret="void", inputs=[
        [struct.pack("<3f", start, goal, rate), ("f", dt)]
        for start, goal in [(0.0, 1.0), (1.0, -0.25), (0.5, 0.5), (-0.0, 0.0)]
        for rate in (0.5, 0.0, -1.0, 0.13)
        for dt in (0.0, 0.33, 2.0, 12.0, -0.5)
    ]),
    dict(name="Snd_DistanceCurveEval", builds=BUILDS, ret="float", inputs=[
        [data, ("f", d), ("f", low), ("f", high)]
        for data in (curve([i / 8 for i in range(8)]), curve([0.1, 0.3, 0.3, 0.4, 0.65, 0.7, 0.9, 1]))
        for low, high in [(1.0, 9.0), (3.0, 3.0), (8.0, 0.0)]
        for d in (-1.0, 0.0, 11.0, *(i / 2 for i in range(1, 19)))
    ]),
    dict(name="Snd_GetGlobalPriority", builds=BUILDS, ret="float", inputs=[
        [struct.pack("<110xBB2xBB4x", low, high, first, last), ("f", volume)]
        for low, high in [(0, 255), (12, 139), (127, 127), (235, 12)]
        for first, last in [(0, 255), (128, 10), (31, 31)]
        for volume in (-0.1, 0.0, low / 255, 0.18, 0.333, high / 255, 0.94, 1.0, 2.0)
    ]),
]
