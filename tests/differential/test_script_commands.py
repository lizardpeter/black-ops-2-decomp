"""The server game's script commands and entity spawn functions (game/, game_mp/), Store build.

Inputs come from the original functions (auto.py): a made-up entity, vehicle or actor, every engine string and level
field they read, and made-up results from the script argument functions they call.
"""
import struct

from auto import POOL, auto
from unicorn import x86_const as X
from store_globals import at


def strings(w, rnd):
    w.u64(at(0x142275610), POOL)  # the string table: ids up to a few thousand stay in made-up memory


def clients(w, rnd):
    strings(w, rnd)
    # svs.clients: far enough back that client n's bot state (+0x4048C + 0x4E380 * n) lies in made-up memory for one n
    w.u64(at(0x142FFE118), POOL + 0x1000 - 0x4048C - 0x4E380 * rnd.randrange(3))


COMMANDS = """
GScr_PrecacheTurret ScrCmd_ReportUser ScrCmd_SetMoveSpeedScale GScr_ConnectPaths Scr_SetStableMissile
GScr_SetFOVForKillcam GScr_UseTriggerRequireLookAt GScr_SetWorldFogActiveBank Scr_PrecacheModel Scr_PrecacheShader
Scr_PrecacheString Scr_PrecacheRumble GScr_SetTeamScore GScr_SetClientNameMode
GScr_GetTagOrigin GScr_MapRestart GScr_MissionFailed GScr_AddTestClient GScr_BanPlayer
GScr_MakeGrenadeDud GScr_SetTeam GScr_RemoveInfluencer GScr_EnableInfluencer
GScr_SetInfluencerTeamMask GScr_ClearClientFlag GScr_IsSprinting Helicopter_Think
GetEntity GScr_SetupLightEntity GScr_Throw GScr_CreatePrintChannel Scr_SoundFade GScr_IsEMPJammed
GScr_SetSpawnerTeam ScrCmd_Unlink GScr_SetTurretSpinning GScr_SetCharacterIndex GScr_UsePlayerFootstepTable
ScrCmd_SendAIScriptVals GScr_SendAIScriptKeys GScr_BBPostDemoStreamStatsForRound Scr_ReadOnlyField
VehicleScr_ReadOnly ClientScr_ReadOnly ActorScr_ReadOnly SentientScr_ReadOnly ClientScr_SetForceSpectatorClient
HECmd_GetHudElem Scr_MissileDeleteAttractor
Actor_Get ActorCmd_TrimPathToAttack ActorCmd_TraverseMode ActorCmd_GetAnglesToLikelyEnemyPath ScrCmd_animcustom
ActorCmd_ClearPotentialThreat ActorCmd_SetFlashBanged ActorCmd_AllowPitchAngle
ActorCmd_StartScriptedAnim ActorScr_SetAlertLevel Scr_UnsetTurretNode Scr_SetEnableNode
SP_trigger_multiple SP_trigger_hurt SP_trigger_once SP_trigger_lookat SP_trigger_ik_playerclip_terrain
SP_info_volume SP_script_origin VEH_GetOccupantsTeam
""".split()
VEHICLES = """
CMD_VEH_GetModel CMD_VEH_SetBrake CMD_VEH_GetBrake CMD_VEH_GetHandBrake CMD_VEH_GetScriptBrake
CMD_VEH_SetVehicleLookatText CMD_VEH_NearGoalNotifyDist
CMD_VEH_GetGunnerTargetVec CMD_VEH_ClearGunnerTarget CMD_VEH_SetGunnerTurretOnTargetRange
""".split()

CASES = [auto(name, setup=strings, seeds=240) for name in COMMANDS]
CASES += [auto(name, setup=strings, seeds=240, pointers=0.8) for name in VEHICLES]
CASES += [auto(name, setup=clients, seeds=240) for name in ("G_SelectWeapon",)]
CASES += [auto("ActorCmd_SetPotentialThreat", setup=strings, seeds=240, keep=("_libm_sse2_sincosf_",))]


def vector_out(mu, register, values):
    """Fills in a vec3_t the function passes to be filled."""
    mu.mem_write(mu.reg_read(register), struct.pack("<3f", *values))


# commands that return a vector: the callee that makes it fills it in, and Scr_AddVector's is compared by contents
def vectors(name, out, register, spec, **more):
    def fill(mu):
        vector_out(mu, register, (1.5, -2.25, 1000.0))
        if name.startswith("CMD_VEH"):
            vector_out(mu, X.UC_X86_REG_R9, (3.0, 4.5, -5.0))
        return state["n"] % 4

    state = {"n": 0}

    def setup(w, rnd):
        strings(w, rnd)
        state["n"] = rnd.randrange(4)
        state["w"] = w

    def add(mu):
        state["w"].m.program_write(POOL + 0x1F000, bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 12)))

    return auto(name, setup=setup, seeds=240, calls={"Scr_AddVector": "v:ix"}, fakes={out: fill, "Scr_AddVector": add},
                observe={out: spec}, **more)


CASES += [
    vectors("ScrCmd_GetEye", "Sentient_GetEyePosition", X.UC_X86_REG_RDX, "qx"),
    vectors("GScr_GetTagAngles", "AxisToAngles", X.UC_X86_REG_RDX, "qx"),
    vectors("CMD_VEH_GetSeatFiringOrigin", "VEH_GetSeatFiringOriginAngles", X.UC_X86_REG_R8, "qixx", pointers=0.8),
    vectors("CMD_VEH_GetSeatFiringAngles", "VEH_GetSeatFiringOriginAngles", X.UC_X86_REG_R8, "qixx", pointers=0.8),
]


def spawn_point(mu):
    vector_out(mu, X.UC_X86_REG_R8, (10.75 * (1 + mu.reg_read(X.UC_X86_REG_RDX)), -20.5, 1e5))


CASES.append(auto("Scr_PredictSpawnPoint", setup=strings, seeds=240, fakes={"Scr_GetVector": spawn_point},
                  observe={"Scr_GetVector": "iix", "va": "siiii"}))


def entity(kinds):
    """GetEntity gives an entity of one of `kinds` (eType), with every pointer valid."""
    made = {}

    def setup(w, rnd):
        clients(w, rnd)
        ent = POOL + 0x2000
        made["ent"] = ent
        w.write(ent, struct.pack("<I", rnd.randrange(3)))
        w.write(ent + 0xD8, struct.pack("<H", rnd.choice(kinds)))
        for i, field in enumerate((0x158, 0x160, 0x168, 0x170, 0x180)):
            w.u64(ent + field, 0 if kinds == (1,) and rnd.random() < 0.2 else POOL + 0x3000 + 0x40 * i)
        w.write(POOL + 0x1000, struct.pack("<I", rnd.choice((0, 1, 1))))

    return {"setup": setup, "seeds": 120, "fakes": {"GetEntity": lambda mu: made["ent"]}}


def few_arguments(w, rnd):
    strings(w, rnd)
    w.write(at(0x142483EF0) + 0x30, struct.pack("<I", rnd.randrange(6)))  # gScrVmPub's outparamcount


def attractors(w, rnd):
    """Some of the 32 attractors taken from the first on, or all of them."""
    taken = rnd.randrange(33)
    w.write(at(0x143E461B0), b"".join((b"\1" if i < taken else b"\0") + bytes(0x1B) for i in range(32)))


CASES += [
    auto("Missile_GetFreeAttractor", setup=attractors, seeds=120),
    auto("Scr_GetTeamFlags", "0", setup=few_arguments, seeds=120),
    auto("GScr_GetTeam", **entity((0, 1, 4, 14, 16))),
    auto("GScr_isTestClient", **entity((1,))),
    # the reference is a path node half the time
    auto("Scr_GetPathnode", setup=strings, calls={"Scr_GetEntityRef": "q:ii"}, seeds=120,
         fakes={"Scr_GetEntityRef": lambda mu: (mu.reg_read(X.UC_X86_REG_RDX) % 2 + 1) << 16 | 3}),
]
