// bgame/bg_animation.cpp and bg_animconditions.cpp (CoDMPServer_PC: bg_animation.obj, bg_animconditions.obj)
//
// Which animations the players show, by mp/playeranim.script. Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_animation.cpp"

#include "bgame/bg_animation_store.h"
#include "game_mp/g_local_mp.h"
#include "universal/dvar.h"
#include "xanim/xanim_store.h"
#include <ctype.h>

extern const dvar_t *player_runThreshhold;
extern const dvar_t *player_moveThreshhold;
extern const dvar_t *player_knockbackMoveThreshhold;

enum scriptInstance_t : int;
void Scr_FindAnim(scriptInstance_t inst, const char *filename, const char *animName, scr_anim_s *anim, int user);

enum
{
	MAX_ANIM_VEHICLES = 16,  // name made up
	VEHICLE_NAME_LENGTH = 24,
};

T6_STATIC animStringItem_t animVehicleNameStr[MAX_ANIM_VEHICLES] T6_AT("", "animVehicleNameStr");
T6_STATIC int animVehicleTypes[MAX_ANIM_VEHICLES] T6_AT("", "animVehicleTypes");
T6_STATIC char animVehicleNameStrings[MAX_ANIM_VEHICLES][VEHICLE_NAME_LENGTH] T6_AT("", "animVehicleNameStrings");
T6_STATIC int animVehicleSeats[MAX_ANIM_VEHICLES] T6_AT("", "animVehicleSeats");
T6_STATIC loadAnim_t *g_pLoadAnims T6_AT("", "g_pLoadAnims");          // while mp/playeranim.script is read
T6_STATIC unsigned int *g_piNumLoadAnims T6_AT("", "g_piNumLoadAnims");

// What fills in a player's conditions: from the movement, and from the entity a snapshot brings
T6_GLOBAL void (*localClientConditionUpdateFunc[25])(pmove_t *pm);
T6_GLOBAL void (*clientConditionUpdateFunc[25])(const entityState_s *es, const clientInfo_t *ci);

// 00925B80  bg_animation.cpp, inlined: -1 is kept for the end of a table
static int BG_StringHashValue(const char *fname)
{
	int hash = 0;
	for (int i = 119; *fname; ++fname, ++i)
		hash += (char)tolower(*fname) * i;
	return hash == -1 ? 0 : hash;
}

// 00925D00  bg_animation.cpp:691 (1406046A0): the number of an animation of the players' tree. While the script is read,
// an animation not seen before is added.
int BG_AnimationIndexForString(const char *string)
{
	if (g_pLoadAnims)
	{
		const int hash = BG_StringHashValue(string);
		for (unsigned int i = 0; i < *g_piNumLoadAnims; ++i)
		{
			if (hash == g_pLoadAnims[i].iNameHash && !I_stricmp(string, g_pLoadAnims[i].szAnimName))
				return i;
		}
		loadAnim_t *anim = &g_pLoadAnims[*g_piNumLoadAnims];
		Scr_FindAnim((scriptInstance_t)0, "multiplayer", string, &anim->anim, bgs->anim_user);
		char *to = anim->szAnimName;  // strcpy: a name of 64 or more runs into the next animation (as the server)
		do
			*to++ = *string;
		while (*string++);
		anim->iNameHash = hash;
		return (*g_piNumLoadAnims)++;
	}
	const int hash = BG_StringHashValue(string);
	const animScriptData_t *data = bgs->animData;
	for (unsigned int i = 0; i < data->numAnimations; ++i)
	{
		if (hash == data->animations[i].nameHash && !I_stricmp(string, data->animations[i].name))
			return i;
	}
	BG_AnimParseError("BG_AnimationIndexForString: unknown player animation '%s'", string);
	return -1;
}

// 00926010  bg_animation.cpp:897 (140604A50): adds a vehicle the script may ask about, unless it is there. The server
// asserts that there is room for it and the end of the table; the Store writes past both.
void BG_AddVehicleName(const char *vehName, int vehType, int drivers, int gunners, int passengers)
{
	int i;
	for (i = 0; animVehicleNameStr[i].string && i < MAX_ANIM_VEHICLES; ++i)
	{
		if (!I_stricmp(vehName, animVehicleNameStr[i].string))
			return;
	}
	I_strncpyz(animVehicleNameStrings[i], vehName, VEHICLE_NAME_LENGTH);
	animVehicleNameStr[i].string = animVehicleNameStrings[i];
	animVehicleNameStr[i].hash = BG_StringHashValue(vehName);
	animVehicleTypes[i] = vehType;
	// the driver's seat is bit 0, the gunners' 1 to 4, the passengers' from 5
	animVehicleSeats[i] = 0;
	if (drivers > 0)
		animVehicleSeats[i] = 1;
	for (int seat = 0; seat < gunners; ++seat)
		animVehicleSeats[i] |= 1 << ((seat + 1) & 0x1F);
	for (int seat = 0; seat < passengers; ++seat)
		animVehicleSeats[i] |= 1 << ((seat + 5) & 0x1F);
	animVehicleNameStr[i + 1].string = nullptr;
	animVehicleNameStr[i + 1].hash = -1;
}

// 00928EA0  bg_animation.cpp:4286, inlined: forgets an animation that has faded out
static void BG_PlayerAnimation_VerifyAnim(const XAnimTree_s *pAnimTree, lerpFrame_t *lf)
{
	if (lf->animationNumber && XAnimGetWeight(pAnimTree, lf->animationNumber & ~ANIM_TOGGLEBIT) == 0.0f)
	{
		lf->animationNumber = 0;
		lf->animation = nullptr;
		lf->animationTime = 167;
	}
}

// 0092A3A0  bg_animation.cpp:5050 (14060D1D0)
void BG_PlayerAnimation(LocalClientNum_t localClientNum, const entityState_s *es, clientInfo_t *ci, vec3_t origin,
                        vec3_t angles)
{
	BG_PlayerAngles(localClientNum, es, ci);
	for (auto *update : clientConditionUpdateFunc)  // BG_UpdateConditions
		update(es, ci);
	XAnimTree_s *pAnimTree = ci->pXAnimTree;
	BG_PlayerAnimation_VerifyAnim(pAnimTree, &ci->legs);
	BG_PlayerAnimation_VerifyAnim(pAnimTree, &ci->torso);
	if (ci->leftHandGun && !(ci->torso.animationNumber & ~ANIM_TOGGLEBIT))
	{
		ci->leftHandGun = 0;
		ci->dobjDirty = 1;
	}
	BG_RunLerpFrameRate(localClientNum, ci, &ci->legs, es->anim.legsAnim, es, origin, angles);
	BG_RunLerpFrameRate(localClientNum, ci, &ci->torso, es->anim.torsoAnim, es, origin, angles);
}

// Stretches an event's animation to last as long as the weapon's time, no more than bg_maxWeaponAnimScale (0.66 in the
// server's default; the Store has the number itself) from its own speed. Name made up: part of BG_AnimScriptEvent.
static void FitWeaponAnim(const playerState_s *ps, int animIndex)
{
	const float maxScale = 0.66f;
	animation_s *anim = &bgs->animData->animations[animIndex];
	int time;
	if (anim->flags & ANIMFL_FIT_WEAPON_TIME)
		time = ps->weaponTime;
	else if (anim->flags & ANIMFL_FIT_WEAPON_DELAY)
		time = ps->weaponDelay;
	else
		return;
	float rate = (float)anim->duration / (float)time;
	if (__builtin_fabsf(rate - 1.0f) > maxScale)
		rate = rate - 1.0f > 0.0f ? 1.0f + maxScale : 1.0f - maxScale;
	anim->forceAnimRate = rate;
}

// 0092D2E0  bg_animation.cpp:3523 (14060AD50): plays what the script has for an event, one of its commands at random
int BG_AnimScriptEvent(pmove_t *pm, scriptAnimEventTypes_t event, int isContinue, int force, unsigned int *holdrand)
{
	playerState_s *ps = pm->ps;
	for (auto *update : localClientConditionUpdateFunc)  // BG_UpdateLocalConditions
		update(pm);
	animScriptCommand_t *scriptCommand = BG_AnimScriptEventGetCommand(ps, event, holdrand);
	if (!scriptCommand)
		return -1;
	for (int i = 0; i < 2; ++i)
		FitWeaponAnim(ps, scriptCommand->animIndex[i]);
	return BG_ExecuteCommand(ps, scriptCommand, 1, isContinue, force);
}

// 00927D10  bg_animation.cpp:3619, inlined: makes one value a condition's only one
static void BG_SetConditionBit(int client, int condition, int value)
{
	bgs->clientinfo[client].clientConditions[condition] = 0;
	bgs->clientinfo[client].clientConditions[condition] |= 1u << value;
}

// 0092E650  bg_animconditions.cpp:161 (14060F230): standing, moving or running, by the speed over the ground
void BG_LocalEvalMoveStatus(pmove_t *pm)
{
	const float run = Dvar_GetFloat(player_runThreshhold);
	const float move = Dvar_GetFloat(player_moveThreshhold);
	const float knockbackMove = Dvar_GetFloat(player_knockbackMoveThreshhold);
	const playerState_s *ps = pm->ps;
	const float speedSquared = ps->velocity.x * ps->velocity.x + ps->velocity.y * ps->velocity.y;
	int status = ANIM_MOVESTATUS_STATIONARY;
	if (!(ps->pm_flags & PMF_KNOCKBACK) || speedSquared >= knockbackMove * knockbackMove)
	{
		if (speedSquared > run * run)
			status = ANIM_MOVESTATUS_RUNNING;
		else if (speedSquared > move * move)
			status = ANIM_MOVESTATUS_MOVING;
	}
	BG_SetConditionBit(ps->clientNum, ANIM_COND_MOVESTATUS, status);
}
#endif
