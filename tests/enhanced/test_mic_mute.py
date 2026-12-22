"""P0055 (B0029) and P0056 (B0012) in Record_QueueAudioDataForEncoding (Store MP and ZM).

P0055: winvoice_mic_mute mutes the microphone. P0056: a sample scaled out of the 16-bit range is clipped, not wrapped.
The function's codec, its rate and when it sends are P0090's and P0091's (test_voice_path.py), so it is compared with
the original in what they leave alone, on every input of tests/differential/test_record_store.py:
- unmuted, the voice level is the original's (given the block already clipped), and packets still queued with the talk
  key up are sent as the original sends them;
- muted, nothing is encoded, sent or fed to a WebM stream, whatever the talk key, and the level reads 0; the rest is what
  the original does with the talk key up;
- the WebM stream, whose audio is 16 kHz, gets the 48 kHz block a third as long, with nothing above 8 kHz folded in.
"""
import struct

import numpy as np

import test_record_store as rec

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0055"  # and P0056
NAME = "Record_QueueAudioDataForEncoding"
MUTE_DVAR = rec.DVARS + 0x100  # dvar slot 2


def scaled(p):
    """The samples the callback should leave, and whether any was out of range (None when it doesn't scale)."""
    if p["bps"] != 2 or p["count"] <= 0:
        return None, False
    n = min(p["count"], len(p["samples"]))
    raw = [int(np.float32(v) * np.float32(p["scaler"])) for v in p["samples"][:n]]
    return [min(32767, max(-32768, v)) for v in raw] + p["samples"][n:], any(v != min(32767, max(-32768, v)) for v in raw)


def clipped(p):
    """The original's input that matches what P0056 does with p."""
    samples, out = scaled(p)
    return dict(p, samples=samples, scaler=1.0) if out else p


def with_mute(build, p, mute):
    base = rec.setup(build, p)

    def run(w):
        base(w)
        if mute is None:
            w.write(rec.va(build, "winvoice_mic_mute"), struct.pack("<Q", 0))
        else:
            w.write(rec.va(build, "winvoice_mic_mute"), struct.pack("<Q", rec.dvar(w, 2, 1, int(mute))))
    return run


def call(ctx, fn, setup):
    got = ctx.m.call(fn, [rec.HEAP], "int", setup, ctx.hooks(rec.FAKES), ctx.hooks(rec.OBSERVE))
    assert not isinstance(got[0], str), got[0]
    return got


def calls(ctx, got):
    return [(ctx.canon.code(c[0]),) + tuple(c[1:]) if isinstance(c[0], int) else c for c in got[3]]


def level_of(ctx, got):
    level = rec.va(ctx.build, "voice_current_voicelevel")  # 123.0 before the call
    return struct.unpack("<f", b"".join(got[2][level + i] for i in range(4)))[0]


def named(ctx, got, name):
    va = rec.va(ctx.build, name)
    return [c for c in calls(ctx, got) if c[0] == va or c[0] == name]


def check_unmuted_level_and_sending(ctx):
    ctx.imports(rec.IMPORTS)
    levels = flushed = 0
    for k, p in enumerate(rec.params()):
        for mute in (None, False):
            want = call(ctx, ctx.original(NAME), with_mute(ctx.build, clipped(p), mute))
            got = call(ctx, ctx.enhanced(NAME), with_mute(ctx.build, p, mute))
            assert level_of(ctx, got) == level_of(ctx, want), (k, mute)
            levels += level_of(ctx, got) > 0
            if p["bps"] != 2 or p["count"] <= 0:
                assert not got[3], (k, got[3])
            elif not p["talk"]:
                assert named(ctx, got, "CL_VoiceTransmit") == named(ctx, want, "CL_VoiceTransmit"), (k, mute)
                assert not named(ctx, got, "CL_WriteVoicePacket"), (k, mute)
                flushed += bool(named(ctx, got, "CL_VoiceTransmit"))
    assert levels > 100 and flushed > 4, (levels, flushed)


def check_muted_sends_nothing(ctx):
    ctx.imports(rec.IMPORTS)
    queue = rec.va(ctx.build, "cl_voiceCommunication")
    sent = 0
    for k, p in enumerate(rec.params()):
        got = call(ctx, ctx.enhanced(NAME), with_mute(ctx.build, p, True))
        want = call(ctx, ctx.original(NAME), with_mute(ctx.build, dict(clipped(p), talk=0, stream=False), True))
        assert got[0] == 0 and level_of(ctx, got) == 0.0, k
        assert not [a for a in got[2] if queue <= a < queue + 0xA30], k
        if p["bps"] == 2 and p["count"] > 0:
            assert calls(ctx, got) == calls(ctx, want), (k, calls(ctx, got)[:4], calls(ctx, want)[:4])
        else:
            assert not got[3], k
        sent += p["talk"] and p["clVoice"] not in (None, (1, 0), (0, "0"))
    assert sent > 40, sent  # inputs where the original would have encoded and sent the block


def check_stream_gets_16_khz(ctx):
    ctx.imports(rec.IMPORTS)
    fed = []

    def queue(mu):
        count = rec.arg(mu, 2) & 0xFFFFFFFF
        assert 0 < count <= 0x800, count
        fed.append(np.frombuffer(bytes(mu.mem_read(rec.arg(mu, 1), 2 * count)), "<i2").astype(float))
    fakes = ctx.hooks(dict(rec.FAKES, WebM_Stream_QueueVoiceAudio=queue))

    def feed(hertz, count):
        fed.clear()
        tone = np.rint(10000 * np.sin(2 * np.pi * hertz * np.arange(count) / 48000)).astype(int).tolist()
        p = dict(rec.params()[0], samples=tone, count=count, bytes=2 * count, scaler=1.0, stream=True, talk=0)
        got = ctx.m.call(ctx.enhanced(NAME), [rec.HEAP], "int", with_mute(ctx.build, p, False), fakes)
        assert not isinstance(got[0], str), got[0]
        return np.concatenate(fed)
    for count in (800, 801, 802, 9000):
        out = feed(1000, count)
        assert len(out) == -(-count // 3), (count, len(out))
        # the tone, later by the filter's 29.5 samples of 48 kHz
        want = 10000 * np.sin(2 * np.pi * 1000 * (3 * np.arange(len(out)) - 29.5) / 48000)
        assert np.abs(out - want)[20:].max() < 60, (count, np.abs(out - want)[20:].max())
    assert len(fed) == 2  # 3,000 samples, 0x800 at a time
    for hertz in (10000, 15000, 20000):
        assert np.abs(feed(hertz, 3000)[20:]).max() < 30, hertz


def check_loud_samples_clip(ctx):
    ctx.imports(rec.IMPORTS)
    samples = [30000, -30000, 21845, -21846, 32767, -32768, 100, -100]
    p = dict(rec.params()[0], samples=samples * 40, scaler=1.5, talk=0)
    got = call(ctx, ctx.enhanced(NAME), with_mute(ctx.build, p, False))
    # the block is on the scratch heap, which isn't journaled; the level is the average of what the samples became
    level = rec.va(ctx.build, "voice_current_voicelevel")
    total = np.float32(0)
    for v in [32767, -32768, 32767, -32768, 32767, -32768, 150, -150] * 40:
        total = np.float32(abs(v)) + total
    want = float(total / np.float32(len(samples) * 40))
    assert want > 24000, want  # clipped about 24613; wrapped (45000 to -20536, ...) about 17460
    have = struct.unpack("<f", b"".join(got[2][level + i] for i in range(4)))[0]
    assert have == want, (have, want)
    out = sum(scaled(q)[1] for q in rec.params())
    assert out > 10, out  # inputs of the other checks with a sample out of range


CHECKS = [check_unmuted_level_and_sending, check_muted_sends_nothing, check_stream_gets_16_khz,
          check_loud_samples_clip]
