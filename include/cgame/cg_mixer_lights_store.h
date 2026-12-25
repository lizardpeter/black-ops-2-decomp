// cgame/cg_scr_main.cpp, Store build: the light mixers of the client scripts, each a light entity whose intensity two
// behaviours take turns at.
#pragma once
#ifdef T6_STORE
#include "cgame/cg_script_store.h"

#include <float.h>

struct _mixerLight_t;

struct _lightModel_t
{
	short state;
	short onModelIndex;
	short offModelIndex;
	unsigned int tagName;
	const FxEffectDef *fxDef;
	centity_t *pParentEnt;
	centity_t *modelEntity[1];
	int fxId[1];
};
static_assert(sizeof(_lightModel_t) == 0x30, "_lightModel_t (Store)");

union _lightLogicParam_t  // -FLT_MAX for one that wasn't given
{
	int i;
	float f;
	unsigned int s;
};

struct _lightParams_t
{
	bool bPaused;
	vec4_t color;
	float intensity;
	float radius;
	float fovInner;
	float fovOuter;
	void (*pLightLogic)(_mixerLight_t *mixer, _lightParams_t *channel, const cg_t *cgameGlob, bool dominant);
	union  // lightLogicParams_t: what the behaviour takes (param) and what it keeps
	{
		_lightLogicParam_t param[24];
	} params;
	short state;
	short nextState;
	_mixerLight_t *pMixer;
};
static_assert(sizeof(_lightParams_t) == 0xA0, "_lightParams_t (Store)");
static_assert(__builtin_offsetof(_lightParams_t, pLightLogic) == 0x28 && __builtin_offsetof(_lightParams_t, pMixer) == 0x98,
              "_lightParams_t (Store)");

struct _mixerLight_t
{
	centity_t *pLight[1];
	_lightParams_t lightChannel[2];
	float ltrRampTime;
	float rtlRampTime;
	bool bActive;
	int startCrossfadeTime;
	unsigned char mixPos;
	float mixVal;
	void (*pMixerLogic)(_mixerLight_t *mixer, const cg_t *cgameGlob);
	float rotateTime;
	int nextRotateEndTime;
	_lightLogicParam_t p[4];
	short state;
	_lightModel_t spinnerModels;
	_lightModel_t lightModels;
	int exploderID;
	unsigned int bHasExploder;  // bit 0
};
static_assert(sizeof(_mixerLight_t) == 0x1F0, "_mixerLight_t (Store)");  // CScr_AllocateMixerLights 1401301F0
static_assert(__builtin_offsetof(_mixerLight_t, p) == 0x170 && __builtin_offsetof(_mixerLight_t, state) == 0x180, "_mixerLight_t.p");
static_assert(__builtin_offsetof(_mixerLight_t, spinnerModels) == 0x188 && __builtin_offsetof(_mixerLight_t, lightModels) == 0x1B8,
              "_mixerLight_t.spinnerModels");

extern _mixerLight_t *gLightMixerPool;

// name made up: a light entity's mixer, by the number in its state (0: it has none)
inline _mixerLight_t *CG_GetMixerLight(const centity_t *cent)
{
	const unsigned int mixerIndex = cent->nextState.lerp.u.primaryLight.mixerIndex;
	return mixerIndex ? &gLightMixerPool[mixerIndex - 1] : nullptr;
}
bool CG_CheckMixerLight(const centity_t *cent);
int CG_GetMixerLightSide(int paramIndex);
void CG_SetMixerLightIntensity(_mixerLight_t *pMixer, _lightParams_t *pChannel, float intensity, bool bDominant);
void CG_CreateLightModelsAndFX(_mixerLight_t *pMixer, _lightModel_t *pLightModel, short modelIndex, const FxEffectDef *fxDef,
                               unsigned int tag);
#endif
