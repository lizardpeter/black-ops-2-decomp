// EffectsCore/fx_load_obj.cpp, Store build: an effect as the .efx parser reads it, before FX_Convert makes the
// FxEffectDef of it. Types and offsets: the server's PDB, laid out for x64 (tools/pdb/layout64.py), which the parsers'
// stores agree with.
#pragma once
#ifdef T6_STORE
#include <cstddef>
#include <cstdint>

#include "universal/q_shared.h"

struct Material;
struct XModel;
struct GfxLightDef;
struct FxEffectDef;

struct FxFloatRange
{
	float base;
	float amplitude;
};
struct FxIntRange
{
	int base;
	int amplitude;
};
struct FxSpawnDefLooping
{
	int intervalMsec;
	int count;
};
struct FxSpawnDefOneShot
{
	FxIntRange count;
};

// EffectsCore/fx_curve.cpp: keyCount keys of a time and dimensionCount values each
struct FxCurve
{
	int dimensionCount;
	int keyCount;
	float keys[1];
};

union FxElemVisuals
{
	const void *anonymous;
	Material *material;
	XModel *model;
	const FxEffectDef *effectDef;
	const char *soundName;
	GfxLightDef *lightDef;
};
struct FxElemMarkVisuals
{
	Material *materials[2];
};
struct FxElemSpawnSound
{
	const char *spawnSound;
};

enum FxElemType : unsigned char
{
	FX_ELEM_TYPE_SPRITE_BILLBOARD,
	FX_ELEM_TYPE_SPRITE_ORIENTED,
	FX_ELEM_TYPE_SPRITE_ROTATED,
	FX_ELEM_TYPE_TAIL,
	FX_ELEM_TYPE_LINE,
	FX_ELEM_TYPE_TRAIL,
	FX_ELEM_TYPE_CLOUD,
	FX_ELEM_TYPE_MODEL,
	FX_ELEM_TYPE_OMNI_LIGHT,
	FX_ELEM_TYPE_SPOT_LIGHT,
	FX_ELEM_TYPE_SOUND,
	FX_ELEM_TYPE_DECAL,
	FX_ELEM_TYPE_RUNNER,
	FX_ELEM_TYPE_COUNT,  // FxEditorElemDef::elemType before a type is given
};

struct FxEditorElemAtlas
{
	int behavior;
	int index;
	int fps;
	int loopCount;
	int indexRange;
	int colIndexBits;
	int rowIndexBits;
	int entryCount;
};
struct FxTrailVertex
{
	vec2_t pos;
	vec2_t normal;
	float texCoord;
};
struct FxEditorTrailDef
{
	FxTrailVertex verts[64];
	int vertCount;
	unsigned short inds[128];
	int indCount;
};
static_assert(sizeof(FxEditorTrailDef) == 0x608, "FxEditorTrailDef");

struct FxEditorElemDef
{
	char name[256];
	int editorFlags;
	int flags;
	FxFloatRange spawnRange;
	FxFloatRange fadeInRange;
	FxFloatRange fadeOutRange;
	float spawnFrustumCullRadius;
	FxSpawnDefLooping spawnLooping;
	FxSpawnDefOneShot spawnOneShot;
	FxIntRange spawnDelayMsec;
	FxIntRange lifeSpanMsec;
	FxFloatRange spawnOrigin[3];
	FxFloatRange spawnOffsetRadius;
	FxFloatRange spawnOffsetHeight;
	FxFloatRange spawnAngles[3];
	FxFloatRange angularVelocity[3];
	FxFloatRange initialRotation;
	vec4_t rotationAxis;
	FxFloatRange gravity;
	FxFloatRange elasticity;
	FxEditorElemAtlas atlas;
	float timeScale;
	float windInfluence;
	vec3_t velScale[2];
	const FxCurve *velShape[2][3][2];
	float rotationScale;
	const FxCurve *rotationShape[2];
	float sizeScale[2];
	const FxCurve *sizeShape[2][2];
	float scaleScale;
	const FxCurve *scaleShape[2];
	const FxCurve *color[2];
	const FxCurve *alpha[2];
	float lightingFrac;
	vec3_t collOffset;
	float collRadius;
	const FxEffectDef *effectOnImpact;
	const FxEffectDef *effectOnDeath;
	int sortOrder;
	const FxEffectDef *emission;
	FxFloatRange emitDist;
	FxFloatRange emitDistVariance;
	const FxEffectDef *attachment;
	unsigned char elemType;
	int visualCount;
	union
	{
		FxElemVisuals visuals[32];
		FxElemMarkVisuals markVisuals[16];
	};
	int trailSplitDist;
	int trailRepeatDist;
	float trailScrollTime;
	FxEditorTrailDef trailDef;
	int alphaFadeTimeMsec;
	int maxWindMagnitude;
	int spawnIntervalAtMaxWind;
	int lifespanAtMaxWind;
	float billboardTopWidth;
	float billboardBottomWidth;
	FxElemSpawnSound spawnSound;
	FxIntRange cloudDensityRange;
	vec2_t billboardPivot;
	float spotLightFovInnerFraction;
	float spotLightStartRadius;
	float spotLightEndRadius;
};
static_assert(sizeof(FxEditorElemDef) == 0xA90 && offsetof(FxEditorElemDef, atlas) == 0x1C4 &&
                  offsetof(FxEditorElemDef, velShape) == 0x208 && offsetof(FxEditorElemDef, lightingFrac) == 0x2E0 &&
                  offsetof(FxEditorElemDef, elemType) == 0x330 && offsetof(FxEditorElemDef, trailDef) == 0x444 &&
                  offsetof(FxEditorElemDef, spawnSound) == 0xA68 && offsetof(FxEditorElemDef, spotLightEndRadius) == 0xA88,
              "FxEditorElemDef");

struct FxEditorEffectDef
{
	char name[64];
	int elemCount;
	unsigned short flags;
	unsigned char editorFlags;
	unsigned char edPriority;
	vec3_t boundMin;
	vec3_t boundMax;
	vec3_t boundCenter;
	vec3_t boundSize;
	float occlusionQueryDepthBias;
	int occlusionQueryFadeIn;
	int occlusionQueryFadeOut;
	FxFloatRange occlusionQueryScaleRange;
	FxEditorElemDef elems[32];
};
static_assert(sizeof(FxEditorEffectDef) == 0x15290 && offsetof(FxEditorEffectDef, occlusionQueryScaleRange) == 0x84 &&
                  offsetof(FxEditorEffectDef, elems) == 0x90,
              "FxEditorEffectDef");

// names made up, but for the two structures': which of FxFlagOutputSet's words a flag's keyword is a bit of
enum
{
	FX_FLAGS_EDITOR,  // FxEditorElemDef::editorFlags
	FX_FLAGS_ELEM,    // FxEditorElemDef::flags
	FX_FLAGS_ATLAS,   // FxEditorElemAtlas::behavior
	FX_FLAGS_EFFECT,  // FxEditorEffectDef::flags
	FX_FLAGS_COUNT,
};
struct FxFlagDef
{
	const char *name;
	int flagType;
	unsigned int mask;
	unsigned int value;
};
struct FxFlagOutputSet
{
	int *flags[FX_FLAGS_COUNT];
};

const FxEffectDef *FX_Register(const char *name);
bool FX_ParseFlagsField(const char **parse, FxFlagOutputSet *flagOutputSet);
bool FX_ParseCurve(const char **parse, int dimCount, float minValue, float maxValue, const FxCurve **shape);
bool FX_ParseGraphRange(const char **parse, int dimCount, float minValue, float maxValue, float *scale,
                        const FxCurve *shape[2]);
#endif
