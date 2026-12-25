// cgame/cg_scr_main.cpp, Store build: the light mixers of the client scripts (cg_scr_main_store.cpp has the other
// commands). Each comment gives the server's address and line and the Store MP's address.
#define T6_SOURCE "cgame/cg_scr_main.cpp"
#ifdef T6_STORE
#include "cgame/cg_mixer_lights_store.h"
#include "game/g_scr_main_store.h"

#include <stdlib.h>

extern unsigned short *const cg_hardcodedLightBehaviorNames[12];  // script strings of scr_const
extern void (*const cg_hardcodedLightBehaviors[12])(_mixerLight_t *mixer, _lightParams_t *channel, const cg_t *cgameGlob,
                                                    bool dominant);
// name made up: CG_SetMixerLightIntensity's part for the models and the exploder a mixer switches at 0.3
void CG_SwitchMixerModels(_mixerLight_t *pMixer, float oldIntensity, float newIntensity);
centity_t *CG_Spawn(LocalClientNum_t localClientNum);
void CG_InitScriptMover(centity_t *cent);
DObj *CG_ScriptMover_GetDObj(LocalClientNum_t localClientNum, centity_t *cent);

static const float MIXER_ON_INTENSITY = 0.3f;  // name made up: below it a mixer's models are the unlit ones

// 0048E5E0  cgame/cg_scr_main.cpp:3974 (140130710)
void CG_SetMixerLightIntensity(_mixerLight_t *pMixer, _lightParams_t *pChannel, float intensity, bool bDominant)
{
	if (!(intensity > 0.0f))
		intensity = 0.0f;
	if (bDominant)
	{
		CG_SwitchMixerModels(pChannel->pMixer, pChannel->intensity, intensity);
		if (pMixer->pLight[0])
			pMixer->pLight[0]->nextState.lerp.u.primaryLight.intensity = intensity;
	}
	pChannel->intensity = intensity;
}

// 0048E750  cgame/cg_scr_main.cpp:4072 (140130790)
void CG_CreateLightModelsAndFX(_mixerLight_t *, _lightModel_t *pLightModel, short modelIndex, const FxEffectDef *fxDef,
                               unsigned int tag)
{
	if (!modelIndex || CL_GetLocalClientConnectionState(LOCAL_CLIENT_0) <= 8)
		return;
	centity_t *cent = CG_Spawn(LOCAL_CLIENT_0);
	if (cent)
	{
		cent->poseOrigin = pLightModel->pParentEnt->poseOrigin;
		cent->poseAngles = pLightModel->pParentEnt->poseAngles;
		CG_InitScriptMover(cent);
		cent->packed_bits[0] |= NEXT_VALID;
		cent->nextState.index = modelIndex;
		CG_ScriptMover_GetDObj(LOCAL_CLIENT_0, cent);
		pLightModel->modelEntity[0] = cent;
	}
	if (fxDef && tag)  // the entity isn't asked for again: it has to be there
		pLightModel->fxId[0] = static_cast<int>(CG_PlayBoltedEffect(LOCAL_CLIENT_0, fxDef, cent->nextState.number, tag));
}

// (140144650) name made up, inlined in the server: whether the entity is a light, which the mixers' commands need
bool CG_CheckMixerLight(const centity_t *cent)
{
	if (cent->nextState.eType == ET_LIGHT)
		return true;
	CSCR_ERROR(va("MakeMixerLight can only be called on ents that have been turned into lights using the 'makelight' command.  "
	              "Failed light is at (%0.2f, %0.2f, %0.2f)\n",
	              cent->poseOrigin.x, cent->poseOrigin.y, cent->poseOrigin.z));
	return false;
}

// 0049D2D0  cgame/cg_scr_main.cpp:14539 (1401448E0): 0 for the left channel, 1 for the right one: a number, or "left" and any
// other text. The Store has it for argument 0 alone.
int CG_GetMixerLightSide(int)
{
	if (Scr_GetType(SCRIPTINSTANCE_CLIENT, 0) == VAR_INTEGER)
	{
		int side = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
		if (side > 1)
			side = 1;
		return side < 1 ? 0 : side;
	}
	if (Scr_GetType(SCRIPTINSTANCE_CLIENT, 0) == VAR_STRING)
		return Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 0) != scr_const.left;
	return 0;
}

// name made up: the entity's mixer, nullptr after an error
static _mixerLight_t *CScr_GetMixerLight(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!CG_CheckMixerLight(cent))
		return nullptr;
	_mixerLight_t *mixer = CG_GetMixerLight(cent);
	if (!mixer)
		CSCR_ERROR("Attempt to call light mixer function on a light that doesn't have a mixer associated with it.");
	return mixer;
}

// name made up: a model a script names, by its name or by "*" and its number; 0 for ""
static short GetMixerModelIndex(const char *name, const char *error)
{
	if (!*name)
		return 0;
	if (*name == '*')
		return static_cast<short>(atoi(name + 1));
	const short index = static_cast<short>(CG_GetModelIndex(name, LOCAL_CLIENT_0));
	if (index < 0)
		Scr_Error(SCRIPTINSTANCE_CLIENT, va(error, name), true);
	return index;
}

// 0049D330  cgame/cg_scr_main.cpp:14566 (1401449B0)
void CScr_SetMixerLightModels(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	const scr_entref_t parent = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 0);
	centity_t *parentEnt = CG_GetEntity(static_cast<LocalClientNum_t>(parent.client), parent.entnum);
	mixer->lightModels.onModelIndex =
	    GetMixerModelIndex(Scr_GetString(SCRIPTINSTANCE_CLIENT, 1), "Light model '%s' not precached\n");
	mixer->lightModels.pParentEnt = parentEnt;
	mixer->lightModels.offModelIndex =
	    GetMixerModelIndex(Scr_GetString(SCRIPTINSTANCE_CLIENT, 2), "Light model '%s' not precached\n");
	if (mixer->pLight[0]->nextState.lerp.u.primaryLight.intensity < MIXER_ON_INTENSITY)
		parentEnt->nextState.index = mixer->lightModels.offModelIndex;
	else
		parentEnt->nextState.index = mixer->lightModels.onModelIndex;
}

// 0049D570  cgame/cg_scr_main.cpp:14644 (140144CC0)
void CScr_SetMixerSpinModels(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	const scr_entref_t parent = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 0);
	centity_t *parentEnt = CG_GetEntity(static_cast<LocalClientNum_t>(parent.client), parent.entnum);
	mixer->spinnerModels.onModelIndex =
	    GetMixerModelIndex(Scr_GetString(SCRIPTINSTANCE_CLIENT, 1), "Spin model '%s' not precached\n");
	mixer->spinnerModels.pParentEnt = parentEnt;
	mixer->spinnerModels.offModelIndex =
	    GetMixerModelIndex(Scr_GetString(SCRIPTINSTANCE_CLIENT, 2), "Spin model '%s' not precached\n");
	if (Scr_GetType(SCRIPTINSTANCE_CLIENT, 3) != VAR_UNDEFINED)
	{
		mixer->spinnerModels.fxDef = cgsArray->fxs[Scr_GetInt(SCRIPTINSTANCE_CLIENT, 3)];
		mixer->spinnerModels.tagName =
		    SL_FindLowercaseString(SL_ConvertToString(Scr_GetConstLowercaseString(SCRIPTINSTANCE_CLIENT, 4)));
	}
}

// 0049D7F0  cgame/cg_scr_main.cpp:14740 (140145040)
void CScr_SetMixerLightBehavior(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	_lightParams_t *channel = &mixer->lightChannel[CG_GetMixerLightSide(0)];
	const unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 1);
	for (int i = 0; i < 12; ++i)
	{
		if (name == *cg_hardcodedLightBehaviorNames[i])
		{
			channel->pLightLogic = cg_hardcodedLightBehaviors[i];
			channel->state = 0;
			return;
		}
	}
	CSCR_ERROR(va("Light behavior '%s' unknown.", Scr_GetString(SCRIPTINSTANCE_CLIENT, 1)));
}

// name made up: argument `index` as a parameter of a behaviour; false, and an error, for one of another type
static bool GetLogicParam(unsigned int index, _lightLogicParam_t *param, const char *error)
{
	switch (Scr_GetType(SCRIPTINSTANCE_CLIENT, index))
	{
	case VAR_UNDEFINED:
		param->f = -FLT_MAX;
		return true;
	case VAR_STRING:
		param->s = Scr_GetConstString(SCRIPTINSTANCE_CLIENT, index);
		return true;
	case VAR_FLOAT:
		param->f = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, index);
		return true;
	case VAR_INTEGER:
		param->i = Scr_GetInt(SCRIPTINSTANCE_CLIENT, index);
		return true;
	}
	CSCR_ERROR(error);
	return false;
}

// 0049DC00  cgame/cg_scr_main.cpp:14822 (140145490)
void CScr_SetMixerLightParam(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	_lightParams_t *channel = &mixer->lightChannel[CG_GetMixerLightSide(0)];
	const int param = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	if (param < 0 || param > 16)
	{
		CSCR_ERROR(va("Please ensure light logic param number specified is in range 0 - %i\n", 16));
		return;
	}
	GetLogicParam(2, &channel->params.param[param], "Light logic parameter specified is of an invalid type.");
}

// 0049DE10  cgame/cg_scr_main.cpp:14863 (1401456F0): it takes one parameter more than there are, and 4 is the state
void CScr_SetMixerParam(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	const int param = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (param < 0 || param > 4)
	{
		CSCR_ERROR(va("Please ensure light logic param number specified is in range 0 - %i\n", 4));
		return;
	}
	GetLogicParam(1, mixer->p + param, "Mixer logic parameter specified is of an invalid type.");
}

// 0049D190  cgame/cg_scr_main.cpp:14521 (1401447C0)
void CScr_ActivateMixer(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer || mixer->bActive)
		return;
	mixer->bActive = true;
	mixer->startCrossfadeTime = cgArray->time;
}
// 0049D980  cgame/cg_scr_main.cpp:14772 (140145210)
void CScr_SetMixerExploderId(scr_entref_t entref)
{
	if (_mixerLight_t *mixer = CScr_GetMixerLight(entref))
		mixer->exploderID = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
}
static float CScr_GetNotNegative(unsigned int index)  // name made up; what isn't a number becomes 0
{
	const float value = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, index);
	return value > 0.0f ? value : 0.0f;
}
// 0049E000  cgame/cg_scr_main.cpp:14915 (1401458F0)
void CScr_SetMixerL2RRampSpeed(scr_entref_t entref)
{
	if (_mixerLight_t *mixer = CScr_GetMixerLight(entref))
		mixer->ltrRampTime = CScr_GetNotNegative(0);
}
// 0049E140  cgame/cg_scr_main.cpp:14941 (140145A00)
void CScr_SetMixerR2LRampSpeed(scr_entref_t entref)
{
	if (_mixerLight_t *mixer = CScr_GetMixerLight(entref))
		mixer->rtlRampTime = CScr_GetNotNegative(0);
}
// 0049E280  cgame/cg_scr_main.cpp:14955 (140145B10)
void CScr_SetMixerLightRotateTime(scr_entref_t entref)
{
	if (_mixerLight_t *mixer = CScr_GetMixerLight(entref))
		mixer->rotateTime = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
}
// 0049E3A0  cgame/cg_scr_main.cpp:14982 (140145C20)
void CScr_SetMixerLightIntensity(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	const int side = CG_GetMixerLightSide(0);
	mixer->lightChannel[side].intensity = CScr_GetNotNegative(1);
}
// 0049E500  cgame/cg_scr_main.cpp:14998 (140145D40)
void CScr_SetMixerLightColor(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	const int side = CG_GetMixerLightSide(0);
	vec3_t color;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, color);
	for (int i = 0; i < 3; ++i)
		mixer->lightChannel[side].color.v[i] = color.v[i];
}
// 0049E690  cgame/cg_scr_main.cpp:15022 (140145E90)
void CScr_SetMixerLightExponent(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	const int side = CG_GetMixerLightSide(0);
	int exponent = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	exponent = exponent > 100 ? 100 : exponent;
	exponent = exponent < 0 ? 0 : exponent;
	mixer->lightChannel[side].color.v[3] = static_cast<float>(exponent);
}
// 0049E7E0  cgame/cg_scr_main.cpp:15042 (140145FE0)
void CScr_SetMixerLightRadius(scr_entref_t entref)
{
	_mixerLight_t *mixer = CScr_GetMixerLight(entref);
	if (!mixer)
		return;
	const int side = CG_GetMixerLightSide(0);
	mixer->lightChannel[side].radius = CScr_GetNotNegative(1);
}
#endif
