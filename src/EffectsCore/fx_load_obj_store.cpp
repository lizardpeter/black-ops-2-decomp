// EffectsCore/fx_load_obj.cpp, Store build: the .efx parser's handler for each keyword. The keyword tables name them:
// 1408EABD0 for an element, 1408EB150 for the effect, rows of {keyword, handler}. The Store keeps the tables and the
// handlers, but nothing in it refers to the tables any more: effects come from fastfiles only. Each comment gives the
// server's address and the Store MP's.
#define T6_SOURCE "EffectsCore/fx_load_obj.cpp"
#ifdef T6_STORE
#include "EffectsCore/fx_load_obj.h"

#include "gfx_d3d/r_store_local.h"
#include "universal/com_memory.h"
#include "universal/q_parse_store.h"
#include "universal/q_shared.h"

// gfx_d3d/r_light.cpp
GfxLightDef *R_RegisterLightDef(const char *name);
// xanim/xmodel.cpp
XModel *XModelPrecache(const char *name, void *(*Alloc)(int), void *(*AllocColl)(int));
// gfx_d3d/r_model.cpp
void *Hunk_AllocXModelPrecache(int size);
// gfx_d3d/r_material.cpp
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);
// universal/com_memory.cpp: the server's also takes a name and a type for its memory report
void *Hunk_AllocAlign(int size, int alignment);

extern int curPriority;

const FxFlagDef s_allFlagDefs[] = {
	{"looping", FX_FLAGS_EDITOR, 0x1, 0x1},
	{"useRandColor", FX_FLAGS_EDITOR, 0x2, 0x2},
	{"useRandAlpha", FX_FLAGS_EDITOR, 0x4, 0x4},
	{"useRandSize0", FX_FLAGS_EDITOR, 0x8, 0x8},
	{"useRandSize1", FX_FLAGS_EDITOR, 0x10, 0x10},
	{"useRandScale", FX_FLAGS_EDITOR, 0x20, 0x20},
	{"useRandRotDelta", FX_FLAGS_EDITOR, 0x40, 0x40},
	{"modColorByAlpha", FX_FLAGS_EDITOR, 0x80, 0x80},
	{"useRandVel0", FX_FLAGS_EDITOR, 0x100, 0x100},
	{"useRandVel1", FX_FLAGS_EDITOR, 0x200, 0x200},
	{"useBackCompatVel", FX_FLAGS_EDITOR, 0x400, 0x400},
	{"absVel0", FX_FLAGS_EDITOR, 0x800, 0x800},
	{"absVel1", FX_FLAGS_EDITOR, 0x1000, 0x1000},
	{"playOnTouch", FX_FLAGS_EDITOR, 0x2000, 0x2000},
	{"playOnDeath", FX_FLAGS_EDITOR, 0x4000, 0x4000},
	{"playOnRun", FX_FLAGS_EDITOR, 0x8000, 0x8000},
	{"playAttached", FX_FLAGS_EDITOR, 0x40000, 0x40000},
	{"boundingSphere", FX_FLAGS_EDITOR, 0x10000, 0x10000},
	{"useItemClip", FX_FLAGS_ELEM, 0x4000, 0x4000},
	{"isMatureContent", FX_FLAGS_ELEM, 0x80000000, 0x80000000},
	{"useThermal", FX_FLAGS_ELEM, 0x20000, 0x20000},
	{"disabled", FX_FLAGS_EDITOR, 0x80000000, 0x80000000},
	{"spawnRelative", FX_FLAGS_ELEM, 0x2, 0x2},
	{"spawnFrustumCull", FX_FLAGS_ELEM, 0x4, 0x4},
	{"runnerUsesRandRot", FX_FLAGS_ELEM, 0x8, 0x8},
	{"spawnOffsetNone", FX_FLAGS_ELEM, 0x30, 0x0},
	{"spawnOffsetSphere", FX_FLAGS_ELEM, 0x30, 0x10},
	{"spawnOffsetCylinder", FX_FLAGS_ELEM, 0x30, 0x20},
	{"runRelToWorld", FX_FLAGS_ELEM, 0x1c0, 0x0},
	{"runRelToSpawn", FX_FLAGS_ELEM, 0x1c0, 0x40},
	{"runRelToEffect", FX_FLAGS_ELEM, 0x1c0, 0x80},
	{"runRelToOffset", FX_FLAGS_ELEM, 0x1c0, 0xc0},
	{"runRelToOffsetEffectNow", FX_FLAGS_ELEM, 0x1c0, 0x100},
	{"useCollision", FX_FLAGS_ELEM, 0x200, 0x200},
	{"dieOnTouch", FX_FLAGS_ELEM, 0x400, 0x400},
	{"drawPastFog", FX_FLAGS_ELEM, 0x800, 0x800},
	{"drawWithViewModel", FX_FLAGS_ELEM, 0x1000, 0x1000},
	{"blocksSight", FX_FLAGS_ELEM, 0x2000, 0x2000},
	{"modelUsesPhysics", FX_FLAGS_ELEM, 0x8000000, 0x8000000},
	{"nonUniformScale", FX_FLAGS_ELEM, 0x10000000, 0x10000000},
	{"startFixed", FX_FLAGS_ATLAS, 0x3, 0x0},
	{"startFixedRange", FX_FLAGS_ATLAS, 0x3, 0x3},
	{"startRandom", FX_FLAGS_ATLAS, 0x3, 0x1},
	{"startIndexed", FX_FLAGS_ATLAS, 0x3, 0x2},
	{"playOverLife", FX_FLAGS_ATLAS, 0x4, 0x4},
	{"loopOnlyNTimes", FX_FLAGS_ATLAS, 0x8, 0x8},
	{"flamechunk", FX_FLAGS_ELEM, 0x20000000, 0x20000000},
	{"hasReflection", FX_FLAGS_ELEM, 0x40000000, 0x40000000},
	{"useRotationAxis", FX_FLAGS_ELEM, 0x800000, 0x800000},
	{"useGaussianCloud", FX_FLAGS_ELEM, 0x400000, 0x400000},
	{"useBillboardPivot", FX_FLAGS_ELEM, 0x200000, 0x200000},
	{"useWorldUp", FX_FLAGS_ELEM, 0x80000, 0x80000},
	{"alignViewpoint", FX_FLAGS_ELEM, 0x100000, 0x100000},
	{"efUseBoundingBox", FX_FLAGS_EFFECT, 0x4, 0x4},
	{"efLocalBoundingBox", FX_FLAGS_EFFECT, 0x8, 0x8},
	{"efSpawnCullBoundingBox", FX_FLAGS_EFFECT, 0x200, 0x200},
	{"efPortalledBoundingBox", FX_FLAGS_EFFECT, 0x400, 0x400},
	{"efIgnoreTeleporting", FX_FLAGS_EFFECT, 0x800, 0x800},
	{"useOcclusionQuery", FX_FLAGS_ELEM, 0x8000, 0x8000},
	{"disableAlphaCulling", FX_FLAGS_ELEM, 0x40000, 0x40000},
	{nullptr, 0, 0, 0},
};

// 00587ED0  EffectsCore/fx_load_obj.cpp:179 (14023EC60): flags' keywords up to a semicolon, which is
// left to be read again. A keyword that isn't in the table, or not of a kind the field takes, is passed over; so is the
// empty token the text's end gives, for ever (an original bug, as in the server).
bool FX_ParseFlagsField(const char **parse, FxFlagOutputSet *flagOutputSet)
{
	for (;;)
	{
		const char *token = Com_Parse(parse);
		if (token[0] == ';')
		{
			Com_UngetToken();
			return true;
		}
		for (const FxFlagDef *flagDef = s_allFlagDefs; flagDef->name; ++flagDef)
		{
			int *flags = flagOutputSet->flags[flagDef->flagType];
			if (!flags || strcmp(token, flagDef->name))
				continue;
			*flags &= ~flagDef->mask;
			*flags |= flagDef->value;
			break;
		}
	}
}

// name made up (14023EDF0): three numbers, in the server a part of each caller
bool FX_ParseVector(const char **parse, vec3_t *v)
{
	for (int i = 0; i < 3; ++i)
		v->v[i] = Com_ParseFloat(parse);
	return true;
}

// 00588010  EffectsCore/fx_load_obj.cpp:360 (14023EE60)
bool FX_RegisterAsset_LightDef(const char *name, FxElemVisuals *visuals)
{
	visuals->lightDef = R_RegisterLightDef(name);
	return visuals->lightDef != nullptr;
}

// 00588030  EffectsCore/fx_load_obj.cpp:375 (14023EE80)
bool FX_RegisterAsset_Material(const char *name, FxElemVisuals *visuals)
{
	if (!strcmp(name, "$default"))
		name = "$default3d";
	visuals->material = name[0] ? Material_RegisterHandle(name, 6, true, -1) : rgp.defaultMaterial;
	return visuals->material != nullptr;
}

// 0058A100  EffectsCore/fx_load_obj.cpp:382 (14023EEE0), with FX_RegisterMarkMaterials (00589FD0) in it: the material
// for models and the one for the world
bool FX_RegisterAsset_DecalMaterials(const char *name, FxElemMarkVisuals *visuals)
{
	const char *const prefixes[2] = {"mc", "wc"};
	if (!strcmp(name, "$default"))
		name = "$default3d";
	bool success = true;
	for (int i = 0; i < 2; ++i)
	{
		char materialNameWithPrefix[256];
		Com_sprintf(materialNameWithPrefix, sizeof(materialNameWithPrefix), "%s/%s", prefixes[i], name);
		FxElemVisuals material;
		if (!FX_RegisterAsset_Material(materialNameWithPrefix, &material))
			success = false;
		visuals->materials[i] = material.material;
	}
	return success;
}

// 00588090  EffectsCore/fx_load_obj.cpp:388 (14023EFF0)
bool FX_RegisterAsset_Model(const char *name, FxElemVisuals *visuals)
{
	visuals->model = XModelPrecache(name, Hunk_AllocXModelPrecache, Hunk_AllocXModelPrecache);
	return visuals->model != nullptr;
}

// 0058A650  EffectsCore/fx_load_obj.cpp:395 (14023F020)
bool FX_RegisterAsset_EffectDef(const char *name, FxElemVisuals *visuals)
{
	visuals->effectDef = FX_Register(name);
	return visuals->effectDef != nullptr;
}

// universal/com_memory.cpp, inline: ReplaceString
static inline void ReplaceString(const char **str, const char *in)
{
	const char *copy = CopyString(in);
	if (*str)
		FreeString(*str);
	*str = copy;
}

// 005880B0  EffectsCore/fx_load_obj.cpp:402 (14023F040)
bool FX_RegisterAsset_SoundAliasName(const char *name, FxElemVisuals *visuals)
{
	ReplaceString(&visuals->soundName, name);
	return true;
}

// EffectsCore/fx_curve.cpp, inline: a key at time 0 is put in front where the first one is later
static inline const FxCurve *FxCurve_AllocAndCreateWithKeys(const float *keys, int dimensionCount, int keyCount)
{
	const int stride = dimensionCount + 1;
	const int addKey = keys[0] != 0.0f;
	FxCurve *curve = static_cast<FxCurve *>(Hunk_AllocAlign((keyCount + addKey) * stride * 4 + 8, 4));
	curve->dimensionCount = dimensionCount;
	if (addKey)
	{
		curve->keys[0] = 0.0f;
		for (int i = 1; i < stride; ++i)
			curve->keys[i] = keys[i];
	}
	memcpy(&curve->keys[addKey * stride], keys, keyCount * stride * sizeof(float));
	curve->keyCount = keyCount;
	return curve;
}

// 00588190  EffectsCore/fx_load_obj.cpp:499 (14023F0B0): keys of a time and dimCount values, in braces
bool FX_ParseCurve(const char **parse, int dimCount, float minValue, float maxValue, const FxCurve **shape)
{
	float keys[512];
	const int stride = dimCount + 1;
	if (!Com_MatchToken(parse, "{"))
		return false;
	int count = 0;
	for (const char *token = Com_Parse(parse); token[0] != '}'; token = Com_Parse(parse))
	{
		if (count == 512)
		{
			Com_ScriptError("%i-dimensional values cannot have more than %i keys.\n", dimCount, 512 / stride);
			return false;
		}
		const float value = static_cast<float>(atof(token));
		keys[count] = value;
		if (count % stride)
		{
			float clamped = value - maxValue >= 0.0f ? maxValue : value;
			if (minValue - value >= 0.0f)
				clamped = minValue;
			keys[count] = clamped;
		}
		++count;
	}
	const int keyCount = count / stride;
	if (count % stride)
	{
		Com_ScriptError("Curve has a partial key.\n");
		return false;
	}
	if (keyCount < 2)
	{
		Com_ScriptError("Curves must always have at least 2 keys.\n");
		return false;
	}
	if (keys[0] != 0.0f || keys[(keyCount - 1) * stride] != 1.0f)
	{
		Com_ScriptError("Curves must always start at time 0 and end at time 1.\n");
		return false;
	}
	for (int i = 1; i < keyCount; ++i)
	{
		const float time = keys[i * stride], previous = keys[(i - 1) * stride];
		if (time > previous)
			continue;
		Com_ScriptError("Curves times must be monotonically increasing (key %i is at %g <= %g).\n", i, time, previous);
		return false;
	}
	*shape = FxCurve_AllocAndCreateWithKeys(keys, dimCount, keyCount);
	return true;
}

// 00588410  EffectsCore/fx_load_obj.cpp:560 (14023F3D0): a scale, and the two curves a particle's own lies between
bool FX_ParseGraphRange(const char **parse, int dimCount, float minValue, float maxValue, float *scale,
                        const FxCurve *shape[2])
{
	*scale = Com_ParseFloat(parse);
	return Com_MatchToken(parse, "{") && FX_ParseCurve(parse, dimCount, minValue, maxValue, &shape[0]) &&
	       FX_ParseCurve(parse, dimCount, minValue, maxValue, &shape[1]) && Com_MatchToken(parse, "}");
}

static inline void ParseRange(const char **parse, FxFloatRange &range)
{
	range.base = Com_ParseFloat(parse);
	range.amplitude = Com_ParseFloat(parse);
}
static inline void ParseRange(const char **parse, FxIntRange &range)
{
	range.base = Com_ParseInt(parse);
	range.amplitude = Com_ParseInt(parse);
}

// 00589C00, 00589D70  EffectsCore/fx_load_obj.cpp:410 (140240F20 for 32 FxElemVisuals; 140241100 for 16
// FxElemMarkVisuals, where elemType and registerAsset are always the decal's): the names of an element's visuals, in
// braces, or nothing where a semicolon follows, which is left to be read again
template <typename VisualsType, int VISUALS_LIMIT>
bool FX_ParseAssetArray(const char **parse, unsigned char elemType, FxEditorElemDef *edElemDef,
                        VisualsType (&visuals)[VISUALS_LIMIT], bool (*registerAsset)(const char *, VisualsType *))
{
	if (edElemDef->elemType != FX_ELEM_TYPE_COUNT)
	{
		Com_ScriptError("More than one type of visuals present in effect element\n");
		return false;
	}
	edElemDef->elemType = elemType;
	edElemDef->visualCount = 0;
	const char *token = Com_Parse(parse);
	const bool none = !strcmp(token, ";");
	Com_UngetToken();
	if (none)
		return true;
	if (!Com_MatchToken(parse, "{"))
		return false;
	for (token = Com_Parse(parse); token[0] != '}'; token = Com_Parse(parse))
	{
		if (edElemDef->visualCount == VISUALS_LIMIT)
		{
			Com_ScriptError("More than %i visuals in array\n", VISUALS_LIMIT);
			return false;
		}
		char name[260];
		I_strncpyz(name, token, sizeof(name));
		if (!registerAsset(name, &visuals[edElemDef->visualCount]))
			return false;
		++edElemDef->visualCount;
	}
	return true;
}

// 005884B0  EffectsCore/fx_load_obj.cpp:600 (14023F4E0)
bool FX_ParseName(const char **parse, FxEditorElemDef *edElemDef)
{
	I_strncpyz(edElemDef->name, Com_Parse(parse), sizeof(edElemDef->name));
	return true;
}

// 005884E0  EffectsCore/fx_load_obj.cpp:610 (14023F540): the keywords editorFlags and flags
bool FX_ParseNonAtlasFlags(const char **parse, FxEditorElemDef *edElemDef)
{
	FxFlagOutputSet flagOutputSet = {{&edElemDef->editorFlags, &edElemDef->flags, nullptr, nullptr}};
	return FX_ParseFlagsField(parse, &flagOutputSet);
}

// 00588520  EffectsCore/fx_load_obj.cpp:623 (14023F580)
bool FX_ParseSpawnRange(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnRange);
	return true;
}

// 00588550  EffectsCore/fx_load_obj.cpp:629 (14023F5E0)
bool FX_ParseFadeInRange(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->fadeInRange);
	return true;
}

// 00588580  EffectsCore/fx_load_obj.cpp:635 (14023F640)
bool FX_ParseFadeOutRange(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->fadeOutRange);
	return true;
}

// 005885B0  EffectsCore/fx_load_obj.cpp:641 (14023F6A0)
bool FX_ParseSpawnFrustumCullRadius(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->spawnFrustumCullRadius = Com_ParseFloat(parse);
	return true;
}

// 005885D0  EffectsCore/fx_load_obj.cpp:647 (14023F6D0)
bool FX_ParseSpawnDefLooping(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->spawnLooping.intervalMsec = Com_ParseInt(parse);
	edElemDef->spawnLooping.count = Com_ParseInt(parse);
	return true;
}

// 00588600  EffectsCore/fx_load_obj.cpp:658 (14023F720)
bool FX_ParseSpawnDefOneShot(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnOneShot.count);
	return true;
}

// 00588630  EffectsCore/fx_load_obj.cpp:665 (14023F770)
bool FX_ParseSpawnDelayMsec(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnDelayMsec);
	return true;
}

// 00588660  EffectsCore/fx_load_obj.cpp:671 (14023F7C0)
bool FX_ParseLifeSpanMsec(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->lifeSpanMsec);
	return true;
}

// 00588690  EffectsCore/fx_load_obj.cpp:677 (14023F810)
bool FX_ParseSpawnOrgX(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnOrigin[0]);
	return true;
}

// 005886C0  EffectsCore/fx_load_obj.cpp:683 (14023F870)
bool FX_ParseSpawnOrgY(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnOrigin[1]);
	return true;
}

// 005886F0  EffectsCore/fx_load_obj.cpp:689 (14023F8D0)
bool FX_ParseSpawnOrgZ(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnOrigin[2]);
	return true;
}

// 00588720  EffectsCore/fx_load_obj.cpp:695 (14023F930)
bool FX_ParseSpawnOffsetRadius(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnOffsetRadius);
	return true;
}

// 00588750  EffectsCore/fx_load_obj.cpp:701 (14023F990)
bool FX_ParseSpawnOffsetHeight(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnOffsetHeight);
	return true;
}

// 00588780  EffectsCore/fx_load_obj.cpp:707 (14023F9F0)
bool FX_ParseSpawnAnglePitch(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnAngles[0]);
	return true;
}

// 005887B0  EffectsCore/fx_load_obj.cpp:713 (14023FA50)
bool FX_ParseSpawnAngleYaw(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnAngles[1]);
	return true;
}

// 005887E0  EffectsCore/fx_load_obj.cpp:719 (14023FAB0)
bool FX_ParseSpawnAngleRoll(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->spawnAngles[2]);
	return true;
}

// 00588810  EffectsCore/fx_load_obj.cpp:725 (14023FB10)
bool FX_ParseAngleVelPitch(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->angularVelocity[0]);
	return true;
}

// 00588840  EffectsCore/fx_load_obj.cpp:731 (14023FB70)
bool FX_ParseAngleVelYaw(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->angularVelocity[1]);
	return true;
}

// 00588870  EffectsCore/fx_load_obj.cpp:737 (14023FBD0)
bool FX_ParseAngleVelRoll(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->angularVelocity[2]);
	return true;
}

// 005888A0  EffectsCore/fx_load_obj.cpp:743 (14023FC30)
bool FX_ParseInitialRot(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->initialRotation);
	return true;
}

// 005888D0  EffectsCore/fx_load_obj.cpp:749 (14023FC90)
bool FX_ParseGravity(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->gravity);
	return true;
}

// 00588900  EffectsCore/fx_load_obj.cpp:755 (14023FCF0)
bool FX_ParseElasticity(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->elasticity);
	return true;
}

// 00588930  EffectsCore/fx_load_obj.cpp:760 (14023FD50)
bool FX_ParseWindinfluence(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->windInfluence = Com_ParseFloat(parse);
	return true;
}

// 00588950  EffectsCore/fx_load_obj.cpp:766 (14023FD80)
bool FX_ParseAtlasBehavior(const char **parse, FxEditorElemDef *edElemDef)
{
	// an original bug: this leaves flags[FX_FLAGS_EFFECT] unset: an effect's flag named here is written through it
	FxFlagOutputSet flagOutputSet;
	flagOutputSet.flags[FX_FLAGS_EDITOR] = nullptr;
	flagOutputSet.flags[FX_FLAGS_ELEM] = nullptr;
	flagOutputSet.flags[FX_FLAGS_ATLAS] = &edElemDef->atlas.behavior;
	return FX_ParseFlagsField(parse, &flagOutputSet);
}

// 00588980  EffectsCore/fx_load_obj.cpp:779 (14023FDB0)
bool FX_ParseAtlasIndex(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->atlas.index = Com_ParseInt(parse);
	return true;
}

// 005889A0  EffectsCore/fx_load_obj.cpp:785 (14023FDE0)
bool FX_ParseAtlasIndexRange(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->atlas.indexRange = Com_ParseInt(parse);
	return true;
}

// 005889C0  EffectsCore/fx_load_obj.cpp:791 (14023FE10)
bool FX_ParseAtlasFps(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->atlas.fps = Com_ParseInt(parse);
	return true;
}

// 005889E0  EffectsCore/fx_load_obj.cpp:797 (14023FE40)
bool FX_ParseAtlasLoopCount(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->atlas.loopCount = Com_ParseInt(parse);
	return true;
}

// 00588A00  EffectsCore/fx_load_obj.cpp:803 (14023FE70)
bool FX_ParseAtlasColIndexBits(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->atlas.colIndexBits = Com_ParseInt(parse);
	return true;
}

// 00588A20  EffectsCore/fx_load_obj.cpp:809 (14023FEA0)
bool FX_ParseAtlasRowIndexBits(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->atlas.rowIndexBits = Com_ParseInt(parse);
	return true;
}

// 00588A40  EffectsCore/fx_load_obj.cpp:815 (14023FED0)
bool FX_ParseAtlasEntryCount(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->atlas.entryCount = Com_ParseInt(parse);
	return true;
}

// 00588A60  EffectsCore/fx_load_obj.cpp:821 (14023FF00)
bool FX_ParseVelGraph0X(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, -0.5f, 0.5f, &edElemDef->velScale[0].v[0], edElemDef->velShape[0][0]);
}

// 00588AB0  EffectsCore/fx_load_obj.cpp:827 (14023FF40)
bool FX_ParseVelGraph0Y(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, -0.5f, 0.5f, &edElemDef->velScale[0].v[1], edElemDef->velShape[0][1]);
}

// 00588B00  EffectsCore/fx_load_obj.cpp:833 (14023FF80)
bool FX_ParseVelGraph0Z(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, -0.5f, 0.5f, &edElemDef->velScale[0].v[2], edElemDef->velShape[0][2]);
}

// 00588B50  EffectsCore/fx_load_obj.cpp:839 (14023FFC0)
bool FX_ParseVelGraph1X(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, -0.5f, 0.5f, &edElemDef->velScale[1].v[0], edElemDef->velShape[1][0]);
}

// 00588BA0  EffectsCore/fx_load_obj.cpp:845 (140240000)
bool FX_ParseVelGraph1Y(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, -0.5f, 0.5f, &edElemDef->velScale[1].v[1], edElemDef->velShape[1][1]);
}

// 00588BF0  EffectsCore/fx_load_obj.cpp:851 (140240040)
bool FX_ParseVelGraph1Z(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, -0.5f, 0.5f, &edElemDef->velScale[1].v[2], edElemDef->velShape[1][2]);
}

// 00588C40  EffectsCore/fx_load_obj.cpp:857 (140240080)
bool FX_ParseRotGraph(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, -0.5f, 0.5f, &edElemDef->rotationScale, edElemDef->rotationShape);
}

// 00588C90  EffectsCore/fx_load_obj.cpp:863 (1402400C0)
bool FX_ParseSizeGraph0(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, 0.0f, 1.0f, &edElemDef->sizeScale[0], edElemDef->sizeShape[0]);
}

// 00588CD0  EffectsCore/fx_load_obj.cpp:869 (140240100)
bool FX_ParseSizeGraph1(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, 0.0f, 1.0f, &edElemDef->sizeScale[1], edElemDef->sizeShape[1]);
}

// 00588D10  EffectsCore/fx_load_obj.cpp:875 (140240140)
bool FX_ParseScaleGraph(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseGraphRange(parse, 1, 0.0f, 1.0f, &edElemDef->scaleScale, edElemDef->scaleShape);
}

// 00588D50  EffectsCore/fx_load_obj.cpp:881 (140240180)
bool FX_ParseColorGraph(const char **parse, FxEditorElemDef *edElemDef)
{
	float dummyScale;
	return FX_ParseGraphRange(parse, 3, 0.0f, 1.0f, &dummyScale, edElemDef->color);
}

// 00588D90  EffectsCore/fx_load_obj.cpp:889 (1402401C0)
bool FX_ParseAlphaGraph(const char **parse, FxEditorElemDef *edElemDef)
{
	float dummyScale;
	return FX_ParseGraphRange(parse, 1, 0.0f, 1.0f, &dummyScale, edElemDef->alpha);
}

// 00588DD0  EffectsCore/fx_load_obj.cpp:897 (140240200)
bool FX_ParseCollOffset(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseVector(parse, &edElemDef->collOffset);
}

// 00588E10  EffectsCore/fx_load_obj.cpp:903 (140240210)
bool FX_ParseLightingFrac(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->lightingFrac = Com_ParseFloat(parse);
	return true;
}

// 00588E30  EffectsCore/fx_load_obj.cpp:909 (140240240)
bool FX_ParseCollRadius(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->collRadius = Com_ParseFloat(parse);
	return true;
}

// 0058A690  EffectsCore/fx_load_obj.cpp:915 (140240270)
bool FX_ParseFxOnImpact(const char **parse, FxEditorElemDef *edElemDef)
{
	const char *name = Com_Parse(parse);
	edElemDef->effectOnImpact = name[0] ? FX_Register(name) : nullptr;
	return true;
}

// 0058A6F0  EffectsCore/fx_load_obj.cpp:921 (1402402B0)
bool FX_ParseFxOnDeath(const char **parse, FxEditorElemDef *edElemDef)
{
	const char *name = Com_Parse(parse);
	edElemDef->effectOnDeath = name[0] ? FX_Register(name) : nullptr;
	return true;
}

// 00588E50  EffectsCore/fx_load_obj.cpp:927 (1402402F0)
bool FX_ParseSortOrder(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->sortOrder = Com_ParseInt(parse);
	return true;
}

// 00588E70  EffectsCore/fx_load_obj.cpp:932 (140240320)
bool FX_ParsePriority(const char **parse, FxEditorElemDef *)
{
	curPriority = Com_ParseInt(parse);
	return true;
}

// 00588E90  EffectsCore/fx_load_obj.cpp:952 (140240340)
bool FX_ParseAlphaFadeTimeMsec(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->alphaFadeTimeMsec = Com_ParseInt(parse);
	return true;
}

// 00588EB0  EffectsCore/fx_load_obj.cpp:958 (140240370)
bool FX_ParseMaxWindMagnitude(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->maxWindMagnitude = Com_ParseInt(parse);
	return true;
}

// 00588ED0  EffectsCore/fx_load_obj.cpp:964 (1402403A0)
bool FX_ParseMaxWindLife(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->lifespanAtMaxWind = Com_ParseInt(parse);
	return true;
}

// 00588EF0  EffectsCore/fx_load_obj.cpp:970 (1402403D0)
bool FX_ParseMaxWindInterval(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->spawnIntervalAtMaxWind = Com_ParseInt(parse);
	return true;
}

// 0058A750  EffectsCore/fx_load_obj.cpp:975 (140240400)
bool FX_ParseEmission(const char **parse, FxEditorElemDef *edElemDef)
{
	const char *name = Com_Parse(parse);
	edElemDef->emission = name[0] ? FX_Register(name) : nullptr;
	return true;
}

// 00588F10  EffectsCore/fx_load_obj.cpp:981 (140240440)
bool FX_ParseEmitDist(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->emitDist);
	return true;
}

// 00588F40  EffectsCore/fx_load_obj.cpp:987 (1402404A0)
bool FX_ParseEmitDistVariance(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->emitDistVariance);
	return true;
}

// 0058A7B0  EffectsCore/fx_load_obj.cpp:993 (140240500)
bool FX_ParseAttachment(const char **parse, FxEditorElemDef *edElemDef)
{
	const char *name = Com_Parse(parse);
	edElemDef->attachment = name[0] ? FX_Register(name) : nullptr;
	return true;
}

// 00588F70  EffectsCore/fx_load_obj.cpp:999 (140240540): read, not kept
bool FX_ParseTrailRepeatTime(const char **parse, FxEditorElemDef *)
{
	Com_ParseFloat(parse);
	return true;
}

// 00588F90  EffectsCore/fx_load_obj.cpp:1006 (140240560)
bool FX_ParseTrailSplitDist(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->trailSplitDist = Com_ParseInt(parse);
	return true;
}

// 00588FB0  EffectsCore/fx_load_obj.cpp:1012 (140240590)
bool FX_ParseTrailScrollTime(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->trailScrollTime = Com_ParseFloat(parse);
	return true;
}

// 00588FD0  EffectsCore/fx_load_obj.cpp:1018 (1402405C0)
bool FX_ParseTrailRepeatDist(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->trailRepeatDist = Com_ParseInt(parse);
	return true;
}

// 0058A110  EffectsCore/fx_load_obj.cpp:1024 (1402405F0)
bool FX_ParseBillboardSprite(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_SPRITE_BILLBOARD, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_Material);
}

// 0058A140  EffectsCore/fx_load_obj.cpp:1030 (140240620)
bool FX_ParseOrientedSprite(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_SPRITE_ORIENTED, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_Material);
}

// 0058A170  EffectsCore/fx_load_obj.cpp:1036 (140240650)
bool FX_ParseRotatedSprite(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_SPRITE_ROTATED, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_Material);
}

// 0058A1A0  EffectsCore/fx_load_obj.cpp:1042 (140240680)
bool FX_ParseCloud(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_CLOUD, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_Material);
}

// 0058A1D0  EffectsCore/fx_load_obj.cpp:1048 (1402406B0)
bool FX_ParseTail(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_TAIL, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_Material);
}

// 0058A200  EffectsCore/fx_load_obj.cpp:1054 (1402406E0)
bool FX_ParseLine(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_LINE, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_Material);
}

// 0058A230  EffectsCore/fx_load_obj.cpp:1059 (140240710)
bool FX_ParseTrail(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_TRAIL, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_Material);
}

// 00588FF0  EffectsCore/fx_load_obj.cpp:1065 (140240740): the trail's outline, positions and texture
// coordinates of its corners, then the corners each line joins
bool FX_ParseTrailDef(const char **parse, FxEditorElemDef *edElemDef)
{
	FxEditorTrailDef *trailDef = &edElemDef->trailDef;
	if (!Com_MatchToken(parse, "{"))
		return false;
	trailDef->vertCount = 0;
	while (Com_Parse(parse)[0] != '}')
	{
		Com_UngetToken();
		if (trailDef->vertCount == 64)
		{
			Com_ScriptError("ran out of trail verts in edElemDef->trailDef\n");
			return false;
		}
		FxTrailVertex *vert = &trailDef->verts[trailDef->vertCount];
		vert->pos.v[0] = Com_ParseFloat(parse);
		vert->pos.v[1] = Com_ParseFloat(parse);
		vert->texCoord = Com_ParseFloat(parse);
		++trailDef->vertCount;
	}
	if (!Com_MatchToken(parse, "{"))
		return false;
	trailDef->indCount = 0;
	while (Com_Parse(parse)[0] != '}')
	{
		Com_UngetToken();
		trailDef->inds[trailDef->indCount] = static_cast<unsigned short>(Com_ParseInt(parse));
		// the 128th fits, and is refused all the same
		if (++trailDef->indCount == 128)
		{
			Com_ScriptError("ran out of trail inds in edElemDef->trailDef\n");
			return false;
		}
	}
	return true;
}

// 0058A260  EffectsCore/fx_load_obj.cpp:1131 (1402409C0)
bool FX_ParseDecal(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_DECAL, edElemDef, edElemDef->markVisuals,
	                          FX_RegisterAsset_DecalMaterials);
}

// 0058A290  EffectsCore/fx_load_obj.cpp:1137 (1402409E0)
bool FX_ParseModel(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_MODEL, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_Model);
}

// 00589140  EffectsCore/fx_load_obj.cpp:1143 (140240A10)
bool FX_ParseLight(const char **, FxEditorElemDef *edElemDef)
{
	if (edElemDef->elemType != FX_ELEM_TYPE_COUNT)
	{
		Com_ScriptError("More than one type of visuals present in effect element\n");
		return false;
	}
	edElemDef->elemType = FX_ELEM_TYPE_OMNI_LIGHT;
	return true;
}

// 0058A2C0  EffectsCore/fx_load_obj.cpp:1149 (140240A40)
bool FX_ParseSpotLight(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_SPOT_LIGHT, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_LightDef);
}

// 0058A810  EffectsCore/fx_load_obj.cpp:1155 (140240A70)
bool FX_ParseRunner(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_RUNNER, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_EffectDef);
}

// 0058A2F0  EffectsCore/fx_load_obj.cpp:1161 (140240AA0)
bool FX_ParseSound(const char **parse, FxEditorElemDef *edElemDef)
{
	return FX_ParseAssetArray(parse, FX_ELEM_TYPE_SOUND, edElemDef, edElemDef->visuals,
	                          FX_RegisterAsset_SoundAliasName);
}

// 005880D0  EffectsCore/fx_load_obj.cpp:469 (140240AD0), and FX_ParseElemSpawnSound
// (00589170), the keyword's handler, in one. An empty name is passed over, so the text's end is too, for ever (an
// original bug, as in the server).
bool FX_ParseElemSpawnSound(const char **parse, FxEditorElemDef *edElemDef)
{
	if (!Com_MatchToken(parse, "{"))
		return false;
	for (const char *token = Com_Parse(parse); token[0] != '}'; token = Com_Parse(parse))
	{
		if (edElemDef->spawnSound.spawnSound)
		{
			Com_ScriptError("Only 1 element spawn sound allowed\n");
			return false;
		}
		if (!token[0])
			continue;
		char name[260];
		I_strncpyz(name, token, sizeof(name));
		ReplaceString(&edElemDef->spawnSound.spawnSound, name);
	}
	return true;
}

// 00589190  EffectsCore/fx_load_obj.cpp:1172 (140240C60)
bool FX_ParseBillboardTopWidth(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->billboardTopWidth = Com_ParseFloat(parse);
	return true;
}

// 005891B0  EffectsCore/fx_load_obj.cpp:1178 (140240C90)
bool FX_ParseBillboardBottomWidth(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->billboardBottomWidth = Com_ParseFloat(parse);
	return true;
}

// 005891D0  EffectsCore/fx_load_obj.cpp:1183 (140240CC0)
bool FX_ParseRotationAxis(const char **parse, FxEditorElemDef *edElemDef)
{
	for (int i = 0; i < 4; ++i)
		edElemDef->rotationAxis.v[i] = Com_ParseFloat(parse);
	return true;
}

// 00589220  EffectsCore/fx_load_obj.cpp:1188 (140240D60)
bool FX_ParseCloudDensityRange(const char **parse, FxEditorElemDef *edElemDef)
{
	ParseRange(parse, edElemDef->cloudDensityRange);
	return true;
}

// 00589250  EffectsCore/fx_load_obj.cpp:1193 (140240DB0)
bool FX_ParseEffectBoundMin(const char **parse, FxEditorEffectDef *edEffectDef)
{
	return FX_ParseVector(parse, &edEffectDef->boundMin);
}

// 00589280  EffectsCore/fx_load_obj.cpp:1198 (140240DC0)
bool FX_ParseEffectBoundMax(const char **parse, FxEditorEffectDef *edEffectDef)
{
	return FX_ParseVector(parse, &edEffectDef->boundMax);
}

// 005892B0  EffectsCore/fx_load_obj.cpp:1203 (140240DD0): efBoundingBoxDim and efBoundingBoxCentre, read, not kept
bool FX_ParseEffectDummyVector(const char **parse, FxEditorEffectDef *)
{
	Com_ParseFloat(parse);
	Com_ParseFloat(parse);
	Com_ParseFloat(parse);
	return true;
}

// 005892F0  EffectsCore/fx_load_obj.cpp:1209 (140240E20)
bool FX_ParseEffectFlags(const char **parse, FxEditorEffectDef *edEffectDef)
{
	int flags = 0;
	FxFlagOutputSet flagOutputSet = {{nullptr, nullptr, nullptr, &flags}};
	const bool parsed = FX_ParseFlagsField(parse, &flagOutputSet);
	edEffectDef->flags = static_cast<unsigned short>(flags);
	return parsed;
}

// 00589330  EffectsCore/fx_load_obj.cpp:1225 (140240E60)
bool FX_ParseEffectPriority(const char **parse, FxEditorEffectDef *edEffectDef)
{
	curPriority = Com_ParseInt(parse);
	edEffectDef->edPriority = static_cast<unsigned char>(curPriority);
	return true;
}

// 00589350  EffectsCore/fx_load_obj.cpp:1249 (140240E90)
bool FX_ParseBillboardPivot(const char **parse, FxEditorElemDef *edElemDef)
{
	edElemDef->billboardPivot.v[0] = Com_ParseFloat(parse);
	edElemDef->billboardPivot.v[1] = Com_ParseFloat(parse);
	return true;
}

// 00589BB0  EffectsCore/fx_load_obj.cpp:1780 (140240EF0)
const FxEffectDef *FX_Register_FastFile(const char *name)
{
	return static_cast<const FxEffectDef *>(DB_FindXAssetHeader(33, name, true, -1));  // ASSET_TYPE_FX
}

// 0058A5F0  EffectsCore/fx_load_obj.cpp:1815 (140240F10)
const FxEffectDef *FX_Register(const char *name)
{
	return FX_Register_FastFile(name);
}

// The members at an offset given to the template: 00589EE0, 00589F00, 00589F20 (1402412F0, 140241320, 140241350), and
// the effect's 00589F40, 00589F60, 00589F80, 00589FA0 (140241380, 1402413B0, 1402413E0, 140241410)
template <int OFFSET>
bool FX_ParseGenericFloat(const char **parse, FxEditorElemDef *edElemDef)
{
	*reinterpret_cast<float *>(reinterpret_cast<char *>(edElemDef) + OFFSET) = Com_ParseFloat(parse);
	return true;
}
template <int OFFSET>
bool FX_ParseEffectGenericFloat(const char **parse, FxEditorEffectDef *edEffectDef)
{
	*reinterpret_cast<float *>(reinterpret_cast<char *>(edEffectDef) + OFFSET) = Com_ParseFloat(parse);
	return true;
}
template <int OFFSET>
bool FX_ParseEffectGenericInt(const char **parse, FxEditorEffectDef *edEffectDef)
{
	*reinterpret_cast<int *>(reinterpret_cast<char *>(edEffectDef) + OFFSET) = Com_ParseInt(parse);
	return true;
}
template <int OFFSET>
bool FX_ParseEffectGenericFloatRange(const char **parse, FxEditorEffectDef *edEffectDef)
{
	ParseRange(parse, *reinterpret_cast<FxFloatRange *>(reinterpret_cast<char *>(edEffectDef) + OFFSET));
	return true;
}
template bool FX_ParseGenericFloat<offsetof(FxEditorElemDef, spotLightFovInnerFraction)>(
    const char **, FxEditorElemDef *);
template bool FX_ParseGenericFloat<offsetof(FxEditorElemDef, spotLightStartRadius)>(const char **, FxEditorElemDef *);
template bool FX_ParseGenericFloat<offsetof(FxEditorElemDef, spotLightEndRadius)>(const char **, FxEditorElemDef *);
template bool FX_ParseEffectGenericFloat<offsetof(FxEditorEffectDef, occlusionQueryDepthBias)>(
    const char **, FxEditorEffectDef *);
template bool FX_ParseEffectGenericInt<offsetof(FxEditorEffectDef, occlusionQueryFadeIn)>(
    const char **, FxEditorEffectDef *);
template bool FX_ParseEffectGenericInt<offsetof(FxEditorEffectDef, occlusionQueryFadeOut)>(
    const char **, FxEditorEffectDef *);
template bool FX_ParseEffectGenericFloatRange<offsetof(FxEditorEffectDef, occlusionQueryScaleRange)>(
    const char **, FxEditorEffectDef *);
#endif
