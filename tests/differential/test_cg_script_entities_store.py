"""The client scripts' commands of entities, lights and mixers (cgame/cg_scr_entity_commands_store.cpp,
cg_mixer_lights_store.cpp), Store build.

As test_cg_script_functions.py, whose state and fakes these use. Branches no input can reach: a second local client, and in
CScr_ToLower the null name of a string whose id is 0, which it reads.
"""
import struct

from unicorn import x86_const as X

import test_cg_script_functions as client
import test_script_functions as server
from auto import POOL
from test_cg_script_commands_store import ANGLES, fraction, params, seen
from test_cg_script_functions import CG, CLIENT, ENTITIES, ENTITY_SIZE, NO_CLIENT, arguments, mixer, number
from test_script_functions import log, made

ALL = [CG + 0x4AAB8] + [ENTITIES + ENTITY_SIZE * i for i in (0, 1, 2, 3)]
ONE = arguments(ints=(CLIENT,))  # a local client's number first


def case(name, seeds=80, **more):
    return client.case(name, seeds=seeds, **more)


def entity(name, *kinds, seeds=100, **more):
    return client.entity(name, *kinds, seeds=seeds, **more)


def light(name, **more):
    return entity(name, 10, 10, 10, setup=cones, imports=ANGLES, **more)


def cones(w, rnd):
    for ent in ALL:
        w.write(ent + 0x24C, struct.pack("<4f", rnd.random(), rnd.uniform(0, 500), rnd.uniform(-1, 1), rnd.uniform(-1, 1)))


def flags(w, rnd):
    for ent in ALL:
        w.write(ent + 0x17C, struct.pack("<I", rnd.choice((0, 2, 0x10000000, 0x200000, 0xEFDFFFFD))))
        w.write(ent + 0x3CC, struct.pack("<I", rnd.choice((2, 0, 0x102, 0xFFFFFEFF))))


def silent(w, rnd):
    for ent in ALL:
        w.write(ent + 0x278, struct.pack("<I", rnd.choice((0, 0, 77))))


def viewed(w, rnd):
    w.write(CG + 0x480A8 + 0x474, struct.pack("<h", rnd.choice((0, 1, 2, 3, 0x3FF))))


def tag(mu):
    """CScr_UpdateTagInternal: the tag it is asked about, or none."""
    if made["rnd"].random() < 0.3:
        return 0
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<iiHH12f", 5, 6, 7, 0, *(made["rnd"].uniform(-100, 100) for _ in range(12))))
    return 1


def long_words(w, rnd):
    server.words(w, rnd, ("", "ABC", "aB_9", "none"))
    if rnd.random() < 0.2:  # nothing ends the first word before 1024 characters
        w.write(POOL + 24 * made["words"][0] + 4, b"X" * 1100 + b"\0")
        made["ask"] = [made["words"][0]]


def given(*kinds):
    def setup(w, rnd):
        w.write(client.VM + 0x30, struct.pack("<I", rnd.choice((0, 1, 1, 1, 2))))
        w.write(client.STACK, struct.pack("<i", rnd.choice(kinds)))
    return setup


def clips(w, rnd):
    for i in range(15):
        w.write(CG + 0x482F0 + 0x1C * i, struct.pack("<I", i + 1))
        w.write(CG + 0x484D0 + 4 * i, struct.pack("<i", 100 + i))


CASES = [
    entity("CScr_IsPlayingLoopSound", setup=silent),
    entity("CScrCmd_GetEntityNumber"),
    entity("CScrCmd_IsPlayer", 1, 2),
    entity("CScrCmd_IsAI", 16, 17, 18),
    entity("CScr_SetCompassIcon"),
    case("CScr_GetEntByNum", fakes=arguments(ints=(CLIENT, (0, 1, 2, 3)))),
    case("CScr_GetNonPredictedLocalPlayer", fakes=ONE, ends=(NO_CLIENT,)),
    entity("CScrCmd_IsLocalPlayerViewLinked", setup=viewed, fakes=ONE),
    entity("CScrCmd_IsRemoteControlling", setup=flags),
    entity("CScrCmd_IsBurning", setup=flags),
    entity("CScr_GetInKillcam", setup=lambda w, rnd: w.write(CG + 0x6B818, struct.pack("<i", rnd.randrange(3))), fakes=ONE),
    entity("CScr_GetTagOrigin", fakes={"CScr_UpdateTagInternal": tag}),
    entity("CScr_GetTagAngles", fakes={"CScr_UpdateTagInternal": tag, "AxisToAngles": seen(X.UC_X86_REG_RCX, count=9, out=(X.UC_X86_REG_RDX, 3))},
           observe={"AxisToAngles": "qx"}, calls={"AxisToAngles": "v:qq"}),

    light("CScr_SetLightColor", fakes={"Byte4PackRgba": lambda mu: (log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 16)),
                                                                    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), b"\x10\x20\x30\x40"))[0]}, observe={"Byte4PackRgba": "xq"}),
    *(light(n) for n in ("CScr_GetLightIntensity", "CScr_GetLightRadius", "CScr_GetLightFovInner", "CScr_GetLightFovOuter", "CScr_GetLightExponent")),

    case("CScr_AbsAngleClamp180", fakes={"Scr_GetFloat": lambda mu: made["rnd"].choice((0.0, 90.0, 180.0, 181.0, 359.5, 720.0, -10.0, -190.0, 1e20, float("nan")))}),
    case("CScr_ScaleSpeed", fakes={"Scr_GetFloat": fraction}, seeds=200),
    case("CScr_ToLower", setup=long_words, fakes={"Scr_GetConstString": lambda mu: made["rnd"].choice(made["words"][:4])}, ends=("string too long",)),
    case("CScr_IsArray", setup=given(1, 1, 2, 7), fakes={"Scr_GetPointerType": lambda mu: made["rnd"].choice((0x15, 0x14))}),
    # the first argument of these three calls is the local client's number, which the Store neither sets nor reads (the server does)
    case("CScrCmd_SetBurn", fakes={**ONE, "Scr_GetFloat": number}, ends=(NO_CLIENT,), observe={"CG_SetupFlameFX": "xi"}),
    case("CScrCmd_SetElectrified", fakes={**ONE, "Scr_GetFloat": number}, ends=(NO_CLIENT,), observe={"CG_SetupElectrifiedFX": "xi"}),
    case("CScr_GetWeaponAmmoClip", setup=clips, fakes={**ONE, "BG_GetWeaponForAmmoClip": lambda mu: made["rnd"].randrange(18)}),
    entity("CScr_SetInfraredVisionset", observe={"CG_VisionSetStartLerp_To": "xiisi"}),

    mixer("CScr_ActivateMixer"),
    mixer("CScr_SetMixerExploderId"),
    *(mixer(n, fakes={"Scr_GetFloat": fraction}) for n in ("CScr_SetMixerL2RRampSpeed", "CScr_SetMixerR2LRampSpeed", "CScr_SetMixerLightRotateTime",
                                                           "CScr_SetMixerLightIntensity", "CScr_SetMixerLightRadius")),
    mixer("CScr_SetMixerLightExponent", fakes=arguments(ints=((0,), (-1, 0, 1, 99, 100, 101)))),
    mixer("CScr_SetMixerLightColor"),
]
