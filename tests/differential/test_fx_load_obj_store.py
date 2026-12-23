"""Effects: the .efx parser's keyword handlers (EffectsCore/fx_load_obj.cpp), Store build.

The original's branches no input takes: a null token or keyword (FX_ParseName, FX_ParseFlagsField), an empty name after
"%s/%s" (FX_RegisterAsset_DecalMaterials), a sound to free where one given already is refused first
(FX_ParseElemSpawnSound), and FxCurve_AllocAndCreateWithKeys' extra key, where FX_ParseCurve has made sure of a first one
at time 0.

A handler reads made-up .efx text through the exe's own tokenizer, from a parser state of the test's. The text, the
state and the element or effect are compared after the call, and so are the names assets are looked up by, the messages
and what they are given.
"""
import random
import re
import struct

from unicorn import x86_const as X

from harness import OBJECTS

BUILDS = ["t6mp_msstore"]
# in made-up memory, which is compared: the parser's state, where the text is read, the text, what is parsed
PARSE, CURSOR, TEXT, DEF = OBJECTS + 0x40000, OBJECTS + 0x46000, OBJECTS + 0x47000, OBJECTS + 0x50000
STRINGS, RECORDS, CURVES, SHAPE = OBJECTS + 0x60000, OBJECTS + 0x70000, OBJECTS + 0x80000, OBJECTS + 0x90000
ELEM_TYPE, SPAWN_SOUND = 0x330, 0xA68
STRING_TABLE, DEFAULT_MATERIAL = 0x142275610, 0x1428382C8
state = {}


def string(mu, address, limit=0x200):
    out = bytearray()
    while address and len(out) < limit and (c := bytes(mu.mem_read(address, 1))) != b"\0":
        out += c
        address += 1
    return bytes(out)


def number(text):
    """What atof makes of a token."""
    m = re.match(rb"\s*[-+]?(\d+(\.\d*)?|\.\d+)(e[-+]?\d+)?", text, re.I)
    return float(m[0]) if m else 0.0


def atof(m, mu):
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", number(string(mu, mu.reg_read(X.UC_X86_REG_RCX)))))[0])


def strcmp(m, mu):
    a, b = string(mu, mu.reg_read(X.UC_X86_REG_RCX)), string(mu, mu.reg_read(X.UC_X86_REG_RDX))
    mu.reg_write(X.UC_X86_REG_RAX, ((a > b) - (a < b)) & 0xFFFFFFFF)


def record(data):
    state["m"].program_write(RECORDS + 0x100 * state["records"], (data + b"\0" * 0x100)[:0x100])
    state["records"] += 1


def parse_info(mu):
    """Rarely, a token is given back behind the parser's back: the one way to its "called twice"."""
    state["infos"] += 1
    if state["infos"] == state["twice"]:
        at = PARSE + 0x440 * struct.unpack("<i", bytes(mu.mem_read(PARSE + 0x4400, 4)))[0]
        state["m"].program_write(at + 0x408, b"\1")
    return PARSE


def script_error(mu):
    text, args = string(mu, mu.reg_read(X.UC_X86_REG_RCX)), []
    for spec, register in zip(re.findall(rb"%(\w)", text), (X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)):
        value = mu.reg_read(register)
        args.append(string(mu, value) if spec == b"s" else struct.pack("<Q", value) if spec == b"g" else
                    struct.pack("<I", value & 0xFFFFFFFF))
    record(b"|".join([text, *args]))


def asset(name_register):
    def run(mu):
        name = string(mu, mu.reg_read(name_register))
        record(b"asset " + name)
        return 0 if b"missing" in name or state["calls"].random() < 0.03 else STRINGS + 0x100 * state["records"]
    return run


def string_of_size(mu):
    text = string(mu, mu.reg_read(X.UC_X86_REG_RCX))
    record(b"string " + text + struct.pack("<II", mu.reg_read(X.UC_X86_REG_RDX) & 0xFFFFFFFF, mu.reg_read(X.UC_X86_REG_R8) & 0xFFFFFFFF))
    return state["calls"].choice((0, 7, 8, 9))


def alloc(mu):
    state["curves"] += 1
    return CURVES + 0x1000 * state["curves"]


FAKES = {"Com_GetParseThreadInfo": parse_info, "Com_ScriptError": script_error, "Com_ScriptErrorDrop": script_error,
         "Material_RegisterHandle": asset(X.UC_X86_REG_RCX), "R_RegisterLightDef": asset(X.UC_X86_REG_RCX),
         "XModelPrecache": asset(X.UC_X86_REG_RCX), "DB_FindXAssetHeader": asset(X.UC_X86_REG_RDX),
         "SL_GetStringOfSize": string_of_size, "FreeString": lambda mu: None, "Hunk_AllocAlign": alloc}
OBSERVE = {"Material_RegisterHandle": "sibi", "DB_FindXAssetHeader": "isbi", "FreeString": "q", "Hunk_AllocAlign": "ii"}
IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 0), "api-ms-win-crt-string-l1-1-0.dll!strcmp": (strcmp, 0),
           "vcruntime140.dll!strcmp": (strcmp, 0)}


def num(rnd):
    return rnd.choice(("0", "1", "-1", "0.5", "-0.25", "12", "100", "3.75", "1e3", "300", "-70000", "word", '""',
                       f"{rnd.uniform(-2, 2):.4f}", str(rnd.randrange(-5000, 5000))))


def numbers(n):
    return lambda rnd: " ".join(num(rnd) for _ in range(rnd.choice((n, n, n, n, n + 1, n - 1)))) + rnd.choice((" ;", ";", ""))


FLAGS = """looping useRandColor useRandAlpha useRandSize0 useRandSize1 useRandScale useRandRotDelta modColorByAlpha
useRandVel0 useRandVel1 useBackCompatVel absVel0 absVel1 playOnTouch playOnDeath playOnRun playAttached boundingSphere
useItemClip isMatureContent useThermal disabled spawnRelative spawnFrustumCull runnerUsesRandRot spawnOffsetNone
spawnOffsetSphere spawnOffsetCylinder runRelToWorld runRelToSpawn runRelToEffect runRelToOffset runRelToOffsetEffectNow
useCollision dieOnTouch drawPastFog drawWithViewModel blocksSight modelUsesPhysics nonUniformScale startFixed
startFixedRange startRandom startIndexed playOverLife loopOnlyNTimes flamechunk hasReflection useRotationAxis
useGaussianCloud useBillboardPivot useWorldUp alignViewpoint useOcclusionQuery disableAlphaCulling""".split()
EFFECT_FLAGS = """efUseBoundingBox efLocalBoundingBox efSpawnCullBoundingBox efPortalledBoundingBox
efIgnoreTeleporting""".split()


def flags(words, always=()):
    """Each keyword by itself in turn, then some together. An unknown one is passed over; there is always a semicolon,
    without which the original never returns."""
    def run(rnd):
        i = state["seed"]
        chosen = [words[i]] if i < len(words) else rnd.choices(list(words) + ["unknown", "LOOPING", "loop", '""'], k=rnd.randrange(0, 8))
        return " ".join(chosen) + rnd.choice((" ;", ";", " ; looping"))
    return run


def curve(rnd, dim):
    n = rnd.choice((2, 2, 3, 4, 7))
    times = sorted(rnd.uniform(0.01, 0.99) for _ in range(n - 2))
    if rnd.random() < 0.1:
        times.reverse()
    if times and rnd.random() < 0.05:
        times = [times[0]] * len(times)
    times = [0.0, *times, 1.0]
    if rnd.random() < 0.06:
        times[0] = 0.25
    if rnd.random() < 0.06:
        times[-1] = 0.75
    if rnd.random() < 0.05:
        times = times[:1]
    if rnd.random() < 0.03:
        times = times * (513 // (dim + 1) // len(times) + 1)
    out = [f"{t:.3f} " + " ".join(rnd.choice(("0", "1", "0.5", "-0.5", "-3", "9", f"{rnd.uniform(-1, 1):.3f}")) for _ in range(dim)) for t in times]
    if rnd.random() < 0.06:
        out.append("0.5")
    return ("{ " if rnd.random() < 0.95 else rnd.choice(("", "[ ", "{{ ", "{x "))) + " ".join(out) + " }"


def graph(dim):
    return lambda rnd: f"{num(rnd)} {'{' if rnd.random() < 0.93 else 'x'} {curve(rnd, dim)} {curve(rnd, dim)} " + \
        ("} ;" if rnd.random() < 0.9 else rnd.choice((";", "", "}} ;", "x")))


def name(rnd):
    return rnd.choice(('"$default"', '""', '"gfx_smoke"', '"fx/dir/name"', "word", '"missing"', '"' + "long" * 70 + '"',
                       '"$default3"', '"$defaults"', '"m"'))


def assets(limit):
    def run(rnd):
        r = rnd.random()
        if r < 0.1 or r < 0.5 and state["twice"] == 2:
            return rnd.choice((";", " ; x", ";;"))
        n = rnd.choice((0, 1, 1, 2, 3)) if r < 0.85 else rnd.choice((limit - 1, limit, limit + 1))
        words = [name(rnd) for _ in range(n)] if n < 5 else [f'"visual_{i}"' for i in range(n)]
        return rnd.choice(("{ ",) * 12 + ("", "x ", "{x ")) + " ".join(words) + rnd.choice((" } ;", " };", " }"))
    return run


def trail(rnd):
    def body(n, k):
        return " ".join(num(rnd) for _ in range(n * k))
    verts = 0 if state["twice"] in (4, 5) else rnd.choice((0, 1, 2, 5, 5, 63, 64, 65)), rnd.choice((0, 2, 6, 6, 127, 128, 129))
    return rnd.choice(("{ ",) * 15 + ("x ", "{x ")) + body(verts[0], 3) + " } " + rnd.choice(("{ ",) * 15 + ("x ", "{x ")) + \
        " ".join(str(rnd.randrange(-3, 70000)) for _ in range(verts[1])) + " } ;"


def sound(rnd):
    words = [name(rnd) for _ in range(rnd.choice((0, 1, 1, 1, 2)))]
    return rnd.choice(("{ ",) * 12 + ("x ", "{x ")) + " ".join(words) + " } ;"


word = lambda rnd: name(rnd) + ";"


def case(function, text, seeds=60, args=None, place=None):
    """args: what comes after the text, by default the element or effect."""
    def make(seed):
        rnd = random.Random(f"{function} {seed}")
        extra = [("q", DEF)] if args is None else args(rnd)

        def setup(w):
            rnd = random.Random(f"{function} {seed} setup")
            state.update(m=w.m, seed=seed, records=0, curves=0, infos=0, calls=random.Random(f"{function} {seed} calls"),
                         twice=0 if rnd.random() > 0.12 else rnd.choice((2, 2, 3, 4, 5, rnd.randrange(2, 40))))
            w.write(PARSE, bytes(0x4818))
            level = rnd.randrange(3)
            w.u32(PARSE + 0x4400, level)
            info = PARSE + 0x440 * level
            w.u32(info + 0x404, rnd.randrange(50))
            w.write(info + 0x40C, b"\1\1")  # negativeNumbers and numbers, as the effect's loader has them
            body = text(rnd).encode()
            w.write(TEXT, body + b"\0")
            w.u64(CURSOR, TEXT)
            if rnd.random() < 0.1:  # the first token was read before and given back
                w.u8(info + 0x408, 1)
                w.u64(info + 0x430, TEXT)
                w.u32(info + 0x428, 9)
                w.u64(CURSOR, TEXT + len(body))
            w.write(DEF, rnd.randbytes(0xA90))
            w.u8(DEF + ELEM_TYPE, 13 if rnd.random() < 0.9 else rnd.randrange(13))
            for i in range(32):
                w.u64(DEF + 0x338 + 8 * i, rnd.choice((0, STRINGS + 8 * i)))
            w.u64(DEF + SPAWN_SOUND, 0 if rnd.random() < 0.7 else STRINGS + 0x40)
            w.u64(STRING_TABLE, STRINGS)
            w.u64(DEFAULT_MATERIAL, STRINGS + 0x20 if rnd.random() < 0.8 else 0)
            if place:
                place(w, rnd)
        return {"args": [("q", CURSOR), *extra], "setup": setup}
    return {"name": function, "ret": "bool", "builds": BUILDS, "fakes": FAKES, "observe": OBSERVE, "imports": IMPORTS,
            "inputs": [make(s) for s in range(seeds)]}


ONE = """SpawnFrustumCullRadius Windinfluence LightingFrac CollRadius TrailScrollTime BillboardTopWidth
BillboardBottomWidth AtlasIndex AtlasIndexRange AtlasFps AtlasLoopCount AtlasColIndexBits AtlasRowIndexBits
AtlasEntryCount SortOrder AlphaFadeTimeMsec MaxWindMagnitude MaxWindLife MaxWindInterval TrailSplitDist TrailRepeatDist
TrailRepeatTime Priority EffectPriority""".split()
TWO = """SpawnRange FadeInRange FadeOutRange SpawnDefLooping SpawnDefOneShot SpawnDelayMsec LifeSpanMsec SpawnOrgX
SpawnOrgY SpawnOrgZ SpawnOffsetRadius SpawnOffsetHeight SpawnAnglePitch SpawnAngleYaw SpawnAngleRoll AngleVelPitch
AngleVelYaw AngleVelRoll InitialRot Gravity Elasticity EmitDist EmitDistVariance CloudDensityRange BillboardPivot""".split()
THREE = "Vector CollOffset EffectBoundMin EffectBoundMax EffectDummyVector".split()
GRAPHS = "VelGraph0X VelGraph0Y VelGraph0Z VelGraph1X VelGraph1Y VelGraph1Z RotGraph SizeGraph0 SizeGraph1 ScaleGraph AlphaGraph".split()
VISUALS = "BillboardSprite OrientedSprite RotatedSprite Cloud Tail Line Trail Model SpotLight Runner Sound".split()
SYMBOLS = {  # the templates
    "??$FX_ParseGenericFloat@$0KIA@@@YA_NPEAPEBDPEAUFxEditorElemDef@@@Z": 1,
    "??$FX_ParseGenericFloat@$0KIE@@@YA_NPEAPEBDPEAUFxEditorElemDef@@@Z": 1,
    "??$FX_ParseGenericFloat@$0KII@@@YA_NPEAPEBDPEAUFxEditorElemDef@@@Z": 1,
    "??$FX_ParseEffectGenericFloat@$0HI@@@YA_NPEAPEBDPEAUFxEditorEffectDef@@@Z": 1,
    "??$FX_ParseEffectGenericInt@$0HM@@@YA_NPEAPEBDPEAUFxEditorEffectDef@@@Z": 1,
    "??$FX_ParseEffectGenericInt@$0IA@@@YA_NPEAPEBDPEAUFxEditorEffectDef@@@Z": 1,
    "??$FX_ParseEffectGenericFloatRange@$0IE@@@YA_NPEAPEBDPEAUFxEditorEffectDef@@@Z": 2,
}
ARRAY = "??$FX_ParseAssetArray@TFxElemVisuals@@$0CA@@@YA_NPEAPEBDEPEAUFxEditorElemDef@@AEAY0CA@TFxElemVisuals@@P6A_NPEBDPEAT1@@Z@Z"
MARK_ARRAY = "??$FX_ParseAssetArray@UFxElemMarkVisuals@@$0BA@@@YA_NPEAPEBDEPEAUFxEditorElemDef@@AEAY0BA@UFxElemMarkVisuals@@P6A_NPEBDPEAU1@@Z@Z"

CASES = [case("FX_Parse" + n, numbers(k)) for names, k in ((ONE, 1), (TWO, 2), (THREE, 3), (["RotationAxis"], 4)) for n in names]
CASES += [case(symbol, numbers(k)) for symbol, k in SYMBOLS.items()]
CASES += [case("FX_Parse" + n, graph(1), 80) for n in GRAPHS] + [case("FX_ParseColorGraph", graph(3), 80)]
CASES += [case("FX_ParseGraphRange", graph(2), 300, lambda rnd: [2, ("f", -1.0), ("f", 0.75), ("q", DEF), ("q", SHAPE)]),
          case("FX_ParseCurve", lambda rnd: curve(rnd, state["seed"] % 4), 500,
               lambda rnd: [0, ("f", rnd.choice((-0.5, 0.0))), ("f", rnd.choice((0.5, 1.0))), ("q", SHAPE)])]
for i, inp in enumerate(CASES[-1]["inputs"]):
    inp["args"][1] = i % 4
CASES += [case("FX_Parse" + n, assets(32), 120) for n in VISUALS]
CASES += [case(ARRAY, assets(32), 300, lambda rnd: [rnd.randrange(13), ("q", DEF), ("q", DEF + 0x338), ("q", rnd.choice(
              (0x14023EE80, 0x14023F020)))]),
          # the type and the callback, compiled in, aren't read
          case(MARK_ARRAY, assets(16), 300, lambda rnd: [11, ("q", DEF), ("q", DEF + 0x338), ("q", 0x14023EEE0)]),
          case("FX_ParseDecal", assets(16), 200), case("FX_ParseLight", word), case("FX_ParseTrailDef", trail, 300),
          case("FX_ParseElemSpawnSound", sound, 200), case("FX_ParseName", word)]
CASES += [case("FX_Parse" + n, word) for n in "FxOnImpact FxOnDeath Emission Attachment".split()]
# FX_ParseAtlasBehavior leaves the word for the effect's flags unset, so none of those there: the original would write
# through what its stack held
CASES += [case("FX_ParseNonAtlasFlags", flags(FLAGS + EFFECT_FLAGS), 160), case("FX_ParseAtlasBehavior", flags(FLAGS), 160),
          case("FX_ParseEffectFlags", flags(FLAGS + EFFECT_FLAGS), 160)]


def output_set(w, rnd):
    for i in range(4):
        w.u64(SHAPE + 8 * i, DEF + 4 * i if rnd.random() < 0.8 else 0)


CASES += [case("FX_ParseFlagsField", flags(FLAGS + EFFECT_FLAGS), 300, lambda rnd: [("q", SHAPE)], output_set)]


def register(function, returned="bool", args=lambda text: [text, ("q", DEF + 0x338)]):
    """A callback, given a name."""
    texts = ("$default", "", "gfx_smoke", "fx/dir/name", "missing", "$default3d", "$defaultx", "m", "long" * 60)
    out = case(function, word, 8 * len(texts))
    for i, inp in enumerate(out["inputs"]):
        inp["args"] = args(texts[i % len(texts)].encode() + b"\0")
    return {**out, "ret": returned}


CASES += [register("FX_RegisterAsset_" + n) for n in "LightDef Material DecalMaterials Model EffectDef SoundAliasName".split()]
CASES += [register(n, "uint64", lambda text: [text]) for n in ("FX_Register_FastFile", "FX_Register")]
