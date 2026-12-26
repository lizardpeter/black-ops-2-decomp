// gfx_d3d/r_pointlights.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_pointlights.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_rendercmds.h"
#include "t6_static.h"
#include <math.h>
#include <stdlib.h>

extern const dvar_t *store_r_heroLighting;
extern const dvar_t *store_r_lightGridEnableTweaks;
extern const dvar_t *store_r_lightGridIntensity;
extern const dvar_t *store_r_lightGridContrast;
extern vec3_t store_lightGridBasisDirs[56];

struct GfxHeroLight {
    unsigned char type;
    unsigned char unused[3];
    vec3_t color;
    vec3_t dir;
    vec3_t origin;
    float radius;
    float cosHalfFovOuter;
    float cosHalfFovInner;
    int exponent;
};
struct GfxHeroLightTree {
    vec3_t mins;
    vec3_t maxs;
    int leftNode;
    int rightNode;
};
static_assert(offsetof(GfxHeroLight, color) == 4 && offsetof(GfxHeroLight, dir) == 0x10 &&
              offsetof(GfxHeroLight, origin) == 0x1C && offsetof(GfxHeroLight, radius) == 0x28 &&
              offsetof(GfxHeroLight, cosHalfFovOuter) == 0x2C && offsetof(GfxHeroLight, cosHalfFovInner) == 0x30 &&
              sizeof(GfxHeroLight) == 0x38, "Store GfxHeroLight");
static_assert(offsetof(GfxHeroLightTree, leftNode) == 0x18 && offsetof(GfxHeroLightTree, rightNode) == 0x1C &&
              sizeof(GfxHeroLightTree) == 0x20, "Store GfxHeroLightTree");

T6_STATIC unsigned int g_heroLightCount T6_AT("", "g_heroLightCount");
T6_STATIC unsigned int g_heroLightTreeCount T6_AT("", "g_heroLightTreeCount");
T6_STATIC GfxHeroLight *g_heroLights T6_AT("", "g_heroLights");
T6_STATIC GfxHeroLightTree *g_heroLightTree T6_AT("", "g_heroLightTree");

static float R_LightGridDot(const vec3_t &a, const vec3_t &b)
{
    return a.y * b.y + a.x * b.x + a.z * b.z;
}

// 14076A520  CoDMPServer_PC 00A98160
void GatherIncidentEnergyInSpaceForLightFromDir(const vec3_t &energy, const vec3_t &lightFromDir,
                                                vec3_t *incidentEnergy)
{
    for (int i = 0; i < 56; ++i) {
        float amount = R_LightGridDot(lightFromDir, store_lightGridBasisDirs[i]);
        if (amount > 0.0f) {
            for (int axis = 0; axis < 3; ++axis)
                incidentEnergy[i].v[axis] += amount * energy.v[axis];
        }
    }
}

// 14076A9F0  CoDMPServer_PC 00A98370
void AddLightGridLightingForDir(vec3_t *lightingForDir, GfxDecodedLightGridColors *colors)
{
    for (int i = 0; i < 56; ++i)
        for (int j = 0; j < 3; ++j)
            colors->rgb[i][j] += lightingForDir[i].v[j];
}

// Inlined in R_AddHeroOnlyLightsToGridColors. CoDMPServer_PC 00A98510.
static bool EvaluateHeroLightForGrid(const GfxHeroLight *light, const vec3_t &heroPos, vec3_t &dirToLight,
                                     vec3_t &attenuatedColor)
{
    constexpr int GFX_LIGHT_TYPE_OMNI = 5;
    for (int i = 0; i < 3; ++i)
        dirToLight.v[i] = light->origin.v[i] - heroPos.v[i];
    float distanceSq = R_LightGridDot(dirToLight, dirToLight);
    float radius = light->radius;
    if (light->type != GFX_LIGHT_TYPE_OMNI && light->cosHalfFovOuter > 1.0e-6)
        radius /= light->cosHalfFovOuter;
    if (distanceSq > radius * radius)
        return false;
    float distance = sqrtf(distanceSq);
    if (!(distance >= 0.001f))
        return false;
    float invDistance = 1.0f / distance;
    for (int i = 0; i < 3; ++i)
        dirToLight.v[i] *= invDistance;

    float angular = 1.0f;
    if (light->type != GFX_LIGHT_TYPE_OMNI) {
        float cosine = R_LightGridDot(dirToLight, light->dir);
        if (!(cosine > light->cosHalfFovOuter))
            return false;
        if (cosine < light->cosHalfFovInner)
            angular = (cosine - light->cosHalfFovOuter) / (light->cosHalfFovInner - light->cosHalfFovOuter);
    }
    float fraction = distance / radius;
    fraction = fraction >= 1.0f ? 1.0f : fraction > 0.0f ? fraction : 0.0f;
    float falloff = (1.0f - fraction) * (1.0f - fraction) * angular;
    for (int i = 0; i < 3; ++i)
        attenuatedColor.v[i] = falloff * light->color.v[i];
    return true;
}

static float R_LightGridFloat(const dvar_t *dvar)
{
    if (!dvar)
        return 0.0f;
    if (dvar->type == DVAR_TYPE_FLOAT)
        return dvar->current.value;
    if (dvar->type == DVAR_TYPE_INT)
        return static_cast<float>(dvar->current.integer);
    return static_cast<float>(atof(dvar->current.string));
}

static bool R_LightGridEnabled(const dvar_t *dvar)
{
    return dvar && (dvar->type == DVAR_TYPE_BOOL ? dvar->current.enabled : atoi(dvar->current.string) != 0);
}

// 14076ACF0  CoDMPServer_PC 00A986D0
void R_AdjustLightColorSamples(GfxDecodedLightGridColors *colors)
{
    float intensity = R_LightGridFloat(store_r_lightGridIntensity);
    for (int i = 0; i < 56; ++i)
        for (int j = 0; j < 3; ++j)
            colors->rgb[i][j] *= intensity;
    float power = R_LightGridFloat(store_r_lightGridContrast) + 1.0f;
    for (int i = 0; i < 56; ++i)
        for (int j = 0; j < 3; ++j)
            colors->rgb[i][j] = powf(colors->rgb[i][j], power);
}

// 14076B640  CoDMPServer_PC 00A988D0
void R_AddHeroOnlyLightsToGridColors(GfxDecodedLightGridColors *packed, const vec3_t *heroPos)
{
    if (!R_LightGridEnabled(store_r_heroLighting) || !heroPos)
        return;
    if (R_LightGridEnabled(store_r_lightGridEnableTweaks))
        R_AdjustLightColorSamples(packed);

    g_heroLights = store_world->heroLights;
    g_heroLightTree = store_world->heroLightTree;
    g_heroLightCount = store_world->heroLightCount;
    g_heroLightTreeCount = store_world->heroLightTreeCount;
    if (!g_heroLightCount)
        return;

    vec3_t incidentEnergy[56];
    bool foundAny = false;
    // B1210: the compiled world is expected to fit the fixed traversal stack.
    int stack[32];
    unsigned int stackPtr = 1;
    stack[0] = g_heroLightTreeCount ? 0 : -1;
    do {
        int node = stack[--stackPtr];
        if (node < 0) {
            vec3_t dirToLight;
            vec3_t attenuatedColor;
            if (EvaluateHeroLightForGrid(&g_heroLights[~node], *heroPos, dirToLight, attenuatedColor)) {
                if (!foundAny) {
                    memset(incidentEnergy, 0, sizeof(incidentEnergy));
                    foundAny = true;
                }
                GatherIncidentEnergyInSpaceForLightFromDir(attenuatedColor, dirToLight, incidentEnergy);
            }
        } else {
            const GfxHeroLightTree &tree = g_heroLightTree[node];
            if (heroPos->x >= tree.mins.x && heroPos->y >= tree.mins.y && heroPos->z >= tree.mins.z &&
                !(heroPos->x > tree.maxs.x || heroPos->y > tree.maxs.y || heroPos->z > tree.maxs.z)) {
                if (tree.leftNode)
                    stack[stackPtr++] = tree.leftNode;
                if (tree.rightNode)
                    stack[stackPtr++] = tree.rightNode;
            }
        }
    } while (stackPtr);
    if (foundAny)
        AddLightGridLightingForDir(incidentEnergy, packed);
}
#endif
