"""P0058 (B0137): a packet to an internet host every 8 ms instead of 33 (Store MP and ZM).

CL_SendCmd, on tests/differential/test_cl_send_cmd.py's inputs: the original's decision, except that to a host on
the internet a packet goes once 8 ms have passed since the last one, not 33. Commands are made as in the original,
one a frame.
"""
import test_cl_send_cmd as sc

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0058"


def check_packets_every_8_ms(ctx):
    sent = 0
    for k, p in enumerate(sc.params()):
        def call(fn):
            got = ctx.m.call(fn, [0], "void", sc.setup(ctx.build, p), ctx.hooks(sc.FAKES), ctx.hooks(sc.OBSERVE))
            assert not (isinstance(got[0], str) and got[0]), got[0]
            return len(got[3])
        want, got = call(ctx.original("CL_SendCmd")), call(ctx.enhanced("CL_SendCmd"))
        internet = (p["demoState"] != 2 and p["state"] not in (1, 3) and p["migration"] != 2
                    and (p["state"] in (9, 10) or p["realtime"] - p["lastPacketSentTime"] >= 1000)
                    and p["type"] != 2 and p["ip"][0] != 10)
        if internet:
            elapsed = p["realtime"] - p["sent"][(p["sequence"] - 1) & p["mask"]]
            assert want == int(elapsed >= 33) and got == int(elapsed >= 8), (k, elapsed, want, got)
            sent += 8 <= elapsed < 33
        else:
            assert got == want, k
    assert sent > 10, sent


CHECKS = [check_packets_every_8_ms]
