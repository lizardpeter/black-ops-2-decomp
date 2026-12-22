"""P0058 (B0137) and P0059 (B0141): packets every 8 ms, and one command a millisecond (Store MP and ZM), with
cl_fixedMovement 0 (P0095's fixed steps, the default, are in test_fixed_movement.py).

P0058, CL_SendCmd on tests/differential/test_cl_send_cmd.py's inputs: the original's decision, except that to a host
on the internet a packet goes once 8 ms have passed since the last one, not 33.

P0059, CL_CreateNewCommands on tests/differential/test_cl_new_commands_store.py's inputs, with the last command sent
or not and the new and last commands' buttons varied (presses, stance buttons): every frame still calls CL_CreateCmd;
the new command replaces the last one (cmdNumber unchanged, the last slot holds it) exactly when the game is on, no
host migration is going on, the two have the same serverTime, the last isn't sent yet, and the last has no press the
new one lacks (stance buttons aside). Otherwise the enhanced build is the original.
"""
import random
import struct

from unicorn import x86_const as x86

import test_cl_new_commands_store as nc
import test_cl_send_cmd as sc

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0058"  # and P0059
DVAR = nc.CLIENTS - 0x2000        # cl_fixedMovement, 0 here: P0058 and P0059 are what is left without P0095
CONNECTION = nc.CLIENTS + 0x8B000  # clientConnection_t, after the clientActive_t (netchan at 0x24558)
OUT_PACKETS = nc.CLIENTS - 0x1000  # outPacket_t[32]
STANCE = (0x80000000 >> 8) | (0x80000000 >> 9) | (0x80000000 >> 12)
STATE = {}
rng = random.Random(0x59)


def create_cmd(mu):
    """CL_CreateCmd's fake: a command with this case's serverTime and buttons, marked with the cmdNumber it saw."""
    out = mu.reg_read(x86.UC_X86_REG_RCX)
    n, = struct.unpack("<i", bytes(mu.mem_read(nc.CLIENTS + nc.CMD_NUMBER, 4)))
    t, = struct.unpack("<i", bytes(mu.mem_read(nc.CLIENTS + nc.SERVER_TIME, 4)))
    STATE["machine"].program_write(out, struct.pack("<iIIi", t, *STATE["new"], n) + bytes([0x3C]) * (nc.CMD_SIZE - 16))
    return out


def new_commands_setup(build, p, q):
    base = nc.setup(build, p)
    last = nc.CLIENTS + nc.CMDS + (p["cmdNumber"] & 0x7F) * nc.CMD_SIZE

    def run(w):
        base(w)
        STATE["machine"] = w.m
        w.write(DVAR + 0x18, struct.pack("<i", 1))
        STATE["new"] = q["new"]
        w.write(last + 4, struct.pack("<II", *q["last"]))
        w.write(nc.va(build, "clientConnections"), struct.pack("<Q", CONNECTION))
        w.write(CONNECTION + 0x24558, struct.pack("<i", 9))
        w.write(nc.CLIENTS + 0x40, struct.pack("<Q", OUT_PACKETS))
        w.write(nc.CLIENTS + 0x54, struct.pack("<i", 31))
        w.write(OUT_PACKETS + 0xC * 8, struct.pack("<I", (p["cmdNumber"] - q["sentBehind"]) & 0xFFFFFFFF))
    return run


def buttons():
    press = rng.choice([0, 0x80000000, 0x00010000, 0x20000000, 0x80])
    stance = rng.choice([0, 0x00800000, 0x00400000, 0x00080000])
    return [press | stance | rng.choice([0, 0x200]), rng.choice([0, 0, 0x10, 0x20000000])]


def cases():
    out = []
    for p in nc.params():
        for _ in range(3):
            last = buttons()
            new = rng.choice([last, [last[0] | 0x40000, last[1]], buttons(), [last[0] & ~STANCE, last[1]],
                              [(last[0] & ~STANCE) | (~last[0] & STANCE), last[1]]])
            out.append((p, {"last": last, "new": new, "sentBehind": rng.choice([0, 1, 1, 5, -1])}))
    return out


def check_one_command_a_millisecond(ctx):
    replaced = 0
    fakes = dict(nc.FAKES, CL_CreateCmd=create_cmd, _Dvar_RegisterBool=lambda mu: DVAR)
    for k, (p, q) in enumerate(cases()):
        setup = new_commands_setup(ctx.build, p, q)
        got = ctx.m.call(ctx.enhanced("CL_CreateNewCommands"), [0], "void", setup, ctx.hooks(fakes), ctx.hooks(nc.OBSERVE))
        want = ctx.m.call(ctx.original("CL_CreateNewCommands"), [0], "void", setup, ctx.hooks(fakes), ctx.hooks(nc.OBSERVE))
        assert not (isinstance(got[0], str) and got[0]), (k, got[0])
        lost = any(q["last"][i] & ~q["new"][i] & ~(STANCE if i == 0 else 0) for i in range(2))
        replace = (p["state"] == 10 and p["migration"] in (0, 3) and p["serverTime"] == p["lastTime"]
                   and q["sentBehind"] >= 1 and not lost)  # sentBehind: how far the last command is past the sent
        g, w = ctx.canon.writes(got[2]), ctx.canon.writes(want[2])
        g = {a: v for a, v in g.items() if not 0x180000000 <= a < 0x190000000}  # the DLL's note of its dvar
        assert [c[1:] for c in got[3]] == [c[1:] for c in want[3]], k  # CL_CreateCmd (or the migration's) either way
        if not replace:
            assert g == w, (k, sorted(set(g) ^ set(w))[:6])
            continue
        replaced += 1
        slot = lambda n: nc.CLIENTS + nc.CMDS + (n & 0x7F) * nc.CMD_SIZE
        new_slot, last_slot = slot(p["cmdNumber"] + 1), slot(p["cmdNumber"])
        # the writes hold changed qwords only: unchanged bytes are what the slots held (zeros; the last command)
        before = (struct.pack("<I", p["lastTime"] & 0xFFFFFFFF) + struct.pack("<II", *q["last"])
                  + bytes([0x5A]) * (nc.CMD_SIZE - 12))
        made = b"".join(w.get(a, b"\0") for a in range(new_slot, new_slot + nc.CMD_SIZE))
        kept = b"".join(g.get(a, before[a - last_slot:a - last_slot + 1])
                        for a in range(last_slot, last_slot + nc.CMD_SIZE))
        assert kept == made, (k, kept.hex(), made.hex())  # the original's new command, in the last slot
        number = nc.CLIENTS + nc.CMD_NUMBER
        was = struct.pack("<I", p["cmdNumber"] & 0xFFFFFFFF)
        assert all(g.get(number + i, was[i:i + 1]) == was[i:i + 1] for i in range(4)), k  # cmdNumber as it was
        # (a qword straddling the last slot's end shows the next slot's bytes too: unchanged, still zero)
        rest = {a: v for a, v in g.items() if not last_slot <= a < last_slot + nc.CMD_SIZE
                and not (new_slot <= a < new_slot + nc.CMD_SIZE and v == b"\0")
                and not number <= a < number + 4}
        assert not rest, (k, sorted(rest)[:6])
    assert replaced > 40, replaced




def check_packets_every_8_ms(ctx):
    sent = 0
    for k, p in enumerate(sc.params()):
        def call(fn):
            def setup(w):
                sc.setup(ctx.build, p)(w)
                w.write(DVAR + 0x18, struct.pack("<i", 1))
            got = ctx.m.call(fn, [0], "void", setup, ctx.hooks(dict(sc.FAKES, _Dvar_RegisterBool=lambda mu: DVAR)),
                             ctx.hooks(sc.OBSERVE))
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


CHECKS = [check_packets_every_8_ms, check_one_command_a_millisecond]
