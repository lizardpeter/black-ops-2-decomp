// bgame/bg_weapons_view.h: how the gun moves in the hands, Store x64 layout.
#pragma once
#include "bgame/bg_public.h"

// The gun's state across frames, by CG_BuildWeaponState from the cg_t (and back by CG_SaveWeaponState) or by the server
// from the gclient_s. The server PDB's, with the Store's pointers.
struct weaponState_t
{
	const playerState_s *ps;
	float xyspeed;
	float frametime;  // seconds
	float fLastIdleFactor;
	int time;         // the game's time less playerState_s.deltaTime, as damageTime
	int damageTime;
	float v_dmg_pitch;
	float v_dmg_roll;
	int *removeMeUnusedInt;
	vec3_t baseAngles;
	vec3_t baseOrigin;
	vec3_t recoilAngles;
	vec3_t recoilSpeed;
	vec3_t swayAngles;
	vec3_t swayOrigin;
	vec3_t swayViewAngles;  // where the view looked when the sway was last moved
	vec3_t bobAngles;
	int shellShockStart;
	int shellShockDuration;
	int shellShockFadeTime;
	vec3_t damageKickAngles;  // not in the server's PDB; name made up: the damage kick this call added
	bool useDamageKickAngles;  // name made up: add damageKickAngles as the client sent them instead
};
static_assert(__builtin_offsetof(weaponState_t, frametime) == 0xC, "weaponState_t.frametime (Store)");       // 14066008A
static_assert(__builtin_offsetof(weaponState_t, baseAngles) == 0x30, "weaponState_t.baseAngles (Store)");    // 14065FC27
static_assert(__builtin_offsetof(weaponState_t, recoilSpeed) == 0x54, "weaponState_t.recoilSpeed (Store)");  // 140660185
static_assert(__builtin_offsetof(weaponState_t, swayViewAngles) == 0x78, "weaponState_t.swayViewAngles (Store)");  // 14065F713
static_assert(__builtin_offsetof(weaponState_t, damageKickAngles) == 0x9C, "weaponState_t.damageKickAngles (Store)");

void BG_CalculateWeaponMovement_Base_Internal_WeaponState(const weaponState_t *ws, vec3_t &pos, vec3_t &angles);
void BG_CalculateWeaponMovement_Base_Internal_Movement(const weaponState_t *ws, float minSpeed, vec3_t &pos, vec3_t &angles);
void BG_CalculateWeaponMovement_Base(weaponState_t *ws);
void BG_CalculateWeaponMovement_Sway(weaponState_t *ws);
void BG_CalculateWeaponMovement_Bob(weaponState_t *ws);
bool BG_CalculateWeaponMovement_GunRecoil_SingleAngle(float *angle, float *speed, float frametime, float maxAngle,
                                                      float accel, float speedMax, float speedDecay, float staticDecay);
void BG_SetWeaponMovementAngles(weaponState_t *ws, vec3_t *angles);
void BG_SetWeaponMovementOrigin(weaponState_t *ws, vec3_t *origin);  // name made up: inlined in the server
float BG_CalculateViewMovement_VerticalBobFactor(const playerState_s *ps, float cycle, float speed);
float BG_CalculateViewMovement_HorizontalBobFactor(const playerState_s *ps, float cycle, float speed);
float BG_CalculateWeaponMovement_VerticalBobFactor(const playerState_s *ps, float cycle, float speed);
float BG_CalculateWeaponMovement_HorizontalBobFactor(const playerState_s *ps, float cycle, float speed);
void BG_ComputeAndApplyWeaponMovement_IdleAngles(weaponState_t *ws, vec3_t &angles);
void BG_ComputeAndApplyWeaponMovement_DamageKickAngles(weaponState_t *ws, vec3_t &angles);
void BG_CalculateWeaponMovement(weaponState_t *ws, vec3_t *origin, vec3_t *angles);
