"""P0102 and P0103 (B0194 to B0197): voice chat is Opus at 48 kHz, with a decoder for each player and less delay.

A driver plays the game's part around the whole voice path, frame by frame on one clock: Voice_Init, the microphone,
Voice_GetLocalVoiceData, and on the other side Voice_IncomingVoiceData_Platform and Sound_SampleFrame. In the enhanced
build (P0193) the driver is the sound devices' threads too: it hands VoiceMic_Capture what the microphone hears and
keeps what VoiceMixer_Render plays, 2 ms at a time (the threads themselves: test_voice_wasapi.py). For the original it
stands in for DirectSound: a capture buffer it fills, and a playback buffer per player, whose cursor it moves and whose
sound it keeps. Only CL_WriteVoicePacket is stood in for: it hands over the messages. The same driver runs the
original's path (its own Speex, at its own 16 kHz), so the faults and the delay the patches are about are measured, not
assumed.
"""
import functools
import math
import random
import struct

import numpy as np

import symbols
import unicorn.x86_const as X
import x64_driver
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0102"  # and P0103

RATE, FRAME_MS = 48000, 16  # the test's sound; the game's frame
MESSAGE_ROOM = 0x4EC - 8    # CL_WriteVoicePacket's buffer less its header

DRIVER_SOURCE = r"""
typedef unsigned char u8; typedef short s16; typedef unsigned int u32; typedef long long s64; typedef unsigned long long u64;
typedef struct Job Job; typedef struct Buffer Buffer;
struct Buffer { void **vtbl; Job *job; u8 *data; u32 bytes, rate, cursor, playing, frequency; s64 fraction; s16 *out; };
typedef struct { u32 size, flags, bytes, reserved; u8 *format; } Desc;
struct Job {
    int mode, frames, frameMs, now;
    u8 (*init)(void); int (*local)(void *, int, void *); int (*incoming)(void *, int, u8 *, int); void (*sample)(void *);
    void **samples; int talkers, packets; u8 *schedule; s16 *mic; int micCount, hitchAt; s16 *out; u8 *ring;
    int captureRate, playbackRate, hitchMs, returned; void *vtbl[24]; struct { void **vtbl; Job *job; } device;
    Buffer buffers[20]; int made;
};
typedef struct { int format, channels, rate; } Device;
typedef struct { void (*playOpen)(int); void (*render)(void *, int, Device *);
                 void (*micOpen)(int); void (*capture)(void *, int, Device *);
                 void (*shutdown)(void); } Threads;  /* none: DirectSound */
static u32 Nothing(void) { return 0; }
static u32 Lock(Buffer *b, u32 at, u32 n, void **p1, u32 *n1, void **p2, u32 *n2, u32 flags) {
    if (at >= b->bytes || n == 0 || n > b->bytes) return 0x80070057;
    u32 first = b->bytes - at; if (first > n) first = n;
    *p1 = b->data + at; *n1 = first; *p2 = n > first ? b->data : 0; *n2 = n - first; return 0;
}
static u32 Position(Buffer *b, u32 *a, u32 *c) { *a = b->cursor; *c = b->cursor; return 0; }
static u32 Play(Buffer *b, u32 x, u32 y, u32 flags) { b->playing = 1; return 0; }
static u32 Start(Buffer *b, u32 flags) { b->playing = 1; return 0; }
static u32 Stop(Buffer *b) { b->playing = 0; return 0; }
static u32 SetPosition(Buffer *b, u32 at) { b->cursor = at; b->fraction = 0; return 0; }
static u32 SetFrequency(Buffer *b, u32 f) { b->frequency = f; return 0; }
static u32 Make(Buffer **device, Desc *d, Buffer **out, void *outer) {
    Job *j = (Job *)device[1]; Buffer *b = &j->buffers[j->made];
    b->job = j; b->bytes = d->bytes; b->rate = *(u32 *)(d->format + 4); b->frequency = b->rate; b->cursor = 0;
    b->data = j->ring + 0x30000 * j->made; b->playing = 0; b->vtbl = j->vtbl;
    b->out = d->flags && j->made < j->talkers ? j->out + (u64)j->made * j->frames * j->frameMs * 48 : 0;
    if (d->flags) j->playbackRate = b->rate; else j->captureRate = b->rate;
    j->made++; *out = b; return 0;
}
/* capture buffers have their own Start, Stop and Unlock slots */
static u32 MakeCapture(Buffer **device, Desc *d, Buffer **out, void *outer) {
    u32 r = Make(device, d, out, outer); Job *j = (Job *)device[1];
    void **v = (void **)(j->ring + 0x30000 * 19); for (int i = 0; i < 24; i++) v[i] = Nothing;
    v[4] = Position; v[8] = Lock; v[9] = Start; v[10] = Stop; v[11] = Nothing; (*out)->vtbl = v; return r;
}
int Run(Job *j) {
    for (int i = 0; i < 24; i++) j->vtbl[i] = Nothing;
    j->vtbl[4] = Position; j->vtbl[11] = Lock; j->vtbl[12] = Play; j->vtbl[13] = SetPosition;
    j->vtbl[17] = SetFrequency; j->vtbl[18] = Stop; j->vtbl[19] = Nothing;
    void **sound = (void **)(j->ring + 0x30000 * 19 + 0x200), **capture = sound + 16;
    for (int i = 0; i < 16; i++) sound[i] = capture[i] = Nothing;
    sound[3] = Make; capture[3] = MakeCapture;
    u64 *devices = (u64 *)(j->ring + 0x30000 * 19 + 0x400);
    devices[0] = (u64)sound; devices[1] = (u64)j; devices[2] = (u64)capture; devices[3] = (u64)j;
    Threads *own = (Threads *)((u8 *)j + 0x8000); Device device = {2, 1, 48000}; s64 spoken = 0;
    if (!own->render) own = 0;
    if (own) { own->playOpen(48000); own->micOpen(48000); j->captureRate = j->playbackRate = 48000; }
    j->init();
    Buffer *mic = 0; u8 *at = j->schedule; int next = 0; s64 heard = 0;
    if (j->mode == 0) j->local(0, 0, 0);
    if (j->mode == 0 && !own) mic = &j->buffers[j->made - 1];
    for (int f = 0; f < j->frames; f++) {
        int ms = j->frameMs + (f == j->hitchAt ? j->hitchMs : 0);
        if (mic) {
            int n = ms * mic->rate / 1000, step = 48000 / mic->rate;
            for (int i = 0; i < n; i++, heard += step) {
                *(s16 *)(mic->data + mic->cursor) = heard < j->micCount ? j->mic[heard] : 0;
                mic->cursor = (mic->cursor + 2) % mic->bytes;
            }
        }
        for (int i = 0; own && i < ms; i += 2) {
            s16 block[96];
            for (int k = 0; k < 96; k++, spoken++) block[k] = spoken < j->micCount ? j->mic[spoken] : 0;
            if (j->mode == 0) own->capture(block, 96, &device);
            if (i < j->frameMs) own->render(j->out + (u64)(f * j->frameMs + i) * 48, 96, &device);
            else own->render(block, 96, &device);
        }
        for (int t = 0; !own && t < j->talkers; t++) {
            Buffer *b = &j->buffers[t]; s16 *out = b->out + (u64)f * j->frameMs * 48;
            for (int i = 0; b->playing && i < j->frameMs * 48; i++) {
                out[i] = *(s16 *)(b->data + b->cursor);
                b->fraction += b->frequency;
                while (b->fraction >= 48000) { b->fraction -= 48000; b->cursor = (b->cursor + 2) % b->bytes; }
            }
        }
        j->now += ms;
        if (j->mode == 0) j->local(0, 0, 0);
        for (; next < j->packets && *(int *)at <= j->now; next++, at += 268)
            j->returned += j->incoming(0, *(int *)(at + 4), at + 12, *(int *)(at + 8));
        for (int t = 0; t < j->talkers; t++) j->sample(j->samples[t]);
    }
    if (own && own->shutdown) {  /* the sound restarted, as snd_restart does */
        own->shutdown();
        own->shutdown();  /* it has nothing left to do */
        j->init(); j->local(0, 0, 0);
    }
    return j->made;
}
"""

# mapped on first use, and not rolled back after a call: each run starts it anew
AREA, AREA_SIZE = 0x50000000, 0x1000000
JOB, SCHEDULE, MIC, OUT, RINGS, MALLOC = (AREA + o for o in (0, 0x10000, 0x100000, 0x300000, 0x800000, 0xD00000))
JOB_FORMAT = "<iiii4QQiiQQiiQQiiii"
REGISTER = {"t6mp_msstore": 0x14046C1A0, "t6zm_msstore": 0x14046CE90}  # Dvar_RegisterVariant, inlined callers' target
FIND = {"t6mp_msstore": 0x14046B8B0, "t6zm_msstore": 0x14046C5A0}
FUNCTIONS = ("Voice_Init", "Voice_GetLocalVoiceData", "Voice_IncomingVoiceData_Platform", "Sound_SampleFrame")
DVARS = {"winvoice_mic_mute": (1, 0), "winvoice_mic_reclevel": (6, 0xFFFF), "winvoice_save_voice": (1, 0),
         "winvoice_mic_scaler": (2, 1.0), "winvoice_loopback": (1, 0), "winvoice_voice_level": (6, 255),
         "cl_voice": (1, 1), "sv_voiceQuality": (6, 3)}


def arg(mu, i):
    return mu.reg_read((X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)[i])


def real(function, count=1):
    """An import on doubles."""
    def run(m, mu):
        v = [struct.unpack("<d", struct.pack("<Q", mu.reg_read(r) & (1 << 64) - 1))[0]
             for r in (X.UC_X86_REG_XMM0, X.UC_X86_REG_XMM1)[:count]]
        mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", function(*v)))[0])
    return run


class Run:
    def __init__(self, ctx, enhanced, mic=None, schedule=(), talkers=1, ms=1000, talk=1, hitch=(-1, 0), quality=3,
                 restart=False):
        mu = ctx.m.mu
        if not any(low <= AREA <= high for low, high, _ in mu.mem_regions()):
            mu.mem_map(AREA, AREA_SIZE)
        mu.mem_write(AREA, bytes(AREA_SIZE))
        find = ctx.enhanced if enhanced else ctx.original
        code, entry = x64_driver.build(DRIVER_SOURCE, "Run", 0x2000)
        self.messages, self.at, self.live = [], MALLOC, {}
        va = lambda name: symbols.resolve(ctx.build, name)[0]
        voice_out = va("?cl_voiceCommunication@@3PAUvoiceCommunication_t@@A")
        frames = ms // FRAME_MS
        clock = lambda: struct.unpack("<i", mu.mem_read(JOB + 12, 4))[0]
        dvars = {name: OBJECTS + 0x100000 + 0x80 * i for i, name in enumerate(DVARS)}

        def malloc(m, mu):
            size = arg(mu, 0)
            assert self.at + size < AREA + AREA_SIZE
            mu.mem_write(self.at, b"\xA5" * size)  # never zeroed for the caller
            mu.reg_write(X.UC_X86_REG_RAX, self.at)
            self.live[self.at] = size
            self.at += size + 47 & ~15

        def free(m, mu):
            assert not arg(mu, 0) or self.live.pop(arg(mu, 0), None)

        def device(offset):
            def run(m, mu):
                m.program_write(arg(mu, 1), struct.pack("<Q", RINGS + 0x30000 * 19 + 0x400 + offset))
                mu.reg_write(X.UC_X86_REG_RAX, 0)
            return run

        def register(mu):
            return dvars[bytes(mu.mem_read(arg(mu, 0), 64)).split(b"\0")[0].decode()]

        def privilege(mu):
            ctx.m.program_write(arg(mu, 2), struct.pack("<i", 0))
            return 1

        def write_packets(mu):
            count = struct.unpack("<i", mu.mem_read(voice_out + 0xA28, 4))[0]
            packets = []
            for i in range(count):
                raw = bytes(mu.mem_read(voice_out + 0x104 * i, 0x104))
                packets.append(raw[:struct.unpack_from("<i", raw, 256)[0]])
            self.messages.append((clock(), packets))

        def now(m, mu):
            mu.reg_write(X.UC_X86_REG_RAX, clock())

        def nothing(m, mu):
            mu.reg_write(X.UC_X86_REG_RAX, 0)
        crt = "api-ms-win-crt-"
        def thread(m, mu):
            mu.reg_write(X.UC_X86_REG_RAX, 0x1230)  # a handle; the driver does the thread's work
            self.threads += 1

        def wait(m, mu):
            self.stopped += 1  # for a thread to end: it has
            mu.reg_write(X.UC_X86_REG_RAX, 0)
        self.threads = self.stopped = 0
        ctx.imports({
            "kernel32.dll!CreateThread": (thread, 6), "kernel32.dll!WaitForSingleObject": (wait, 2),
            **{f"kernel32.dll!{n}": (lambda m, mu: mu.reg_write(X.UC_X86_REG_RAX, 0x1230), c) for n, c in (
                ("CreateEventA", 4), ("ResetEvent", 1), ("SetEvent", 1), ("CloseHandle", 1))},
            crt + "heap-l1-1-0.dll!malloc": (malloc, 1), crt + "heap-l1-1-0.dll!free": (free, 1),
            crt + "heap-l1-1-0.dll!calloc": (lambda m, mu: self.calloc(mu), 2),
            "winmm.dll!timeGetTime": (now, 0), "user32.dll!GetDesktopWindow": (nothing, 0),
            "winmm.dll!mixerGetNumDevs": (nothing, 0), "winmm.dll!waveInGetNumDevs": (nothing, 0),
            "dsound.dll!#6": (device(16), 3), "dsound.dll!#11": (device(0), 3),
            **{f"{crt}math-l1-1-0.dll!{n}": (real(f, c), c) for n, f, c in (
                ("exp", math.exp, 1), ("log", math.log, 1), ("log10", math.log10, 1), ("sqrt", math.sqrt, 1),
                ("cos", math.cos, 1), ("sin", math.sin, 1), ("acos", math.acos, 1), ("floor", math.floor, 1),
                ("ceil", math.ceil, 1), ("pow", math.pow, 2))}})
        fakes = {**ctx.hooks({"_Dvar_RegisterBool": register, "_Dvar_RegisterInt": register,
                              "_Dvar_RegisterFloat": register, "Live_CheckPrivilege": privilege,
                              "CL_WriteVoicePacket": write_packets}),
                 REGISTER[ctx.build]: register, FIND[ctx.build]: lambda mu: 0}

        def setup(w):
            w.code(OBJECTS, code)
            for name, (kind, value) in DVARS.items():
                value = quality if name == "sv_voiceQuality" else value
                w.write(dvars[name] + 0x18, struct.pack("<i", kind))
                w.write(dvars[name] + 0x20, struct.pack("<f" if kind == 2 else "<i", value))
            w.ptr(va("?cl_voice@@3PBUdvar_t@@B"), dvars["cl_voice"])
            w.ptr(va("?sv_voiceQuality@@3PBUdvar_t@@B"), dvars["sv_voiceQuality"])
            w.u8(va("t6s@client/cl_input.cpp@@playersKb") + 0x2C * 0x18 + 0x10, talk)
            w.u32(va("t6s@win32/win_shared.cpp@Sys_Milliseconds@initialized"), 1)
        body = b"".join(struct.pack("<iii256s", when, who, len(p), p) for when, who, p in schedule)
        assert len(body) < MIC - SCHEDULE and 2 * 48 * ms * talkers < RINGS - OUT
        mic_data = b"" if mic is None else np.asarray(mic, "<i2").tobytes()
        mu.mem_write(SCHEDULE, body)
        mu.mem_write(MIC, mic_data)
        mu.mem_write(JOB, struct.pack(JOB_FORMAT, int(mic is None), frames, FRAME_MS, 1000, *(find(f) for f in FUNCTIONS),
                                      va("t6s@win32/win_voice.cpp@@s_clientSamples"), talkers, len(schedule), SCHEDULE,
                                      MIC, len(mic_data) // 2, hitch[0], OUT, RINGS, 0, 0, hitch[1], 0))
        mu.mem_write(JOB + 0x8000, struct.pack("<4Q", *(ctx.enhanced(f) for f in (
            "VoiceMixer_Open", "VoiceMixer_Render", "VoiceMic_Open", "VoiceMic_Capture"))) if enhanced else bytes(32))
        mu.mem_write(JOB + 0x8020, struct.pack("<Q", ctx.original("Voice_Shutdown") if restart else 0))
        self.result = ctx.m.call(OBJECTS + entry, [JOB], "int", setup, fakes, limit=0)
        assert not isinstance(self.result[0], str), self.result[0]
        tail = struct.unpack(JOB_FORMAT, mu.mem_read(JOB, struct.calcsize(JOB_FORMAT)))
        self.capture_rate, self.playback_rate, _, self.returned = tail[-4:]
        count = frames * FRAME_MS * 48
        self.out = [np.frombuffer(bytes(mu.mem_read(OUT + 2 * count * t, 2 * count)), "<i2").astype(float)
                    for t in range(1 if enhanced else talkers)]  # the enhanced build mixes the players itself

    def calloc(self, mu):
        size = arg(mu, 0) * arg(mu, 1)
        mu.mem_write(self.at, bytes(size))
        mu.reg_write(X.UC_X86_REG_RAX, self.at)
        self.live[self.at] = size
        self.at += size + 47 & ~15

    def packets(self, talker=0, late=0):
        return [(when + late, talker, p) for when, message in self.messages for p in message]


@functools.lru_cache(None)
def speech(ms, seed=1, top=11000):
    """Speech-like sound: a gliding voice of harmonics up to `top` Hz, in syllables, with noise between."""
    rnd = np.random.default_rng(seed)
    t = np.arange(ms * 48) / RATE
    pitch = 120 + 40 * seed + 30 * np.sin(2 * np.pi * 2.3 * t + seed)
    phase = 2 * np.pi * np.cumsum(pitch) / RATE
    voice = sum(np.sin(k * phase + k * k) / k ** 0.9 for k in range(1, int(top / 220)))
    loud = np.clip(np.sin(2 * np.pi * 3.1 * t + seed) + 0.6, 0.05, 1)
    out = voice * loud + 0.02 * rnd.standard_normal(len(t))
    return (out / np.abs(out).max() * 14000).astype(np.int16)


def delay_and_match(sent, heard):
    """(delay in ms of `heard` after `sent`, their correlation there) from 300 Hz, above the filter for rumble that
    shifts the lowest tones, to 5 kHz; higher, a codec keeps how the sound is spread, not its waveform."""
    a, b = np.asarray(sent, float), heard[:len(sent)]
    n = 1 << (len(a) + len(b)).bit_length()
    keep = np.abs(np.fft.rfftfreq(n, 1 / RATE) - 2650) < 2350
    fa, fb = np.fft.rfft(a, n) * keep, np.fft.rfft(b, n) * keep
    cross = np.fft.irfft(fb * np.conj(fa), n)[:RATE // 2]
    a, b = np.fft.irfft(fa, n)[:len(a)], np.fft.irfft(fb, n)[:len(b)]
    lag = int(np.argmax(cross))
    a, b = a[:len(b) - lag], b[lag:]
    return lag / 48, float(np.dot(a, b) / math.sqrt(np.dot(a, a) * np.dot(b, b) + 1e-9))


def spectral_match(sent, heard, lag_ms, top):
    """Correlation of the two sounds' spectra over time up to `top` Hz: how alike they sound, whatever the phase."""
    lag = int(lag_ms * 48)
    a, b = np.asarray(sent, float)[:len(heard) - lag], heard[lag:lag + len(sent)]
    n = min(len(a), len(b)) // 960
    s = [np.log10(np.abs(np.fft.rfft(x[:n * 960].reshape(n, 960) * np.hanning(960)))[:, 4:top // 50] + 100).ravel()
         for x in (a, b)]
    return float(np.corrcoef(*s)[0, 1])


MS = 960
_cache = {}


def sending(ctx, enhanced, seed=1):
    key = ctx.build, enhanced, seed
    if key not in _cache:
        _cache[key] = Run(ctx, enhanced, mic=speech(MS, seed), ms=MS)
    return _cache[key]


def check_sent_at_once_at_64_kbit(ctx):
    run = sending(ctx, True)
    assert run.capture_rate == RATE == run.playback_rate, (run.capture_rate, run.playback_rate)
    packets = run.packets()
    assert len(packets) == MS // 20, len(packets)
    assert [p[0] for _, _, p in packets] == list(range(len(packets))), "sequence numbers"
    assert all(2 <= len(p) <= 254 for _, _, p in packets)
    rate = sum(len(p) - 1 for _, _, p in packets) * 8 / (MS / 1000)
    assert 50000 < rate < 72000, rate
    for i, (when, _, _) in enumerate(packets):  # sent in the game frame that captured its last sample
        assert 0 <= when - 1000 - 20 * (i + 1) < FRAME_MS, (i, when)


def check_frames_stay_out_of_the_exes_buffer(ctx):
    """partial_audio_buffer has room for the original's frames only: in Zombies a dvar pointer is 704 samples in."""
    buffer = symbols.resolve(ctx.build, "?partial_audio_buffer@@3PAFA")[0]
    written = lambda run: [a for a in run.result[2] if buffer <= a < buffer + 2 * 960]
    assert not written(sending(ctx, True)), "Opus's frames are written over what follows the buffer"
    assert written(sending(ctx, False)), "the original doesn't use it either: no test"


def check_heard_clearly_and_sooner(ctx):
    sent = speech(MS)
    run = Run(ctx, True, schedule=sending(ctx, True).packets(), ms=MS + 320)
    delay, match = delay_and_match(sent, run.out[0])
    assert match > 0.97, match
    assert delay < 125, delay
    assert spectral_match(sent, run.out[0], delay, 11000) > 0.9
    # the original, by the same measure
    first = sending(ctx, False)
    assert first.capture_rate == 16000 == first.playback_rate
    old = Run(ctx, False, schedule=first.packets(), ms=MS + 320)
    old_delay, _ = delay_and_match(sent, old.out[0])
    assert old_delay > delay + 60, (old_delay, delay)


def check_silence_after_the_last_word(ctx):
    """B0197: longer than the buffer, so the original's holds old sound where this one's ends."""
    packets = sending(ctx, True).packets()
    again = packets + [(when + MS, who, bytes([p[0] + len(packets) & 255]) + p[1:]) for when, who, p in packets[:-3]]
    end = max(when for when, _, _ in again) - 1000
    run = Run(ctx, True, schedule=again, ms=2 * MS + 320)
    after = run.out[0][(end + 160) * 48:]
    assert len(after) > 4800 and not after.any(), np.abs(after).max()
    last = np.flatnonzero(run.out[0])[-1] / 48
    assert last > end + 40, (last, end)


def check_lost_packets_are_made_up_for(ctx):
    sent = speech(MS)
    packets = sending(ctx, True).packets()
    kept = [p for i, p in enumerate(packets) if i % 9 != 5 and i not in (20, 21)]
    assert len(packets) - len(kept) >= 7
    run = Run(ctx, True, schedule=kept, ms=MS + 320)
    delay, match = delay_and_match(sent, run.out[0])
    assert delay < 125 and match > 0.85, (delay, match)
    whole = Run(ctx, True, schedule=packets, ms=MS + 320).out[0]
    assert abs(np.flatnonzero(run.out[0])[-1] - np.flatnonzero(whole)[-1]) < 48 * 25, "sound left out"
    # twice, or after a later one: played once
    twice = [q for p in packets for q in (p, p)]
    assert np.array_equal(Run(ctx, True, schedule=twice, ms=MS + 320).out[0], whole)


def check_players_talking_at_once(ctx):
    """B0194: the original's one decoder mixes them up."""
    for enhanced in (True, False):
        a, b = sending(ctx, enhanced, 1).packets(0), sending(ctx, enhanced, 2).packets(1)
        alone = Run(ctx, enhanced, schedule=a, ms=MS + 320).out[0]
        both = sorted(a + b, key=lambda p: p[0])
        together = Run(ctx, enhanced, schedule=both, talkers=2, ms=MS + 320).out
        if enhanced:
            other = Run(ctx, enhanced, schedule=b, talkers=2, ms=MS + 320).out[0]
            assert np.abs(other).max() > 5000
            assert np.abs(together[0] - (alone + other)).max() <= 1.5, "not the sum of what each said"
        else:
            assert together[1].any()
            assert np.abs(alone).max() > 5000
            _, match = delay_and_match(alone, together[0])
            assert match < 0.7, f"the original kept them apart ({match}): no test"


def check_long_frames_fit_the_message(ctx):
    """A 700 ms hitch hands over 35 frames at once: every message fits CL_WriteVoicePacket's buffer."""
    run = Run(ctx, True, mic=speech(1920, 3), ms=MS, hitch=(20, 700), quality=9)
    sizes = [sum(len(p) + 1 for p in message) for _, message in run.messages]
    assert max(len(message) for _, message in run.messages) > 3
    assert max(sizes) <= MESSAGE_ROOM and max(len(m) for _, m in run.messages) <= 10, sizes
    assert len(run.packets()) == (MS + 700) // 20, len(run.packets())
    heard = Run(ctx, True, schedule=run.packets(), ms=MS + 1024).out[0]
    # and what came in late doesn't leave the player behind for good
    last = np.flatnonzero(heard)[-1] / 48
    assert last < MS + 700 + 450, last


def check_nothing_sent_without_the_key(ctx):
    run = Run(ctx, True, mic=speech(MS), ms=160, talk=0)
    assert not run.messages


def check_bad_packets(ctx):
    rnd = random.Random(90)
    good = sending(ctx, True).packets()
    bad = []
    for i in range(300):
        kind = i % 3
        if kind == 0:
            p = bytes(rnd.randrange(256) for _ in range(rnd.randrange(1, 255)))
        else:
            p = bytearray(good[rnd.randrange(len(good))][2])
            if kind == 1:
                p = p[:rnd.randrange(1, len(p))]
            else:
                for _ in range(4):
                    p[rnd.randrange(1, len(p))] = rnd.randrange(256)
        bad.append((1000 + i * 3, i % 2, bytes(p)))
    run = Run(ctx, True, schedule=bad, talkers=2, ms=MS)
    assert run.returned == sum(len(p) for _, _, p in bad)  # each was taken, none crashed


def check_the_sound_restarts(ctx):
    """The exe's own Voice_Shutdown finds our objects where it expects DirectSound's, and stops both threads."""
    run = Run(ctx, True, mic=speech(MS), ms=160, restart=True)
    assert (run.threads, run.stopped) == (4, 2), (run.threads, run.stopped)


CHECKS = [check_sent_at_once_at_64_kbit, check_frames_stay_out_of_the_exes_buffer,
          check_heard_clearly_and_sooner, check_silence_after_the_last_word,
          check_lost_packets_are_made_up_for, check_players_talking_at_once, check_long_frames_fit_the_message,
          check_nothing_sent_without_the_key, check_bad_packets, check_the_sound_restarts]
