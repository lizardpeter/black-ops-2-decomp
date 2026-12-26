"""P0195: voice chat's threads and Windows' sound devices (enhanced/groupvoice/voice_wasapi.cpp).

The thread's own code runs against made-up devices (IMMDeviceEnumerator, IMMDevice, IAudioClient3 and the clients under
it, compiled into a driver), with WaitForMultipleObjects playing a script: the device is ready, another device became
the default one, nothing happened, stop. Shown: the shortest period the driver has is what the stream is opened with;
what happens when another program holds the device to a period of its own, when there is no IAudioClient3, when its
shortest period can't be had, and when the device goes away; that no more than two periods wait in the device; and that
every interface and block of memory is given back, whatever happened.
"""
import math
import struct

import unicorn.x86_const as X
import x64_driver
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0195"

DRIVER_SOURCE = r"""
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
typedef struct Job Job; typedef struct { void **vtbl; Job *job; int refs; int kind; } Object;
struct Job {
    int (*start)(void); u32 (*thread)(void *); void *argument;
    int hasClient3, least, usual, lockedTo, refuseShort, goneAfter, noDevice, channels, rate, bits, isFloat, buffer;
    /* what happened */
    int opened, period, flags, usualOpens, triedPeriods, waiting, mostWaiting, frames, starts, stops, live, mostAsked;
    int watchers, handles, lateCalls, activates, captured, recordingBuffer;
    void *watcher; int level, packets;  /* level: a float's bits */
    void *tables[6][24]; Object objects[64]; int made; u8 wave[64]; u8 data[0x20000];
};
enum { ENUMERATOR, DEVICE, CLIENT, RENDERER, CAPTURER };
static u32 Bad(void) { return 0x80004005; }
static Object *Make(Job *j, int kind) {
    Object *o = &j->objects[j->made++ & 63]; o->vtbl = j->tables[kind]; o->job = j; o->refs = 1; o->kind = kind; j->live++; return o;
}
static u32 AddRef(Object *o) { return ++o->refs; }
static u32 Release(Object *o) { if (--o->refs == 0) o->job->live--; if (o->refs < 0) o->job->lateCalls++; return o->refs; }
static u32 Endpoint(Object *o, int flow, int role, Object **out) {
    if (o->job->noDevice-- > 0) { *out = 0; return 0x80070490; }
    *out = Make(o->job, DEVICE); return 0;
}
static u32 Watch(Object *o, void *w) { o->job->watchers++; o->job->watcher = w; return 0; }
static u32 Unwatch(Object *o, void *w) { o->job->watchers -= w == o->job->watcher; return 0; }
static u32 Activate(Object *o, u32 *id, u32 context, void *p, Object **out) {
    Job *j = o->job; j->activates++;
    if (id[0] == 0x7ED4EE07 && !j->hasClient3) { *out = (Object *)0x1234; return 0x80004002; }
    *out = Make(j, CLIENT); return 0;
}
static u32 Mix(Object *o, u8 **out) { *out = o->job->wave; o->job->handles++; return 0; }
static u32 Periods(Object *o, void *w, u32 *usual, u32 *step, u32 *least, u32 *most) {
    *usual = o->job->usual; *step = 16; *least = o->job->least; *most = o->job->usual; return 0;
}
static u32 Current(Object *o, u8 **wave, u32 *period) { *wave = o->job->wave; o->job->handles++; *period = o->job->lockedTo; return 0; }
static u32 InitializeShort(Object *o, u32 flags, u32 period, void *w, void *s) {
    Job *j = o->job; j->triedPeriods++;
    if (j->lockedTo && (int)period != j->lockedTo) return 0x88890028;
    if (j->refuseShort) return 0x88890021;
    j->opened++; j->period = period; j->flags = flags; j->waiting = 0; return 0;
}
static u32 Initialize(Object *o, u32 mode, u32 flags, long long buffer, long long period, void *w, void *s) {
    Job *j = o->job; if (mode || period) return 0x80070057;
    j->recordingBuffer = (int)buffer; j->opened++; j->usualOpens++; j->period = j->usual; j->flags = flags; j->waiting = 0; return 0;
}
static u32 BufferSize(Object *o, u32 *n) { *n = o->job->buffer; return 0; }
static u32 DevicePeriod(Object *o, long long *a, long long *b) { *a = 10000000LL * o->job->usual / o->job->rate; *b = 30000; return 0; }
static u32 Padding(Object *o, u32 *n) {
    Job *j = o->job; if (j->goneAfter && ++j->packets == j->goneAfter) return 0x88890004;
    *n = j->waiting; return 0;
}
static u32 Start(Object *o) { o->job->starts++; return 0; }
static u32 Stop(Object *o) { o->job->stops++; return 0; }
static u32 SetHandle(Object *o, void *h) { return h ? 0 : 0x80070057; }
static u32 Service(Object *o, u32 *id, Object **out) { *out = Make(o->job, id[0] == 0xF294ACFC ? RENDERER : CAPTURER); return 0; }
static u32 GetRender(Object *o, u32 frames, u8 **out) {
    if (frames > (u32)(o->job->buffer - o->job->waiting)) return 0x88890006;
    *out = o->job->data; return 0;
}
static u32 PutRender(Object *o, u32 frames, u32 flags) {
    Job *j = o->job; j->waiting += frames; j->frames += frames; if (j->waiting > j->mostWaiting) j->mostWaiting = j->waiting; return 0;
}
static u32 NextPacket(Object *o, u32 *n) { *n = o->job->packets > 0 ? 128 : 0; return 0; }
static u32 GetCapture(Object *o, u8 **out, u32 *n, u32 *flags, void *a, void *b) {
    int *f = (int *)o->job->data; for (int i = 0; i < 128 * o->job->channels; i++) f[i] = o->job->level;
    *out = o->job->data; *n = 128; *flags = o->job->packets == 1 ? 2 : 0; return 0;  /* the last: silent, whatever it holds */
}
static u32 PutCapture(Object *o, u32 n) { o->job->packets--; o->job->captured += n; return 0; }
int Run(Job *j) {
    for (int k = 0; k < 6; k++) for (int i = 0; i < 24; i++) j->tables[k][i] = i == 1 ? AddRef : i == 2 ? Release : Bad;
    j->tables[ENUMERATOR][4] = Endpoint; j->tables[ENUMERATOR][6] = Watch; j->tables[ENUMERATOR][7] = Unwatch;
    j->tables[DEVICE][3] = Activate;
    void **c = j->tables[CLIENT];
    c[3] = Initialize; c[4] = BufferSize; c[6] = Padding; c[8] = Mix; c[9] = DevicePeriod; c[10] = Start; c[11] = Stop;
    c[13] = SetHandle; c[14] = Service; c[18] = Periods; c[19] = Current; c[20] = InitializeShort;
    j->tables[RENDERER][3] = GetRender; j->tables[RENDERER][4] = PutRender;
    j->tables[CAPTURER][3] = GetCapture; j->tables[CAPTURER][4] = PutCapture; j->tables[CAPTURER][5] = NextPacket;
    u8 *w = j->wave; *(u16 *)w = 0xFFFE; *(u16 *)(w + 2) = j->channels; *(u32 *)(w + 4) = j->rate;
    *(u16 *)(w + 12) = j->channels * j->bits / 8; *(u16 *)(w + 14) = j->bits; *(u16 *)(w + 16) = 22;
    *(u32 *)(w + 24) = j->isFloat ? 3 : 1;
    j->made = 0; Make(j, ENUMERATOR);
    if (!(j->start() & 255)) return -1;
    return j->thread(j->argument);
}
"""
FIELDS = ("hasClient3 least usual lockedTo refuseShort goneAfter noDevice channels rate bits isFloat buffer "
          "opened period flags usualOpens triedPeriods waiting mostWaiting frames starts stops live mostAsked "
          "watchers handles lateCalls activates captured recordingBuffer").split()
assert len(FIELDS) % 2 == 0  # `watcher` follows without a gap
AREA, AREA_SIZE = 0x58000000, 0x40000
STOP, CHANGED, READY, TIMEOUT = 0, 1, 2, 0x102
TABLES = 24 + 4 * len(FIELDS) + 8 + 8
OBJECT = TABLES + 6 * 24 * 8  # the first made: the enumerator
SHORT = dict(hasClient3=1, least=128, usual=480, channels=2, rate=48000, bits=32, isFloat=1, buffer=1056)


def run(ctx, script, capture=False, packets=0, level=0.0, **device):
    """The fields after the thread ended and the length of every wait."""
    mu = ctx.m.mu
    if not any(low <= AREA <= high for low, high, _ in mu.mem_regions()):
        mu.mem_map(AREA, AREA_SIZE)
    mu.mem_write(AREA, bytes(AREA_SIZE))
    code, entry = x64_driver.build(DRIVER_SOURCE, "Run", 0x2000)
    values = {**dict.fromkeys(FIELDS, 0), **SHORT, **device}
    mu.mem_write(AREA, struct.pack("<3Q", ctx.enhanced("VoiceCapture_Start" if capture else "VoicePlayback_Start"), 0, 0) +
                 struct.pack(f"<{len(FIELDS)}i", *(values[f] for f in FIELDS)))
    mu.mem_write(TABLES + AREA - 8, struct.pack("<fi", level, packets))
    script, waits, freed = list(script), [], []
    reg = lambda r: mu.reg_read(r)
    field = lambda name: AREA + 24 + 4 * FIELDS.index(name)

    def answer(value):
        def fn(m, mu):
            mu.reg_write(X.UC_X86_REG_RAX, value)
        return fn

    def create_thread(m, mu):
        mu.mem_write(AREA + 8, struct.pack("<2Q", reg(X.UC_X86_REG_R8), reg(X.UC_X86_REG_R9)))
        mu.reg_write(X.UC_X86_REG_RAX, 0x500)

    def create_instance(m, mu):
        out = struct.unpack("<Q", mu.mem_read(reg(X.UC_X86_REG_RSP) + 0x28, 8))[0]
        m.program_write(out, struct.pack("<Q", AREA + OBJECT))
        mu.reg_write(X.UC_X86_REG_RAX, 0)

    def wait(m, mu):
        waits.append((reg(X.UC_X86_REG_RCX), reg(X.UC_X86_REG_R9) & 0xFFFFFFFF))
        assert script, f"waits on after the script: {waits}"
        event = script.pop(0)
        if event == READY:  # the device played a period
            at = field("waiting")
            left = max(0, struct.unpack("<i", mu.mem_read(at, 4))[0] - struct.unpack("<i", mu.mem_read(field("period"), 4))[0])
            mu.mem_write(at, struct.pack("<i", left))
        mu.reg_write(X.UC_X86_REG_RAX, event)

    def task_free(m, mu):
        if reg(X.UC_X86_REG_RCX):
            freed.append(reg(X.UC_X86_REG_RCX))
    k = "kernel32.dll!"
    ctx.imports({k + "CreateThread": (create_thread, 6), k + "CreateEventA": (answer(0x600), 4),
                 k + "ResetEvent": (answer(1), 1), k + "SetEvent": (answer(1), 1), k + "LoadLibraryA": (answer(0), 1),
                 k + "SetThreadPriority": (answer(1), 2), k + "WaitForMultipleObjects": (wait, 4),
                 "ole32.dll!CoInitializeEx": (answer(0), 2), "ole32.dll!CoUninitialize": (answer(0), 0),
                 "ole32.dll!CoCreateInstance": (create_instance, 5), "ole32.dll!CoTaskMemFree": (task_free, 1),
                 "api-ms-win-crt-math-l1-1-0.dll!sin": (real(math.sin), 1),
                 "api-ms-win-crt-math-l1-1-0.dll!cos": (real(math.cos), 1)})
    result = ctx.m.call(OBJECTS + entry, [AREA], "int", lambda w: w.code(OBJECTS, code), limit=0)
    assert result[0] == 0, result[0]
    assert not script, f"stopped before {script}"
    got = dict(zip(FIELDS, struct.unpack(f"<{len(FIELDS)}i", mu.mem_read(AREA + 24, 4 * len(FIELDS)))))
    # whatever happened: nothing kept, nothing used after it was let go
    assert (got["live"], got["lateCalls"], got["watchers"]) == (0, 0, 0), got
    assert got["handles"] == len(freed), "a format wasn't freed"
    assert got["stops"] >= got["starts"]
    return got, waits


def real(function):
    def fn(m, mu):
        v, = struct.unpack("<d", struct.pack("<Q", mu.reg_read(X.UC_X86_REG_XMM0) & (1 << 64) - 1))
        mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", function(v)))[0])
    return fn


def check_shortest_period(ctx):
    for least in (128, 144, 480):
        got, waits = run(ctx, [READY] * 20 + [STOP], least=least)
        assert (got["opened"], got["usualOpens"], got["period"]) == (1, 0, least), got
        assert got["flags"] == 0x40000  # it sleeps until the device wants more
        assert got["mostWaiting"] == 2 * least and got["frames"] == 22 * least, got
        assert all(n == 3 for n, _ in waits)


def check_other_formats(ctx):
    for rate, channels, bits, is_float in ((44100, 2, 32, 1), (96000, 8, 24, 0), (192000, 1, 16, 0), (48000, 6, 32, 0)):
        got, _ = run(ctx, [READY] * 3 + [STOP], rate=rate, channels=channels, bits=bits, isFloat=is_float)
        assert got["opened"] == 1 and got["frames"] == 5 * 128, got
    got, waits = run(ctx, [STOP], bits=8, isFloat=0)  # none of ours: no sound, and it asks again later
    assert got["opened"] == got["starts"] == 0 and waits == [(2, 1000)], (got, waits)


def check_locked_to_another_period(ctx):
    got, _ = run(ctx, [READY] * 4 + [STOP], lockedTo=480)
    assert (got["opened"], got["usualOpens"], got["period"], got["triedPeriods"]) == (1, 0, 480, 2), got


def check_without_a_short_period(ctx):
    for device in (dict(hasClient3=0), dict(refuseShort=1), dict(least=0)):
        got, _ = run(ctx, [READY] * 4 + [STOP], **device)
        assert (got["opened"], got["usualOpens"], got["period"]) == (1, 1, 480), (device, got)
        assert got["recordingBuffer"] == 0 and got["mostWaiting"] == 960, got


def check_device_that_goes(ctx):
    got, waits = run(ctx, [READY] * 4 + [TIMEOUT, READY, STOP], goneAfter=5)
    assert got["opened"] == 2 and got["starts"] == 2, got
    assert waits[4] == (2, 1000), waits  # a second later, or as soon as there's another default device
    got, waits = run(ctx, [READY, CHANGED, CHANGED, READY, STOP])  # another one became the default
    assert got["opened"] == 2, got
    got, waits = run(ctx, [READY, TIMEOUT, TIMEOUT, READY, STOP])  # a stream that says nothing any more
    assert got["opened"] == 2 and waits[1][1] == 2000, (got, waits)
    got, _ = run(ctx, [TIMEOUT, CHANGED, READY, STOP], noDevice=2)  # none at first
    assert got["opened"] == 1 and got["starts"] == 1, got


def check_microphone(ctx):
    got, _ = run(ctx, [READY, STOP], capture=True, packets=5, level=0.25)
    assert (got["opened"], got["period"], got["captured"], got["frames"]) == (1, 128, 640, 0), got
    got, _ = run(ctx, [READY, STOP], capture=True, packets=5, level=0.25, hasClient3=0)
    assert got["usualOpens"] == 1 and got["recordingBuffer"] == 1000000 and got["captured"] == 640, got


CHECKS = [check_shortest_period, check_other_formats, check_locked_to_another_period, check_without_a_short_period,
          check_device_that_goes, check_microphone]
