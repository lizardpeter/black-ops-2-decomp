"""P0201: the game's sound through WASAPI (enhanced/sound/sd_output.cpp, sound_queue.cpp, sound_wasapi.cpp).

A driver compiled into the emulated machine is the world around the enhanced code, on one clock: Windows' devices
(IMMDeviceEnumerator down to IAudioRenderClient), the events and WaitForMultipleObjects, and the game's mixer, which
does what the exe's own does (Store MP 140565AC0): while fewer than six blocks wait by g_sd_buffersFlying it mixes one,
which takes it some time, and gives it to the voice in g_sd_xa2SourceVoice. The real SD_OutputInit runs first, then the
thread it started, then what the exe does to restart the sound. Everything the device is given is kept.

Shown: every sample arrives, in order and once; how much waits, so what the delay is; what the sound does when the
mixer is late, and that it is given more room then; the channels' shares on other speakers; other rates and formats;
devices that go, come back and change places; the sound options' device list; and that every interface is given back.
"""
import math
import os
from pathlib import Path
import subprocess
import tempfile
import struct

import numpy as np

import symbols
import unicorn.x86_const as X
import x64_driver
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0201"

DRIVER_SOURCE = r"""
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64; typedef long long s64;
int _fltused;
enum { DEVICES = 4, EVENTS = 8 };
typedef struct { void **vtbl; int kind, device, refs, pad; } Object;
typedef struct { int active, channels, rate, bits, isFloat, least, usual, hasClient3; u16 id[32], name[32]; } Card;
typedef struct { int at, what, value, pad; } Step;   /* at: ms */
typedef struct {
    void (*init)(int); void ***engine, ***master, ***voice; volatile int *flying; u32 *submitted; u8 *out; Step *steps;
    int stepCount, usualDevice, cost, lateEvery, lateCost, wave, outRoom, stopAt;   /* ms, microseconds */
    /* what happened */
    int outBytes, made, dry, blocksSubmitted, mostWaiting, opened, period, flags, live, late, watchers, texts, category, openedOn, starts, stops, coInits, restarts, mostFlying, waits;
    s64 now, mixDone, nextTick;            /* ns */
    int mixing, waiting, ready, buffer, stepNow, playing, handles, pad;
    int events[EVENTS]; u32 (*thread)(void *); void *watcher;
    void *tables[8][24]; Object objects[64]; Card cards[DEVICES]; u8 format[64]; u8 data[0x10000]; float block[256 * 6];
} World;
#define W ((World *)0x58000000)
#define METHOD(object, at) (((void **)(object)[0])[(at) / 8])
enum { ENUMERATOR, DEVICE, CLIENT, RENDERER, COLLECTION, PROPERTIES };
static u32 Bad(void) { return 0x80004005; }
static Object *Make(int kind, int device) {
    Object *o; do o = &W->objects[W->made++ & 63]; while (o->refs > 0);
    o->vtbl = W->tables[kind]; o->kind = kind; o->device = device; o->refs = 1; W->live++; return o;
}
static u32 AddRef(Object *o) { return ++o->refs; }
static u32 Release(Object *o) { if (--o->refs == 0) W->live--; if (o->refs < 0) W->late++; return o->refs; }
static int Text(const u16 *a, const u16 *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static u32 Endpoint(Object *o, int flow, int role, Object **out) {
    *out = 0; if (W->usualDevice < 0 || !W->cards[W->usualDevice].active) return 0x80070490;
    *out = Make(DEVICE, W->usualDevice); return 0;
}
static u32 ById(Object *o, const u16 *id, Object **out) {
    for (int i = 0; i < DEVICES; i++) if (Text(id, W->cards[i].id)) { *out = Make(DEVICE, i); return 0; }
    *out = 0; return 0x80070490;
}
static u32 Endpoints(Object *o, int flow, u32 states, Object **out) { *out = Make(COLLECTION, 0); return 0; }
static u32 Count(Object *o, u32 *n) { *n = 0; for (int i = 0; i < DEVICES; i++) *n += W->cards[i].active != 0; return 0; }
static u32 Item(Object *o, u32 n, Object **out) {
    for (int i = 0; i < DEVICES; i++) if (W->cards[i].active && n-- == 0) { *out = Make(DEVICE, i); return 0; }
    *out = 0; return 0x80070057;
}
static u32 Watch(Object *o, void *w) { W->watchers++; W->watcher = w; return 0; }
static u32 Unwatch(Object *o, void *w) { W->watchers -= w == W->watcher; return 0; }
static u32 Activate(Object *o, u32 *id, u32 context, void *p, Object **out) {
    Card *c = &W->cards[o->device]; *out = (Object *)0x1234;
    if (!c->active) return 0x88890004;
    if (id[0] == 0x7ED4EE07 && !c->hasClient3) return 0x80004002;
    *out = Make(CLIENT, o->device); return 0;
}
static u32 Store(Object *o, u32 access, Object **out) { *out = Make(PROPERTIES, o->device); return 0; }
static u32 Id(Object *o, u16 **out) { *out = W->cards[o->device].id; W->texts++; return 0; }
static u32 State(Object *o, u32 *state) { *state = W->cards[o->device].active ? 1 : 8; return 0; }
static u32 Value(Object *o, u32 *key, u16 *value) {
    if (key[0] != 0xA45C254E || key[4] != 14) return 0x80070490;
    value[0] = 31; *(u16 **)(value + 4) = W->cards[o->device].name; W->texts++; return 0;
}
static u32 Query(Object *o, u32 *id, Object **out) { o->refs++; *out = o; return 0; }
static u32 Properties(Object *o, int *p) { W->category = p[0] == 16 ? p[2] : -1; return 0; }
static u32 Mix(Object *o, u8 **out) {
    Card *c = &W->cards[o->device]; u8 *w = W->format; *(u16 *)w = 0xFFFE; *(u16 *)(w + 2) = c->channels; *(u32 *)(w + 4) = c->rate;
    *(u16 *)(w + 12) = c->channels * c->bits / 8; *(u16 *)(w + 14) = c->bits; *(u16 *)(w + 16) = 22; *(u32 *)(w + 24) = c->isFloat ? 3 : 1;
    *out = w; W->texts++; return 0;
}
static u32 Periods(Object *o, void *w, u32 *usual, u32 *step, u32 *least, u32 *most) {
    Card *c = &W->cards[o->device]; *usual = *most = c->usual; *step = 16; *least = c->least; return 0;
}
static u32 Begin(Object *o, int period, u32 flags) {
    W->opened++; W->openedOn = o->device; W->period = period; W->flags = flags; W->waiting = 0; W->buffer = period * 2 + 96; return 0;
}
static u32 InitializeShort(Object *o, u32 flags, u32 period, void *w, void *s) { return Begin(o, period, flags); }
static u32 Initialize(Object *o, u32 mode, u32 flags, s64 buffer, s64 period, void *w, void *s) {
    return mode || period || buffer ? 0x80070057 : Begin(o, W->cards[o->device].usual, flags);
}
static u32 BufferSize(Object *o, u32 *n) { *n = W->buffer; return 0; }
static u32 DevicePeriod(Object *o, s64 *a, s64 *b) { Card *c = &W->cards[o->device]; *a = 10000000LL * c->usual / c->rate; *b = 30000; return 0; }
static u32 Padding(Object *o, u32 *n) { if (!W->cards[o->device].active) return 0x88890004; *n = W->waiting; return 0; }
static s64 Tick(void) { return 1000000000LL * W->period / W->cards[W->openedOn].rate; }
static u32 Start(Object *o) { W->starts++; W->playing = 1; W->nextTick = W->now + Tick(); return 0; }
static u32 Stop(Object *o) { W->stops++; W->playing = 0; return 0; }
static u32 SetHandle(Object *o, void *h) { return h ? 0 : 0x80070057; }
static u32 Service(Object *o, u32 *id, Object **out) { *out = Make(RENDERER, o->device); return 0; }
static u32 GetRender(Object *o, u32 frames, u8 **out) { if ((int)frames > W->buffer - W->waiting) return 0x88890006; *out = W->data; return 0; }
static u32 PutRender(Object *o, u32 frames, u32 flags) {
    Card *c = &W->cards[o->device]; int bytes = frames * c->channels * c->bits / 8;
    for (int i = 0; i < bytes && W->outBytes < W->outRoom; i++) W->out[W->outBytes++] = W->data[i];
    W->waiting += frames; if (W->waiting > W->mostWaiting) W->mostWaiting = W->waiting; return 0;
}
/* kernel32 and ole32: events are numbered from 1 in the order they are made */
u64 CreateEvent_(void) { return 0x100 + ++W->handles; }
u64 SetEvent_(u64 h) { if (h > 0x100 && h <= 0x100 + EVENTS) W->events[h - 0x101] = 1; return 1; }
u64 ResetEvent_(u64 h) { if (h > 0x100 && h <= 0x100 + EVENTS) W->events[h - 0x101] = 0; return 1; }
u64 CreateThread_(void *a, u64 b, void *start) { W->thread = start; return 0x500; }
u64 GetTickCount_(void) { return (u64)(W->now / 1000000); }
u64 CreateInstance_(void *c, void *o, u32 context, void *id, Object **out) { *out = Make(ENUMERATOR, 0); return 0; }
u64 Free_(void *p) { if (p) W->texts--; return 0; }
u64 CoInitialize_(void) { W->coInits++; return 0; }
u64 CoUninitialize_(void) { W->coInits--; return 0; }
static void Mixed(void) {
    for (int i = 0; i < 256; i++) { int n = W->blocksSubmitted * 256 + i;
        for (int c = 0; c < 6; c++) W->block[i * 6 + c] = W->wave == 0 ? (n % 16384 + 1) / 16384.0f * (c + 1) / 6.0f : c + 1 == W->wave ? 0.5f : 0.0f; }
    W->blocksSubmitted++; (*W->submitted)++;
    struct { u32 flags, bytes; float *data; u64 rest[4]; } buffer = {0, sizeof(W->block), W->block};
    ((u32 (*)(void *, void *, void *))METHOD(*W->voice, 0xA8))(*W->voice, &buffer, 0);
    ((u32 (*)(void *, u32, u32))METHOD(*W->voice, 0x98))(*W->voice, 0, 0);
    ++*W->flying; if (*W->flying > W->mostFlying) W->mostFlying = *W->flying; W->mixing = 0;
}
static void Change(Step *s) {
    void **w = *(void ***)W->watcher;
    if (s->what == 0) { W->cards[s->value].active = 0; ((u32 (*)(void *, u16 *, u32))w[3])(W->watcher, W->cards[s->value].id, 8); }
    if (s->what == 1) { W->cards[s->value].active = 1; ((u32 (*)(void *, u16 *, u32))w[3])(W->watcher, W->cards[s->value].id, 1); }
    if (s->what == 2) { W->usualDevice = s->value; ((u32 (*)(void *, int, int, u16 *))w[6])(W->watcher, 0, 0, W->cards[s->value].id); }
}
u64 Wait_(u32 n, u64 *handles, int all, u32 ms) {
    s64 until = W->now + ms * 1000000LL; W->waits++; if (n == 4) W->ready = (int)(handles[2] - 0x101);
    for (;;) {
        for (u32 i = 0; i < n; i++) { int e = (int)(handles[i] - 0x101); if (W->events[e]) { if (i) W->events[e] = 0; return i; } }
        if (!W->mixing && *W->flying < 6) {
            int late = W->lateEvery && (W->blocksSubmitted + 1) % W->lateEvery == 0;
            W->mixing = 1; W->mixDone = W->now + (late ? W->lateCost : W->cost) * 1000LL;
        }
        s64 next = until; int what = 0;
        if (W->mixing && W->mixDone < next) next = W->mixDone, what = 1;
        if (W->playing && W->cards[W->openedOn].active && W->nextTick < next) next = W->nextTick, what = 2;
        if (W->stepNow < W->stepCount && W->steps[W->stepNow].at * 1000000LL < next) next = W->steps[W->stepNow].at * 1000000LL, what = 3;
        if (W->stopAt * 1000000LL <= next) { next = W->stopAt * 1000000LL; what = 4; }
        if (next > W->now) W->now = next;
        if (what == 0) return 0x102;
        if (what == 1) Mixed();
        if (what == 2) { W->nextTick += Tick(); if (W->waiting < W->period) W->dry++, W->waiting = 0; else W->waiting -= W->period; W->events[W->ready] = 1; }
        if (what == 3) Change(&W->steps[W->stepNow++]);
        if (what == 4) W->events[handles[0] - 0x101] = 1;
    }
}
u64 WaitOne_(u64 h, u32 ms) { return 0; }
int Run(int restarts, int stopAt2) {
    for (int k = 0; k < 8; k++) for (int i = 0; i < 24; i++) W->tables[k][i] = i == 0 ? (void *)Query : i == 1 ? (void *)AddRef : i == 2 ? (void *)Release : (void *)Bad;
    void **e = W->tables[ENUMERATOR]; e[3] = Endpoints; e[4] = Endpoint; e[5] = ById; e[6] = Watch; e[7] = Unwatch;
    void **d = W->tables[DEVICE]; d[3] = Activate; d[4] = Store; d[5] = Id; d[6] = State;
    W->tables[COLLECTION][3] = Count; W->tables[COLLECTION][4] = Item; W->tables[PROPERTIES][5] = Value;
    void **c = W->tables[CLIENT];
    c[3] = Initialize; c[4] = BufferSize; c[6] = Padding; c[8] = Mix; c[9] = DevicePeriod; c[10] = Start; c[11] = Stop;
    c[13] = SetHandle; c[14] = Service; c[16] = Properties; c[18] = Periods; c[20] = InitializeShort;
    W->tables[RENDERER][3] = GetRender; W->tables[RENDERER][4] = PutRender;
    W->init(0);
    if (!W->thread) return 1;
    W->thread(0);
    for (int i = 0; i < restarts; i++) {   /* as SNDL_RestartDriver, in the exe */
        ((u32 (*)(void *))METHOD(*W->voice, 0x90))(*W->voice); *W->voice = 0;
        if (*W->master) return 2;
        ((u32 (*)(void *))METHOD(*W->engine, 0x10))(*W->engine); *W->engine = 0;
        W->coInits--; W->mixing = 0; W->restarts++; W->stopAt = stopAt2; W->thread = 0;
        W->init(1);
        if (!W->thread) return 3;
        W->thread(0);
    }
    return 0;
}
"""
HEAD = "<8Q8i20i3q8i8iQQ"
HEAD_NAMES = ("init engine master voice flying submitted out steps stepCount usualDevice cost lateEvery lateCost wave outRoom stopAt "
              "outBytes made dry blocksSubmitted mostWaiting opened period flags live late watchers texts category openedOn starts stops "
              "coInits restarts mostFlying waits now mixDone nextTick mixing waiting ready buffer stepNow playing handles pad").split()
AREA, OUT, OUT_ROOM, STEPS, DVARS = 0x58000000, 0x58100000, 0x800000, 0x58050000, 0x58060000
CARDS = struct.calcsize(HEAD) + 8 * 24 * 8 + 64 * 24
CARD = "<8i64s64s"
GONE, BACK, DEFAULT = 0, 1, 2
IMPORTS = {"kernel32.dll!CreateEventA": "CreateEvent_", "kernel32.dll!SetEvent": "SetEvent_",
           "kernel32.dll!ResetEvent": "ResetEvent_", "kernel32.dll!CreateThread": "CreateThread_",
           "kernel32.dll!GetTickCount": "GetTickCount_", "kernel32.dll!WaitForMultipleObjects": "Wait_",
           "kernel32.dll!WaitForSingleObject": "WaitOne_", "ole32.dll!CoCreateInstance": "CreateInstance_",
           "ole32.dll!CoTaskMemFree": "Free_", "ole32.dll!CoInitializeEx": "CoInitialize_",
           "ole32.dll!CoUninitialize": "CoUninitialize_"}
SPEAKERS = dict(channels=2, rate=48000, bits=32, isFloat=1, least=128, usual=480, hasClient3=1)
# what the original's ran on: XAudio2's own shares for 5.1 sound on two speakers
STEREO = [[0.294545442, 0, 0.208181813, 0.090909094, 0.251818180, 0.154545456],
          [0, 0.294545442, 0.208181813, 0.090909094, 0.154545456, 0.251818180]]


def run(ctx, ms=300, cards=(SPEAKERS,), default=0, cost=500, late=(0, 0), wave=0, steps=(), saved=None, restart=None,
        choose=None, no_sound=0):
    """What happened, the device's sound (frames, channels), and the dvars. `late`: every so many blocks, one takes so
    many microseconds. `saved`: the config's device. `restart`: ms at which the restarted sound stops; `choose`: the
    device the options picked before it."""
    mu = ctx.m.mu
    if not any(low <= AREA <= high for low, high, _ in mu.mem_regions()):
        mu.mem_map(AREA, 0x1000000)
    mu.mem_write(AREA, bytes(0x100000))
    code, entries = x64_driver.build_all(DRIVER_SOURCE, ["Run", *IMPORTS.values()], 0x4000, OBJECTS)
    va = lambda name: symbols.resolve(ctx.build, name)[0]
    steps = sorted(steps)
    values = dict.fromkeys(HEAD_NAMES, 0)
    values.update(init=ctx.enhanced("SD_OutputInit"), engine=va("?g_sd_xa2@@3PEAUSoundEngine@@EA"),
                  master=va("?g_sd_xa2MasterVoice@@3PEAUSoundOutputVoice@@EA"),
                  voice=va("?g_sd_xa2SourceVoice@@3PEAUSoundOutputVoice@@EA"), flying=va("?g_sd_buffersFlying@@3JC"),
                  submitted=va("?g_sd_buffersSubmitted@@3IC"), out=OUT, steps=STEPS, stepCount=len(steps),
                  usualDevice=default, cost=cost, lateEvery=late[0], lateCost=late[1], wave=wave, outRoom=OUT_ROOM, stopAt=ms)
    mu.mem_write(AREA, struct.pack(HEAD, *(values[n] for n in HEAD_NAMES), *([0] * 8), 0, 0))
    for i, card in enumerate(cards):
        card = {**SPEAKERS, "active": 1, **card}
        text = lambda s: s.encode("utf-16-le").ljust(64, b"\0")
        mu.mem_write(AREA + CARDS + i * struct.calcsize(CARD), struct.pack(
            CARD, *(card[k] for k in "active channels rate bits isFloat least usual hasClient3".split()),
            text(f"{{0.0.0}}.{{{card.get('id', i)}}}"), text(f"Speakers {card.get('id', i)}é")))
    mu.mem_write(STEPS, b"".join(struct.pack("<4i", at, what, value, 0) for at, what, value in steps))
    for name, function in IMPORTS.items():
        ctx.m.on_import(name, lambda mu, to=OBJECTS + entries[function]: mu.reg_write(X.UC_X86_REG_RIP, to))
    reg = mu.reg_read
    r64 = lambda at: struct.unpack("<Q", mu.mem_read(at, 8))[0]
    r32 = lambda at: struct.unpack("<i", mu.mem_read(at, 4))[0]
    text8 = lambda at: bytes(mu.mem_read(at, 256)).split(b"\0")[0].decode()

    def narrow(m, mu):
        assert reg(X.UC_X86_REG_RCX) == 65001
        wide = bytes(mu.mem_read(reg(X.UC_X86_REG_R8), 64)).decode("utf-16-le").split("\0")[0].encode() + b"\0"
        out, size = r64(reg(X.UC_X86_REG_RSP) + 0x28), r32(reg(X.UC_X86_REG_RSP) + 0x30)
        assert size == 256
        m.program_write(out, wide)
        mu.reg_write(X.UC_X86_REG_RAX, len(wide))

    def answer(value):
        def fn(m, mu):
            mu.reg_write(X.UC_X86_REG_RAX, value)
        return fn

    def clear(m, mu):
        assert struct.unpack("<H", mu.mem_read(reg(X.UC_X86_REG_RCX), 2))[0] == 31
        at = AREA + 8 * 8 + 4 * HEAD_NAMES[8:].index("texts")
        mu.mem_write(at, struct.pack("<i", r32(at) - 1))
    ctx.imports({"kernel32.dll!LoadLibraryA": (answer(0), 1), "kernel32.dll!SetThreadPriority": (answer(1), 2),
                 "kernel32.dll!CloseHandle": (answer(1), 1), "kernel32.dll!WideCharToMultiByte": (narrow, 8),
                 "ole32.dll!PropVariantClear": (clear, 1),
                 "api-ms-win-crt-math-l1-1-0.dll!sin": (real(math.sin), 1),
                 "api-ms-win-crt-math-l1-1-0.dll!cos": (real(math.cos), 1)})
    dvars, lists = {}, {}

    def register(kind):
        def fn(mu):
            name = text8(reg(X.UC_X86_REG_RCX))
            at, new = DVARS + 0x100 * ["sd_xa2_device_guid", "sd_xa2_device_name", "sd_xa2_num_devices",
                                       "sd_can_switch_device"].index(name), name not in dvars
            if kind == 7:
                strings, value = reg(X.UC_X86_REG_RDX), reg(X.UC_X86_REG_R8) & 0xFFFFFFFF
                count = next(i for i in range(17) if not r64(strings + 8 * i))
                listed = lists[name] = [text8(r64(strings + 8 * i)) for i in range(count)]
                if new:  # as Dvar_Reregister: a known one keeps its value and its list
                    if name == "sd_xa2_device_guid" and saved in listed:
                        value = listed.index(saved)
                    mu.mem_write(at + 0x50, struct.pack("<iiQ", count, 0, strings))
            else:
                value = reg(X.UC_X86_REG_RDX) & 0xFFFFFFFF
            if new:
                mu.mem_write(at + 0x18, struct.pack("<iiI", kind, 0, value))
            dvars[name] = at
            return at
        return fn

    def set_int(mu):
        at, value = reg(X.UC_X86_REG_RCX), reg(X.UC_X86_REG_RDX) & 0xFFFFFFFF
        assert value < max(1, r32(at + 0x50)), "a device that isn't in the list"
        mu.mem_write(at + 0x20, struct.pack("<I", value))
        return 0

    fakes = ctx.hooks({"_Dvar_RegisterEnum": register(7), "_Dvar_RegisterInt": register(6),
                       "_Dvar_RegisterBool": register(1), "Dvar_SetIntFromSource": set_int})
    if choose is not None:  # the options' choice, made once the sound is up: what CL_Snd_Restart_f sets
        ctx.m.on_import("kernel32.dll!CloseHandle", lambda mu: mu.reg_write(X.UC_X86_REG_RAX, 1))
        stop = ctx.m._import_fns["kernel32.dll!waitforsingleobject"][0]

        def pick(mu):
            mu.mem_write(dvars["sd_xa2_device_guid"] + 0x20, struct.pack("<I", choose))
            stop(mu)
        ctx.m.on_import("kernel32.dll!WaitForSingleObject", pick)

    def setup(w):
        w.code(OBJECTS, code)
        w.u8(va("?win_noSound@@3_NA"), no_sound)
    result = ctx.m.call(OBJECTS + entries["Run"], [int(restart is not None), restart or 0], "int", setup, fakes, limit=0)
    got = dict(zip(HEAD_NAMES, struct.unpack_from(HEAD, mu.mem_read(AREA, struct.calcsize(HEAD)))))
    got["result"] = result[0]
    if no_sound:
        return got, None, {}
    assert result[0] == 0, result[0]
    assert (got["live"], got["late"], got["watchers"], got["texts"]) == (0, 0, 0, 0), got
    assert got["coInits"] == 1 and got["stops"] >= got["starts"], got
    card = {**SPEAKERS, **cards[got["openedOn"]]}
    raw = bytes(mu.mem_read(OUT, got["outBytes"]))
    if card["isFloat"]:
        sound = np.frombuffer(raw, "<f4")
    elif card["bits"] == 24:
        b = np.frombuffer(raw, np.uint8).reshape(-1, 3).astype(np.int32)
        sound = ((b[:, 0] << 8 | b[:, 1] << 16 | b[:, 2] << 24) / 2 ** 31).astype("<f4")
    else:
        sound = np.frombuffer(raw, f"<i{card['bits'] // 8}").astype(float) / 2 ** (card["bits"] - 1)
    info = {}
    for name, at in dvars.items():
        info[name] = r32(at + 0x20)
        if name in lists:
            assert r32(at + 0x50) == len(lists[name])
            info[name + " list"] = lists[name]
    return got, sound.reshape(-1, card["channels"]), info


def real(function):
    def fn(m, mu):
        v, = struct.unpack("<d", struct.pack("<Q", mu.reg_read(X.UC_X86_REG_XMM0) & (1 << 64) - 1))
        mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", function(v)))[0])
    return fn


def ramp(count, channel):
    return (np.arange(count) % 16384 + 1) / 16384 * (channel + 1) / 6


SURROUND = dict(channels=6)


def find_start(sound):
    """Where the mixer's first frame is, and the first after the ramp up."""
    first = int(np.argmax(np.abs(sound).max(axis=1) > 0))
    return first


def check_every_sample_once(ctx):
    """Nothing lost, doubled or changed on a 5.1 device, and only two blocks and two periods wait."""
    for least in (128, 480):
        got, sound, _ = run(ctx, cards=[{**SURROUND, "least": least}])
        first = find_start(sound)
        n = len(sound) - first
        assert n > 48 * 250, (n, got)
        for channel in range(6):
            wanted = ramp(n, channel)
            assert np.allclose(sound[first + 128:, channel], wanted[128:], atol=1e-6), (least, channel)
        assert got["dry"] == 0 and got["opened"] == 1 and got["period"] == least and got["flags"] == 0x40000, got
        assert got["mostWaiting"] == 2 * least, got
        assert got["mostFlying"] == 6, got  # the exe's limit: two blocks above the four it starts with
        waits = got["blocksSubmitted"] * 256 - n
        assert waits <= 2 * 256, waits  # what the mixer is ahead of the device by
        assert got["category"] == 6


def check_late_mixer(ctx):
    """A mixer that is late now and then gets more room, once, and the gap fades instead of breaking off."""
    got, sound, _ = run(ctx, ms=700, cards=[SURROUND], late=(40, 20000), wave=1)
    left = sound[find_start(sound) + 200:, 0]
    gaps = np.flatnonzero((left[1:] < 0.01) & (left[:-1] >= 0.01))
    assert 1 <= len(gaps) <= 3, (len(gaps), got)  # one block more each time
    assert got["blocksSubmitted"] > 100 and got["dry"] == 0, got
    steps = np.abs(np.diff(left))
    assert steps.max() < 0.025, steps.max()  # of 0.5: no click
    got, sound, _ = run(ctx, ms=700, cards=[SURROUND], late=(100, 200000), wave=1)  # a hitch
    assert got["blocksSubmitted"] * 256 - 48 * 500 < 2000, got  # no more room for that: no lasting delay


def check_channels(ctx):
    shares = {1: [[1 / 6] * 6], 2: STEREO,
              4: [[0.558095276, 0, 0.394285709, 0.047619049, 0, 0], [0, 0.558095276, 0.394285709, 0.047619049, 0, 0],
                  [0, 0, 0, 0.047619049, 0.558095276, 0], [0, 0, 0, 0.047619049, 0, 0.558095276]],
              8: [*np.eye(6).tolist(), [0, 0, 0, 0, 1, 0], [0, 0, 0, 0, 0, 1]],
              12: [*np.eye(6).tolist(), [0, 0, 0, 0, 1, 0], [0, 0, 0, 0, 0, 1], *[[0] * 6] * 4]}
    for channels, wanted in shares.items():
        for source in range(6) if channels in (2, 8) else (2, 4):
            _, sound, _ = run(ctx, ms=40, cards=[dict(channels=channels)], wave=source + 1)
            assert np.allclose(sound[-64:], [0.5 * row[source] for row in wanted], atol=1e-6), (channels, source)


def check_formats_and_rates(ctx):
    for bits in (16, 24, 32):
        _, sound, _ = run(ctx, ms=60, cards=[dict(channels=6, bits=bits, isFloat=0)])
        first = len(sound) - round(sound[-1, 5] * 16384)  # the ramp's own count: it starts below 16 bits' smallest step
        wanted = ramp(len(sound) - first, 5)
        assert np.allclose(sound[first + 128:, 5], wanted[128:], atol=2 ** (2 - bits) + 1e-6), bits
    for rate, usual in ((44100, 441), (96000, 960)):
        got, sound, _ = run(ctx, ms=120, cards=[dict(channels=6, rate=rate, usual=usual, least=usual)])
        assert got["dry"] == 0, got
        tail = sound[-usual * 4:, 5]  # the ramp keeps its slope in time
        slope = np.diff(tail).mean() * rate / 48000 * 16384
        assert abs(slope - 1) < 1e-3, (rate, slope)
        assert np.abs(np.diff(tail) - np.diff(tail).mean()).max() < 2e-5, rate


def check_without_client3(ctx):
    got, sound, _ = run(ctx, cards=[dict(channels=6, hasClient3=0)])
    assert got["period"] == 480 and got["dry"] == 0 and got["opened"] == 1, got


def check_device_goes(ctx):
    cards = [dict(channels=6), dict(channels=6)]
    got, sound, _ = run(ctx, ms=400, cards=cards, steps=[(100, GONE, 0), (101, DEFAULT, 1)])
    assert got["opened"] == 2 and got["openedOn"] == 1 and got["blocksSubmitted"] > 60, got
    # none left, then it is back: the game's sounds go on at their own speed meanwhile
    got, sound, _ = run(ctx, ms=500, cards=cards[:1], steps=[(100, GONE, 0), (400, BACK, 0)])
    assert got["opened"] == 2 and abs(got["blocksSubmitted"] * 256 / 48 - 500) < 40, got
    # another one changes: nothing to do with ours
    got, _, _ = run(ctx, ms=200, cards=cards, steps=[(100, GONE, 1)])
    assert got["opened"] == 1, got
    got, _, _ = run(ctx, ms=200, cards=[{**cards[0], "active": 0}], default=-1, steps=[(100, BACK, 0), (101, DEFAULT, 0)])
    assert got["opened"] == 1 and got["result"] == 0, got  # none at the start: the original stayed silent


def check_chosen_device(ctx):
    cards = [dict(channels=6), dict(channels=6), dict(channels=6)]
    ids = [f"{{0.0.0}}.{{{i}}}" for i in range(3)]
    got, _, dvars = run(ctx, ms=60, cards=cards, default=1)
    assert got["openedOn"] == 1 and dvars["sd_xa2_device_guid"] == dvars["sd_xa2_device_name"] == 1, dvars
    assert dvars["sd_xa2_device_guid list"] == ids and dvars["sd_xa2_device_name list"][0] == "Speakers 0é", dvars
    assert dvars["sd_xa2_num_devices"] == 3 and dvars["sd_can_switch_device"] == 1, dvars
    # the config's: stays with it when the default changes, plays on the default while it is away
    got, _, _ = run(ctx, ms=200, cards=cards, saved=ids[2], steps=[(100, DEFAULT, 1)])
    assert got["openedOn"] == 2 and got["opened"] == 1, got
    got, _, _ = run(ctx, ms=300, cards=cards, saved=ids[2], steps=[(100, GONE, 2)])
    assert got["openedOn"] == 0 and got["opened"] == 2, got
    got, _, _ = run(ctx, ms=300, cards=cards, saved=ids[2], steps=[(100, GONE, 2), (200, BACK, 2)])
    assert got["openedOn"] == 2 and got["opened"] == 3, got
    got, _, _ = run(ctx, ms=60, cards=cards, saved="one long gone", default=1)
    assert got["openedOn"] == 1, got


def check_restart(ctx):
    cards = [dict(channels=6), dict(channels=6), dict(channels=6)]
    got, _, dvars = run(ctx, ms=100, cards=cards, restart=200, choose=2)
    assert got["opened"] == 2 and got["openedOn"] == 2 and dvars["sd_xa2_device_name"] == 2, (got, dvars)
    # the default changed: a restart that chose nothing goes on following it
    got, _, dvars = run(ctx, ms=100, cards=cards, steps=[(50, DEFAULT, 1)], restart=200)
    assert got["openedOn"] == 1 and dvars["sd_xa2_device_guid"] == 1, (got, dvars)
    # one plugged in since is in the list, and the chosen one is found at its new place
    late = [dict(channels=6, active=0), dict(channels=6), dict(channels=6)]
    got, _, dvars = run(ctx, ms=100, cards=late, default=1, steps=[(50, BACK, 0)], restart=200, choose=1)
    assert len(dvars["sd_xa2_device_name list"]) == 3 and got["openedOn"] == 2 and dvars["sd_xa2_device_guid"] == 2, (got, dvars)


def check_no_sound(ctx):
    got, _, _ = run(ctx, no_sound=1)
    assert got["result"] == 1 and got["opened"] == 0  # no thread was started


def check_native_queue(ctx):
    if ctx.build != BUILDS[0]:
        return
    root = Path(__file__).resolve().parents[2]
    flags = [os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-DT6_STORE", "-ffp-contract=off",
             "-fno-strict-aliasing", "-fno-builtin", "-I", root, "-I", root / "enhanced/include"]
    with tempfile.TemporaryDirectory() as tmp:
        obj, exe = Path(tmp) / "queue.o", Path(tmp) / "queue"
        subprocess.run([*flags, "-mavx2", "-mno-fma", "-c", root / "enhanced/sound/sound_queue.cpp",
                        "-o", obj], check=True)
        subprocess.run([*flags, "-mno-avx", root / "tests/enhanced/sound_queue_host.cpp", obj, "-o", exe], check=True)
        result = subprocess.run([exe])
        if result.returncode == 77:
            print("Skipping native queue comparison on a host without AVX2")
        else:
            result.check_returncode()


CHECKS = [check_native_queue, check_every_sample_once, check_late_mixer, check_channels, check_formats_and_rates, check_without_client3,
          check_device_goes, check_chosen_device, check_restart, check_no_sound]
