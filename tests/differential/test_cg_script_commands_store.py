"""The client scripts' shorter commands (cgame/cg_scr_commands_store.cpp, cgame_mp/cg_scr_main_mp_store.cpp), Store build.

As test_cg_script_functions.py, whose state and fakes these use. A command here often reads no argument of its own kind twice,
so most need no more than auto()'s inputs; the ones with a setup say what for.

Branches no input can reach: a second local client, the address of a playback compared with null (CScr_GetPlaybackTime,
CScr_GetKnownLength), in CScr_GetSurfaceStrings a type past the table's 32, and in CScr_GetMinBitCountForNum a number without bits.
"""
import math
import random
import struct

from unicorn import x86_const as X

import test_cg_script_functions as client
import test_cgame_parts_store as parts
import test_script_functions as server
from auto import POOL
from test_cg_script_functions import CG, CLIENT, CLIENT_UI, COMMAND, ENTITIES, ENTITY_SIZE, NO_CLIENT, arguments, entity, number
from test_cgame_store import PS, dvars
from test_script_functions import log, made, numbers



def case(name, seeds=60, **more):
    return client.case(name, seeds=seeds, **more)


ALL = [CG + 0x4AAB8] + [ENTITIES + ENTITY_SIZE * i for i in (0, 1, 2, 3)]


def crt(function):
    def run(m, mu):
        x, = struct.unpack("<f", struct.pack("<I", mu.reg_read(X.UC_X86_REG_XMM0) & 0xFFFFFFFF))
        try:
            y = function(x)
        except ValueError:
            y = float("nan")
        mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", y))[0])
    return run, 0


CRT = "api-ms-win-crt-math-l1-1-0.dll!"
ANGLES = {CRT + n: crt(f) for n, f in (("sinf", math.sin), ("cosf", math.cos), ("asinf", math.asin), ("acosf", math.acos), ("atanf", math.atan))}


def strstr(m, mu):
    text, part = (bytes(mu.mem_read(mu.reg_read(r), 64)).split(b"\0")[0] for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX))
    at = text.find(part)
    mu.reg_write(X.UC_X86_REG_RAX, mu.reg_read(X.UC_X86_REG_RCX) + at if at >= 0 else 0)


def clock(m, mu):
    mu.reg_write(X.UC_X86_REG_RAX, 1234567 + 0x100000000)


def real_time(mu):
    """Com_RealTimeFromTime: the time it is asked about, and a time of day."""
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<9i", *(made["rnd"].randrange(60) for _ in range(9))))


def written(register, count):
    """A function that gives back `count` floats where this register points."""
    def fake(mu):
        mu.mem_write(mu.reg_read(register), struct.pack(f"<{count}f", *(made["rnd"].uniform(-100, 100) for _ in range(count))))
    return fake


def seen(*registers, count=3, out=None):
    """A function that is given vectors: what is in them; and, with `out`, what it gives back."""
    def fake(mu):
        for register in registers:
            at = mu.reg_read(register)
            log(mu.mem_read(at, 4 * count) if at else b"none")
        if out:
            written(*out)(mu)
        return made["rnd"].randrange(2)
    return fake


def params(*counts, **more):
    """setup: how many arguments the script gave."""
    def setup(w, rnd):
        w.write(client.VM + 0x30, struct.pack("<I", rnd.choice(counts)))
    return dict(more, setup=setup)


def world_models(w, rnd):
    w.u64(0x1428383F8, POOL + 0x4000)
    w.u64(POOL + 0x4000 + 0x4E0, POOL + 0x5000)
    for i in range(4):
        w.write(POOL + 0x5000 + 0xD0 * i, struct.pack("<f", rnd.choice((0.0, 100.0, -100.0, -0.0))))


def playbacks(w, rnd):
    w.write(0x1424BCB98, numbers(rnd, 0x2200))
    for i in (0, 1, 5, 271):
        w.write(0x1424BCB98 + 0x20 * i, struct.pack("<i", rnd.choice((3, 4, 5))))


def ai_types(w, rnd):
    for i in (0, 1, 2, 255):
        if i < 255:
            w.u64(0x140E59268 + 8 * i, rnd.choice((0, POOL + 0x4000 + 0x100 * i, POOL + 0x4000 + 0x100 * i)))


AI = ((0, 1, 2, 0x101, 0x100, 254),)


def free_camera(w, rnd):
    w.write(0x1425A3308, struct.pack("<i", rnd.choice((2, 2, 2, 2, 0, 1))))
    w.write(0x142653908, bytes([rnd.random() < 0.8]))
    w.u64(0x142653900, client.CG - 0x100000)
    w.write(client.CG - 0x100000 + 0xD4C00, struct.pack("<ii", rnd.choice((2, 2, 2, 0, 1)), rnd.randrange(3)))


def eye(w, rnd):
    w.u64(CG + 0x30, client.SNAPSHOT)
    w.write(client.SNAPSHOT + 0x10 + 0x208, struct.pack("<f", rnd.choice((60.0, 40.0, 11.0))))


def snapshot_values(w, rnd):
    w.write(CG + 0x4AE84, bytes([rnd.choice((2, 2, 0, 3))]))


def modes(w, rnd):
    w.write(0x143ED8224, struct.pack("<I", rnd.getrandbits(8)))
    w.write(0x143ED9A14, struct.pack("<I", rnd.getrandbits(5)))


def primary(w, rnd):
    w.write(0x140A53D88, struct.pack("<i", rnd.choice((0, 0, 1))))


def scramblers(w, rnd):
    w.write(CG + 0x848F0, numbers(rnd, 0x158))
    w.write(CG + 0x84924, struct.pack("<iff", rnd.randrange(3), rnd.choice((0.0, 0.01, 0.02, 1.0, float("nan"))), rnd.random()))
    for i in range(16):
        w.write(CG + 0x8493C + 0x10 * i, struct.pack("<ffii", 1.0, 2.0, rnd.randrange(1, 100), rnd.randrange(1, 6)))


def stance(w, rnd):
    w.write(CG + 0x480B4, struct.pack("<I", rnd.choice((0, 1, 2, 3, 8))))


def melee(w, rnd):
    w.write(CG + 0x480A8 + 0x1B8, struct.pack("<I", rnd.choice((5, 0x105, 6))))
    w.write(CG + 0x480A8 + 0x1CC, struct.pack("<II", rnd.choice((7, 0x108)), rnd.choice((0x12, 0x13, 0x14, 0x15, 0x16, 0))))
    server.weapons(w, rnd)
    for i in range(9):
        w.u64(0x14265D3B0 + 8 * i, POOL + 0x8000 + 0x10 * i)
        w.u64(POOL + 0x8000 + 0x10 * i, POOL + 24 * made["words"][i] + 4)


def hosting(w, rnd):
    dvars(w, rnd, 0x141F048F0)
    at = POOL + 0x7000
    w.write(at + 0x18, struct.pack("<i", rnd.choice((1, 1, 8))))
    w.write(at + 0x20, struct.pack("<Q", at + 0x80 if bytes(w.m.mu.mem_read(at + 0x18, 1)) == b"\x08" else rnd.randrange(2)))
    w.write(at + 0x80, rnd.choice((b"0", b"1")) + b"\0")


def names_given(w, rnd):
    server.words(w, rnd, ("", "icon", "none", "x"))


def fraction(mu):
    return made["rnd"].choice((0.0, -0.0, 0.25, 0.5, 1.0, 1.5, -0.5, -2.5, 3.0, 1e20, float("nan")))


def height(mu):
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 12))
    z, = struct.unpack("<f", bytes(mu.mem_read(CG + 0x4D92C, 4)))
    return made["rnd"].choice((z, z + 1, z - 1, float("nan")))


def menus(w, rnd):
    w.write(0x140E4F8F0, struct.pack("<i", 0))


def menu(mu):
    return made["rnd"].choice((0, POOL + 0x6000))


def dvar_names(w, rnd):
    server.words(w, rnd, ("", "a", "cg_fov"))
    w.write(POOL + 0x7000, numbers(rnd, 0x200))


def value_text(mu):
    """Dvar_ValueToString: the value it is given, by its address, and a text."""
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 16))
    at = POOL + 0x7800
    made["machine"].program_write(at, made["rnd"].choice((b"", b"12", b"-3.5", b"abc")) + b"\0")
    return at


def weapon_states(w, rnd):
    w.write(CG + 0x48278, struct.pack("<i", rnd.choice((0, 1, 5, 6, 0x12, 0x13, 0x15, 0x16, 0x1D, 0x1E))))


def heard(w, rnd):
    client.sound(w, rnd)
    w.u64(CG + 0x30, client.SNAPSHOT)


def teams(w, rnd):
    for i in range(4):
        w.write(CG + 0x6B9B4 + 0x870 * i, struct.pack("<i", rnd.randrange(9)))


def sheeting(w, rnd):
    w.write(client.VM + 0x30, struct.pack("<I", rnd.choice((1, 2, 2, 3))))
    w.write(CG + 0x4DC0C, numbers(rnd, 0x2C))
    w.write(CG + 0x4DC28, struct.pack("<i", rnd.choice((0, 0, 5))))


def gump(w, rnd):
    w.write(client.VM + 0x30, struct.pack("<I", rnd.choice((1, 2, 3))))
    w.write(0x1425A3308, struct.pack("<i", rnd.choice((0, 2))))
    w.write(0x14449E974, struct.pack("<i", rnd.choice((0, 1))))  # Sys_Milliseconds' initialized


def rope_list(w, rnd):
    w.write(0x141EF88A0, struct.pack("<i", rnd.choice((0, 1, 6))))
    w.u64(0x141EF88A8, POOL + 0x4000)
    for i in range(6):
        w.write(POOL + 0x4000 + 200 * i, struct.pack("<HHi", rnd.choice((3, 4, 9)), 0, rnd.choice((8, 8, 9))))


def effect_handles(w, rnd):
    parts.effects(w, rnd)
    w.write(POOL + 0x4000 + 0x304, bytes([rnd.random() < 0.9]))
    w.write(client.VM + 0x30, struct.pack("<I", rnd.choice((2, 3, 3))))


ONE = dict(fakes=arguments(ints=(CLIENT,)))  # a local client's number first
CASES = [
    case("CScr_GetMapCenter", fakes={"Scr_AddVector": lambda mu: None}, observe={"Scr_AddVector": "ii"}),
    *(case(n) for n in ("CScr_DisableImpactMarks", "CScr_EnableImpactMarks", "CScr_FootstepDoNothing", "CScr_FootstepDoEverything", "CScr_FootstepDoSound",
                        "CScr_FootstepDoFootstepFX", "CScr_TableLookupFindCoreAsset", "CScr_TableLookupRowNum", "CScr_TableLookupColumnForRow", "CScr_TableLookup",
                        "CScr_TableLookupIString", "CScr_DeleteQRCode", "CScr_CreateQRCode", "debugBreakCmd", "assertmsgCmd", "CScr_IsStereoOn", "CScr_IsSplitScreen",
                        "CScr_GetMaxLocalClients", "CScr_GetActiveLocalClients", "CScr_IsMatureContentEnabled", "CScrCmd_GetScreenWidth", "CScrCmd_GetScreenHeight",
                        "CScr_GetServerHighestClientFieldVersion", "CScr_ResetZombieBoxWeapons", "CScr_SetMapLatLong", "CScr_GetVisionSetNaked",
                        "CScr_SetUI3DTextureWindow", "CScr_GetSurfaceStrings", "CScr_LuiLoad", "CScr_SetSoundContext", "CScr_GetAliasCount",
                        "CScr_SetGroupSnapshot", "CScr_SetAmbientSnapshot", "CScr_SetGlobalFutz", "CScr_ScriptMoversUseAnimTree")),
    case("CScr_AddStruct", fakes={"AllocVariable": lambda mu: (mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<I", 0x1234)), POOL + 0x6000)[1]},
         observe={"AllocVariable": "ix"}),
    case("assertCmd", **params(1, 2, 3)),
    case("CScr_LocalClientActive", fakes=arguments(ints=((0, 0, 1),))),
    case("CScr_IsSplitScreenHost", setup=primary, fakes=arguments(ints=((0, 0, 1, -1),))),
    *(case(n, setup=modes) for n in ("CScr_GameModeIsUsingXP", "CScr_GameModeIsUsingStats", "CScr_SessionModeIsOnlineGame", "CScr_SessionModeIsPrivateOnlineGame",
                                     "CScr_SessionModeIsPrivate", "CScr_SessionModeIsSystemlink")),
    case("CScr_GetSystemTime", **params(0, 1, 1, 2), fakes={"Com_RealTimeFromTime": real_time}, observe={"Com_RealTimeFromTime": "ixb"},
         imports={"api-ms-win-crt-time-l1-1-0.dll!_time64": (clock, 1)}),
    case("CScr_GetRealTime", imports={"winmm.dll!timeGetTime": (clock, 0)}),

    case("CScr_GetArray", args="u", fakes={"Scr_GetPointerType": lambda mu: made["rnd"].choice((0x15, 0x14, 0))}),
    *(case(n, fakes={"Scr_GetPointerType": lambda mu: made["rnd"].choice((0x15, 0x14, 0))}) for n in ("CScr_GetArrayKeys", "CScr_GetFirstArrayKey", "CScr_GetLastArrayKey",
                                                                                                   "CScr_ArrayCombine")),
    *(case(n) for n in ("CScr_GetNextArrayKey", "CScr_GetPrevArrayKey", "CScr_ArrayInsert")),
    case("CScr_ArrayRemoveIndex", **params(2, 3, 3)),

    *(case(n, imports=ANGLES, fakes={"Scr_GetFloat": number}) for n in ("CScr_sin", "CScr_cos", "CScr_asin", "CScr_acos", "CScr_atan")),
    case("CScr_sqrt", fakes={"Scr_GetFloat": number}),
    case("CScr_Length"),
    case("CScr_LengthSquared"),
    case("CScr_CombineAngles", fakes={"AnglesToAxis": seen(X.UC_X86_REG_RCX, out=(X.UC_X86_REG_RDX, 9)),
                                      "MatrixMultiply": seen(X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, count=9, out=(X.UC_X86_REG_R8, 9)),
                                      "AxisToAngles": seen(X.UC_X86_REG_RCX, count=9, out=(X.UC_X86_REG_RDX, 3))},
         observe={"AnglesToAxis": "xx", "MatrixMultiply": "xxx", "AxisToAngles": "xx"}, calls={"AxisToAngles": "v:qq"}),
    case("CScr_Print3D", **params(0, 1, 2, 3, 4, 5, 6, 7)),
    case("CScr_line", **params(0, 1, 2, 3, 4, 5, 6, 7)),
    case("CScr_debugstar", **params(0, 1, 2, 3, 4)),

    *(case(n) for n in ("CScrCmd_PlayRumbleOnEntity", "CScrCmd_PlayRumbleLoopOnEntity", "CScrEntCmd_MoveX", "CScrEntCmd_MoveY", "CScrEntCmd_MoveZ",
                        "CScrCmd_RotatePitch", "CScrCmd_RotateYaw", "CScrCmd_RotateRoll", "CScr_StartPoisoning", "CScr_StopPoisoning", "CScr_IsPoisoned",
                        "CScrCmd_GetEntNum", "CScr_Show", "CScr_Hide", "CScr_SetForceNotSimple", "CScr_ClearMaterialOverride",
                        "CScr_SetStepTriggerSound", "CScr_ClearStepTriggerSound", "CScr_SetAmbientTrigger")),
    case("CScrCmd_SetViewModelRenderFlag", seeds=150),
    case("CScrCmd_GetEyeApprox", setup=eye),
    case("CScr_SetMaterialOverride", fakes={"Com_SurfaceTypeFromName": lambda mu: made["rnd"].choice((-1, 0, 5, 31))}),
    *(case(n, setup=world_models, fakes=arguments(ints=((0, 1, 2, 3),))) for n in ("CScr_HideStaticModel", "CScr_UnhideStaticModel")),
    entity("CScr_SetSonarEnabled"),
    case("CScr_DeleteFakeEnt", **ONE),
    client.field("CScr_SetOrigin"),
    client.field("CScr_SetAngles"),
    *(case(n) for n in ("CScr_SetAnimKnob", "CScr_SetAnimKnobLimited", "CScr_SetAnimKnobRestart", "CScr_SetAnimKnobLimitedRestart", "CScr_SetAnimKnobAll",
                        "CScr_SetAnimKnobAllLimited", "CScr_SetAnimKnobAllRestart", "CScr_SetAnimKnobAllLimitedRestart", "CScr_SetAnim", "CScr_SetAnimLimited",
                        "CScr_SetAnimRestart", "CScr_SetAnimLimitedRestart", "CScr_SetFlaggedAnim", "CScr_SetFlaggedAnimLimited", "CScr_SetFlaggedAnimRestart",
                        "CScr_SetFlaggedAnimLimitedRestart", "CScr_AnimScripted", "CScr_AnimFlaggedScripted", "CScr_SetFlaggedAnimKnob",
                        "CScr_SetFlaggedAnimKnobLimited", "CScr_SetFlaggedAnimKnobRestart", "CScr_SetFlaggedAnimKnobLimitedRestart", "CScr_SetFlaggedAnimKnobAll",
                        "CScr_SetFlaggedAnimKnobAllRestart")),

    *(case(n, setup=client.sound, fakes=COMMAND) for n in ("CScr_SoundSetMusicState", "CScr_SoundTimescale", "CScr_StopSound")),
    *(case(n, fakes={"Scr_GetFloat": number}) for n in ("CScr_SetHealthSnapshot", "CScr_SetLevelFadeSnapshot")),
    *(case(n, setup=playbacks, fakes=arguments(ints=((3, 4, 5, 6, 0x12345),))) for n in ("CScr_GetPlaybackTime", "CScr_GetKnownLength")),

    *(case(n, **ONE, observe={"Scr_AddVector": "ix"}) for n in ("CScr_GetLocalClientPos", "CScr_GetLocalClientAngles", "CScrCmd_GetCamPosByLocalClientNum",
                                                              "CScrCmd_GetCamAnglesByLocalClientNum")),
    # nothing sets CG_SetThirdPerson's first argument, the local client, which it doesn't read
    case("CScr_SetThirdPerson", **params(0, 1, 1), **ONE, observe={"CG_SetThirdPerson": "xb"}),
    case("CScrCmd_GetStance", setup=stance, ask=(0xBE, 0x38, 0xE0), **ONE),
    case("CScr_GetLocalPlayers", setup=snapshot_values),
    *(case(n, setup=free_camera, seeds=250) for n in ("CScrCmd_DemoIsAnyFreeMoveCamera", "CScrCmd_DemoIsMovieCamera", "CScrCmd_DemoIsEditCamera", "CScrCmd_DemoIsDollyCamera")),
    *(case(n, setup=ai_types, fakes=arguments(ints=AI)) for n in ("CScr_ScriptCallbackOnFootstepEvent", "CScr_UseFootstepTable", "CScr_UseFootstepFXTable")),
    case("CScr_BulletTracer", fakes={"Tracer_Spawn": seen(X.UC_X86_REG_RDX, X.UC_X86_REG_R8)}, observe={"Tracer_Spawn": "ixxqi"}),
    case("CScr_RopePulse", fakes={"Rope_ExplosionEvent": seen(X.UC_X86_REG_RCX)}, observe={"Rope_ExplosionEvent": "xffii"}),
    case("CScr_IsMixerLightBehaviorHardCoded", ask=(0x53E, 0x530, 0x532, 0x534, 0x100)),
    case("CScr_IsMixerBehaviorHardCoded", ask=(0x53E, 0x530)),

    # ---- the second part ----
    case("CScr_RandomInt", fakes=arguments(ints=((0, 1, 5, 100, -1, 0x7FFFFFFF),))),
    case("CScr_RandomFloat", fakes={"Scr_GetFloat": number}),
    case("CScr_StopFX", setup=effect_handles, fakes=arguments(ints=((0,), (0x10007, 0x20007, 0x30007, 0, 0x10008))), seeds=150),
    *(case(n, **params(*range(10))) for n in ("CScr_box",)),
    *(case(n) for n in ("CScr_Distance", "CScr_Distance2D", "CScr_DistanceSquared", "CScr_VectorDot", "CScr_VectorCross", "CScrCmd_IsLocalPlayer",
                        "CScr_GetClientFieldVersion", "CScr_GetEntityAnimRate", "CScr_IsDemoPlaying")),
    case("CScr_VectorNormalize", fakes={"Scr_GetVector": lambda mu: server.vector(mu, more=(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, float("nan")))}),
    *(case(n, fakes={"Scr_GetFloat": fraction}) for n in ("CScr_VectorLerp", "CScr_LerpVector", "CScr_LerpFloat")),
    case("CScr_GetMinBitCountForNum", fakes=arguments(ints=((0, 1, 2, 3, 255, 256, -1, 0x7FFFFFFF),))),
    *(case(n, fakes={"Scr_GetFloat": fraction}) for n in ("CScr_min", "CScr_max", "CScr_floor", "CScr_ceil")),
    case("CScr_IsString", **params(0, 1, 1)),
    case("CScr_IsSubStr", setup=lambda w, rnd: server.words(w, rnd, ("", "a", "ab", "cab", "b")), imports={"vcruntime140.dll!strstr": (strstr, 0)}),
    case("CScr_ArrayRemoveValue", **params(1, 2, 3, 3), fakes={"Scr_GetPointerType": lambda mu: 0x15}),
    case("CScr_ArrayCopy", fakes={"Scr_GetPointerType": lambda mu: 0x15, "AllocVariable": lambda mu: (mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<I", 0x1234)), POOL + 0x6000)[1]},
         observe={"AllocVariable": "ix"}),
    *(case(n, **ONE) for n in ("CScr_ClientHasSnapShot", "CScr_GetServerTime", "CScrCmd_GetWeaponPosFrac", "CScr_IsOnTurret", "CScr_GetLocalPlayer",
                               "CScr_GetServerVolumetricFogDensity")),
    case("CScr_AimingAtFriendly", setup=lambda w, rnd: w.write(CG + PS + 0x10, struct.pack("<I", rnd.getrandbits(5))), **ONE),
    case("CScr_ShowUI", setup=menus, fakes=arguments(ints=((0,), (0,), (0, 1)))),
    *(case(n, setup=dvar_names, fakes={"Dvar_ValueToString": value_text, "Dvar_FindMalleableVar": lambda mu: made["rnd"].choice((0, POOL + 0x7000, POOL + 0x7100))},
           observe={"Dvar_ValueToString": "qx"}) for n in ("CScr_GetDebugDvar", "CScr_GetDebugDvarInt", "CScr_GetDebugDvarFloat")),
    *(case(n, setup=dvar_names, fakes={"Dvar_FindMalleableVar": lambda mu: made["rnd"].choice((0, POOL + 0x7000))}) for n in ("CScr_SetDvarInt", "CScr_SetDvarFloat")),
    entity("CScr_SetEntityAnimRate", fakes={"Scr_GetFloat": fraction}),
    entity("CScr_ForceInfraredMaterialsStreaming"),
    case("CScrCmd_Earthquake", args="i", ranges={0: (0, 3)}, fakes={"CG_StartShakeCamera": seen(X.UC_X86_REG_R9)}, observe={"CG_StartShakeCamera": "ifixf"}),
    case("CScrCmd_UnderWater", fakes={"CM_GetWaterHeight": height}, observe={"CM_GetWaterHeight": "xff"}),
    # the Store compiled AddLeanToPosition for the roll and the distance it is always given: nothing sets those two
    case("CScr_GetLocalClientEyePos", fakes={**arguments(ints=(CLIENT,)), "AddLeanToPosition": seen(X.UC_X86_REG_RCX, out=(X.UC_X86_REG_RCX, 3))}, observe={"AddLeanToPosition": "xff"}),
    *(case(n, setup=weapon_states, **ONE) for n in ("CScr_IsThrowingGrenade", "CScr_IsMeleeing", "CScr_IsSwitchingWeapons")),
    *(case(n, setup=client.sound, fakes=COMMAND) for n in ("CScr_SoundLoopEmitter", "CScr_SoundStopLoopEmitter", "CScr_SoundLineEmitter", "CScr_SoundStopLineEmitter")),
    case("CScr_StopLocalSound", setup=heard, fakes={**arguments(ints=(CLIENT,)), **COMMAND, "SND_FindAliasId": lambda mu: made["rnd"].choice((0, 77, 78))}),
    case("CScr_SoundPlaying", setup=playbacks, fakes=arguments(ints=((3, 4, 5, 6),))),
    *(case(n, **params(1, 2, 3, 3), fakes=arguments(ints=((0, 1, 1, 2), (0, 1)))) for n in ("CScr_ForceAmbientRoom", "CScr_ForceAmbientPackage")),
    case("CScr_SetDemoLockOnValues", setup=ai_types, fakes=arguments(ints=(AI[0], (5, 6, 7)))),

    # ---- cg_scr_main_mp.cpp ----
    case("CScr_IsADS", setup=lambda w, rnd: w.write(CG + 0x48288, struct.pack("<f", rnd.choice((0.0, 0.1, -1.0, 1.0, float("nan"))))), **ONE),
    case("CScr_GetExtraCamStatic", setup=scramblers, **ONE),
    case("CScr_IsCameraSpikeToggled", setup=lambda w, rnd: w.write(CG + 0x480B8, struct.pack("<Q", rnd.choice((0, 0x800000, 0x400000, 0xFFFFFFFF7FFFFF)))), **ONE),
    case("CScr_SetExtraCamEntity", **params(1, 2, 2), fakes={**arguments(ints=(CLIENT,)), "Scr_GetEntityRef": lambda mu: made["rnd"].randrange(4) | 0x10000}),
    case("CScr_GetLocalPlayerTeam", setup=teams, **ONE, ends=(NO_CLIENT,)),
    case("CScr_PlayerBeingSpectated", setup=lambda w, rnd: w.write(CG + 0x480C0, struct.pack("<I", rnd.choice((0, 2, 8, 0x10, 5, 0xFFFFFFE5)))), **ONE, ends=(NO_CLIENT,)),
    case("CScr_GetParentEntity", args="i", ranges={0: (0, 3)}, fakes={"CG_EntGetLinkToParent": lambda mu: made["rnd"].choice((0, ENTITIES, ENTITIES + ENTITY_SIZE))}),
    *(entity(n) for n in ("CScrCmd_SetRenderInThirdPersonSpectate", "CScrCmd_OverrideLightingOrigin", "CScr_SetSonarAttachmentEnabled")),
    case("CScr_StopWaterSheetFX", setup=sheeting, fakes={**arguments(ints=(CLIENT,)), "Scr_GetFloat": number}, seeds=150),
    case("CScr_setHideGumpAlpha", setup=gump, imports={"winmm.dll!timeGetTime": (clock, 0)}, **ONE),
    case("CScr_GetRope", setup=rope_list, fakes={"Scr_GetConstString": lambda mu: made["rnd"].choice((3, 4, 5))}, observe={"Scr_GetConstString": "ii"}),
    case("CScr_SetTeamFlagAsAway", setup=client.slots, fakes={**arguments(ints=(CLIENT, (0,), (0, 1))), "Scr_GetTeam": lambda mu: made["rnd"].choice((1, 2, 0, 3))}, ends=(NO_CLIENT,)),
    case("CScr_DeleteFX", setup=effect_handles, fakes=arguments(ints=((0,), (0x10007, 0x20007, 0x30007, 0, 0x10008), (0, 1))), seeds=150),
    case("CScr_PrecacheAnimStateDef", setup=hosting),
    *(case(n, setup=melee, **ONE) for n in ("CScr_GetCurrentWeapon", "CScr_GetCurrentWeaponIncludingMelee")),
    *(case(n, fakes=arguments(ints=(CLIENT, (0, 1, 2, -1, 0x12345)))) for n in ("CScr_SetLocalRadarEnabled", "CScr_SetLocalRadarPosition", "CScr_SetExtraCamActive", "CScr_SetExtraCamStatic",
        "CScr_SetExtraCamOrigin", "CScr_SetExtraCamAngles", "CScr_InitClientObjectives", "CScr_SetLutVolumeActiveBank", "CScr_SetLutScriptIndex",
        "CScr_SetWorldFogActiveBank", "CScr_EnableDarkness")),
    case("CScr_SetMultiExtraCamActive"),
    case("CScr_LaunchDynEnt", **params(2, 3), fakes={"DynEntCl_Launch": seen(X.UC_X86_REG_RDX, X.UC_X86_REG_R8)}, observe={"DynEntCl_Launch": "hxx"}),
    case("CScr_setTeamReviveIcon", setup=names_given, fakes={"Scr_GetTeam": lambda mu: made["rnd"].randrange(9)}),
    *(case(n, setup=scramblers) for n in ("CScr_SetEnemyGlobalScrambler", "CScr_GetFriendlyScramblerAmount", "CScr_GetEnemyScramblerAmount", "CScr_IsScrambled",
                                          "CScr_ClearNearestEnemyScrambler", "CScr_RemoveAllFriendlyScramblers")),
    # nothing sets CG_AddFriendlyScrambler's first argument, the local client, which it doesn't read
    case("CScr_AddFriendlyScrambler", observe={"CG_AddFriendlyScrambler": "xffi"}),
    case("CScr_RemoveFriendlyScrambler", setup=scramblers, fakes=arguments(ints=((0, 1, 2, 3, 4, 5, 6),))),
    *(case(n, fakes={"Scr_GetFloat": number}) for n in ("CScr_SetEnemyScramblerAmount", "CScr_SetFriendlyScramblerAmount")),
    case("CScr_SetNearestEnemyScrambler", fakes={"Scr_GetEntityRef": lambda mu: made["rnd"].randrange(4)}),
    case("CScr_SetAlphaFadeForName", args="i", ranges={0: (0, 17)}),
]
