"""groupvoice/record.cpp (Store): Record_QueueAudioDataForEncoding, the microphone capture callback.

The callee functions are faked and observed: the Speex encoder (speex_encoder_ctl, speex_bits_reset,
speex_encode_int with a checksum of the frame it is given (not its stack address), speex_bits_write returning a scripted size and filling
the output with a pattern), CL_WriteVoicePacket, CL_VoiceTransmit and the WebM stream's audio queue (with a checksum of
the samples). timeGetTime is a scripted clock and Sleep releases the WebM stream's writer flag after a few yields.

The inputs cover the block (16-bit or not, empty, odd lengths, a block bigger than the WebM limit, loud and quiet
samples against the scaler), the WebM stream (none, not streaming, streaming with its writer busy or free), cl_voice
(no dvar, a bool on or off, a string), the talk key up (with and without queued packets) and down, the frame size
(0, small, larger than the block), leftover samples from the last block (none, fewer than a frame, more), the
encoder's quality dvar in each of its types (changed or not), encoded sizes in and out of a packet's range, and the
packet queue's count and time against its 10-packet and 200 ms limits.
"""
import random
import struct

from unicorn import x86_const as x86

import symbols
from harness import HEAP, OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
S = {}
LOG = OBJECTS + 0x1F0000
DVARS = OBJECTS + 0x1E0000       # three dvar_t, 0x80 apart
STRINGS = OBJECTS + 0x1E1000
STREAM_FIELDS = OBJECTS + 0x1D0000  # the stream's writer flag and reader count; the object starts below the map
STREAM = STREAM_FIELDS - 0x113FC8
ENCODER = 0xE7C0DE00
BLOCK = HEAP + 0x1000             # the sample block's samples (audioSample_t is at HEAP)


SYMBOLS = {"playersKb": "t6s@client/cl_input.cpp@@playersKb", "g_encoder": "t6s@groupvoice/encode.cpp@@g_encoder",
           "initialized": "t6s@win32/win_shared.cpp@Sys_Milliseconds@initialized", "sys_timeBase": "?sys_timeBase@@3HA"}


def va(build, name):
    hit = symbols.resolve(build, SYMBOLS.get(name, name))
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def arg(mu, i):
    if i < 4:
        return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])
    return struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


def result(mu, v):
    mu.reg_write(x86.UC_X86_REG_RAX, v & 0xFFFFFFFFFFFFFFFF)


def log(m, tag, value):
    n = struct.unpack("<I", bytes(m.mu.mem_read(LOG, 4)))[0]
    m.program_write(LOG + 8 + 16 * n, struct.pack("<QQ", tag, value & 0xFFFFFFFFFFFFFFFF))
    m.program_write(LOG, struct.pack("<I", n + 1))


def checksum(mu, address, count):
    data = bytes(mu.mem_read(address, count * 2))
    return sum((i + 1) * v for i, v in enumerate(struct.unpack(f"<{count}h", data))) & 0xFFFFFFFF


# -- imports
def time_get_time(m, mu):
    S["clock"] += S["p"]["step"]
    result(mu, S["clock"])


def sleep(m, mu):
    log(m, 0x51EE, arg(mu, 0))
    S["sleeps"] += 1
    if S["sleeps"] == S["p"]["writerYields"]:
        m.program_write(STREAM_FIELDS, struct.pack("<i", 0))
    if S["sleeps"] > 50:
        m.end_call()


IMPORTS = {"winmm.dll!timeGetTime": (time_get_time, 0), "kernel32.dll!Sleep": (sleep, 1)}


# -- fakes
def encode_frame(mu):
    S["m"].observed.append(("frame", checksum(mu, arg(mu, 1), S["p"]["frame"])))


def bits_write(mu):
    sizes = S["sizes"]
    n = sizes.pop(0) if sizes else 7
    out, room = arg(mu, 1), arg(mu, 2) & 0xFFFFFFFF
    S["m"].observed.append(("room", room))
    if n > 0:
        mu.mem_write(out, bytes((S["fill"] + i) & 0xFF for i in range(min(n, 0x100))))
    S["fill"] += 1
    result(mu, n)


def queue_audio(mu):
    count = arg(mu, 2) & 0xFFFFFFFF
    S["m"].observed.append(("webm", checksum(mu, arg(mu, 1), min(count, 0x800))))


FAKES = {"speex_encoder_ctl": lambda mu: 0, "speex_bits_reset": lambda mu: None, "speex_encode_int": encode_frame,
         "speex_bits_write": bits_write, "CL_WriteVoicePacket": lambda mu: None, "CL_VoiceTransmit": lambda mu: None,
         "WebM_Stream_QueueVoiceAudio": queue_audio}
OBSERVE = {"speex_encoder_ctl": "qiq", "speex_bits_reset": "q", "speex_encode_int": "q", "speex_bits_write": "qqi",
           "CL_WriteVoicePacket": "i", "CL_VoiceTransmit": "i", "WebM_Stream_QueueVoiceAudio": "qqi"}


def dvar(w, slot, kind, value):
    """A dvar_t at DVARS + 0x80 * slot: type at 0x18, value at 0x20 (a string's text at STRINGS + 0x40 * slot)."""
    address = DVARS + 0x80 * slot
    w.write(address, bytes(0x80))
    w.write(address + 0x18, struct.pack("<i", kind))
    if kind == 1:
        w.write(address + 0x20, struct.pack("<B", value))
    elif kind == 2:
        w.write(address + 0x20, struct.pack("<f", value))
    elif kind in (6, 7):
        w.write(address + 0x20, struct.pack("<i", value))
    else:
        w.write(STRINGS + 0x40 * slot, value.encode() + b"\0")
        w.write(address + 0x20, struct.pack("<Q", STRINGS + 0x40 * slot))
    return address


def setup(build, p):
    def run(w):
        S.update(p=p, m=w.m, clock=p["clock"], sleeps=0, sizes=list(p["sizes"]), fill=0x30)
        w.write(LOG, bytes(8))
        g = lambda name: va(build, name)
        # the block
        samples = p["samples"]
        w.write(BLOCK, struct.pack(f"<{len(samples)}h", *samples) if samples else b"")
        w.write(HEAP, struct.pack("<Qiiiiiiii", BLOCK, p["bytes"], p["count"], p["bps"], 16000, 0, 1, 0x5A5A, 0))
        w.write(g("voice_current_scaler"), struct.pack("<f", p["scaler"]))
        w.write(g("voice_current_voicelevel"), struct.pack("<f", 123.0))
        # the WebM stream
        w.write(g("store_webmStream"), struct.pack("<Q", STREAM if p["stream"] else 0))
        w.write(g("store_webmStreamState"), struct.pack("<i", p["streamState"]))
        w.write(g("store_webmHeap"), struct.pack("<Q", 0x4EA90000))
        w.write(STREAM_FIELDS, struct.pack("<ii", 1 if p["writerYields"] else 0, 0))
        # cl_voice, the talk key, the queue
        w.write(g("cl_voice"), struct.pack("<Q", dvar(w, 0, *p["clVoice"]) if p["clVoice"] else 0))
        kb = g("playersKb") + 0x2C * 0x18
        w.write(kb + 0x10, struct.pack("<B", p["talk"]))
        q = g("cl_voiceCommunication")
        w.write(q + 0xA28, struct.pack("<ii", p["queued"], p["lastTransmit"]))
        w.write(g("sys_timeBase"), struct.pack("<i", p["timeBase"]))
        w.write(g("initialized"), struct.pack("<i", p["clockStarted"]))
        # the encoder
        w.write(g("g_frame_size"), struct.pack("<i", p["frame"]))
        w.write(g("g_encoder"), struct.pack("<Q", ENCODER))
        w.write(g("g_encoder_quality"), struct.pack("<i", p["oldQuality"]))
        w.write(g("sv_voiceQuality"), struct.pack("<Q", dvar(w, 1, *p["quality"]) if p["quality"] else 0))
        w.write(g("enc_buffer_pos"), struct.pack("<i", p["encPos"]))
        w.write(g("samples_in_partial_audio_buffer"), struct.pack("<i", p["partial"]))
        w.write(g("partial_audio_buffer"), struct.pack("<64h", *range(-32, 32)))
    return run


def params():
    r = random.Random(0x14034C1B0)
    base = dict(samples=[100, -200, 3000, -32768, 32767, 7, -7, 0] * 40, bytes=640, count=320, bps=2, scaler=1.0,
                stream=False, streamState=2, writerYields=0, clVoice=(1, 1), talk=1, queued=0, lastTransmit=0,
                timeBase=0, clockStarted=1, clock=1000, step=1, frame=160, oldQuality=8, quality=(6, 8), encPos=0,
                partial=0, sizes=[20, 20, 20])
    out = [dict(base)]
    for change in ({"bps": 1}, {"count": 0}, {"count": -1}, {"scaler": 1.5}, {"scaler": 0.25}, {"scaler": -2.0},
                   {"stream": True}, {"stream": True, "streamState": 1}, {"stream": True, "writerYields": 3},
                   {"stream": True, "bytes": 0x1001}, {"stream": True, "bytes": 0x1000},
                   {"clVoice": None}, {"clVoice": (1, 0)}, {"clVoice": (0, "1")}, {"clVoice": (0, "0")},
                   {"talk": 0}, {"talk": 0, "queued": 3}, {"frame": 0}, {"frame": -5}, {"bytes": 0},
                   {"frame": 400}, {"frame": 161}, {"frame": 100}, {"partial": 30}, {"partial": 158},
                   {"partial": 200}, {"partial": 30, "frame": 300}, {"quality": None}, {"quality": (6, 3)},
                   {"quality": (7, 8)}, {"quality": (1, 1)}, {"quality": (2, 4.9)}, {"quality": (0, "10")},
                   {"sizes": [0, 0, 0]}, {"sizes": [255, 256, -1]}, {"sizes": [1, 300, 2]}, {"encPos": 0x800},
                   {"queued": 9}, {"queued": 8, "lastTransmit": 990}, {"lastTransmit": 801}, {"lastTransmit": 800},
                   {"clockStarted": 0}, {"timeBase": 500, "lastTransmit": 300}):
        out.append(dict(base, **change))
    for _ in range(80):
        count = r.randrange(0, 600)
        p = dict(base, samples=[r.randrange(-32768, 32768) for _ in range(count)], count=count, bytes=count * 2,
                 scaler=r.choice([1.0, 0.5, 1.5, 0.0]), stream=r.random() < 0.5, writerYields=r.choice([0, 0, 2]),
                 talk=r.choice([0, 1, 1]), queued=r.randrange(0, 10), lastTransmit=r.choice([0, 850, 990, 1000]),
                 frame=r.choice([0, 80, 160, 320, 640]), partial=r.choice([0, 0, 10, 150, 300]),
                 quality=r.choice([(6, 8), (6, 2), (2, 7.5), (0, "4"), None]), encPos=r.choice([0, 0, 0x100]),
                 sizes=[r.choice([0, 1, 20, 38, 255, 256]) for _ in range(12)], step=r.choice([0, 1, 50, 250]))
        out.append(p)
    return out


def by_build(build):
    return {"imports": IMPORTS, "fakes": FAKES, "observe": OBSERVE,
            "inputs": [{"args": [HEAP], "setup": setup(build, p)} for p in params()]}


CASES = [{"name": "Record_QueueAudioDataForEncoding", "ret": "int", "builds": BUILDS, "inputs": [],
          "by_build": {b: by_build(b) for b in BUILDS}}]
