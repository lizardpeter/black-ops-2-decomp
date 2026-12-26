// gfx_d3d/rb_light.cpp, Store builds
#define T6_SOURCE "gfx_d3d/rb_light.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_rendercmds.h"
#include <math.h>
#include <stdlib.h>

extern const dvar_t *store_r_showMissingLightGrid;

extern vec3_t store_lightGridBasisDirs[56];
void R_AddHeroOnlyLightsToGridColors(GfxDecodedLightGridColors *packed, const vec3_t *heroPos);

static float R_GridLuminance(const vec3_t &color)
{
    return (color.z + color.x) * 0.25f + color.y * 0.5f;
}

// 140745EF0  Store packs nine RGB coefficients into three shader vectors.
void Store_PackLightGridSH(const vec3_t *coeffs, GfxLightingSH *dest)
{
    float average = R_GridLuminance(coeffs[0]) + 0.0001f;
    float quadratic = R_GridLuminance(coeffs[7]);
    float scale = 1.0f / average;
    for (int i = 0; i < 3; ++i) {
        dest->V0[i] = scale * coeffs[0].v[i];
        dest->V1[i] = R_GridLuminance(coeffs[1 + i]);
        dest->V2[i] = R_GridLuminance(coeffs[4 + i]);
    }
    dest->V0[3] = quadratic * 3.0f;
    dest->V1[3] = average - quadratic;
    dest->V2[3] = R_GridLuminance(coeffs[8]);
}

// 140746110  CoDMPServer_PC 00A6EF30 with R_CalculateLightGridColorFromCoeffs (00A6EE90) inlined
void R_DecodeLightGridCoeffsWeighted(const GfxCompressedLightGridCoeffs *packed, vec3_t *outCoeffs,
                                     GfxDecodedLightGridColors *colors, float weight)
{
    for (int i = 0; i < 9; ++i) {
        for (int j = 0; j < 3; ++j) {
            unsigned int mask = g_keepXYZ.m128_u32[j];
            float value = Store_MaskFloat(static_cast<float>(packed->coeffs[i][j]), mask);
            value = (value * (1.0f / 65535.0f)) * 32.0f - 16.0f;
            outCoeffs[i].v[j] = Store_MaskFloat(value, mask) * weight;
        }
    }

    for (int i = 0; i < 56; ++i) {
        const vec3_t &dir = store_lightGridBasisDirs[i];
        for (int j = 0; j < 3; ++j) {
            float value = dir.x * outCoeffs[1].v[j] + outCoeffs[0].v[j];
            value += dir.y * outCoeffs[2].v[j];
            value += dir.z * outCoeffs[3].v[j];
            value += dir.z * dir.x * outCoeffs[4].v[j];
            value += dir.z * dir.y * outCoeffs[5].v[j];
            value += dir.y * dir.x * outCoeffs[6].v[j];
            value += (dir.z * dir.z * 3.0f - 1.0f) * outCoeffs[7].v[j];
            value += (dir.x * dir.x - dir.y * dir.y) * outCoeffs[8].v[j];
            colors->rgb[i][j] = value > 0.0f ? value : 0.0f;
        }
        colors->rgb[i][3] = 0.0f;
    }
}

// 140746460  CoDMPServer_PC 00A6F040
void R_DecodeLightGridColorsWeighted(const GfxCompressedLightGridColors *packed, GfxDecodedLightGridColors *colors,
                                     float weight)
{
    constexpr float scale = 32.0f * (1.0f / 255.0f) * (1.0f / 255.0f);
    // B1209: only RGB is written, though the upload copies the fourth float too.
    for (int i = 0; i < 56; ++i) {
        for (int j = 0; j < 3; ++j) {
            float value = packed->rgb[i][j];
            colors->rgb[i][j] = (value * value) * (weight * scale);
        }
    }
}

// 1407460A0  Store-only allocation of one upload patch for the back end.
GfxModelLightingPatch *Store_AllocModelLightingPatch()
{
    GfxBackEndData *data = frontEndDataOut;
    unsigned int index = __atomic_fetch_add(&data->modelLightingPatchCount, 1u, __ATOMIC_SEQ_CST);
    // B1208: the renderer terminates the frame with ERR_FATAL on the 4097th patch.
    if (index >= 4096)
        Com_Error(ERR_FATAL, "modelLightingPatchList ran out of elements.");
    GfxModelLightingPatch *patch = &data->modelLightingPatchList[index];
    memset(patch, 0, sizeof(*patch));
    return patch;
}

static void R_StoreLightGridColors(GfxDecodedLightGridColors *colors, const vec3_t *heroPos, unsigned short dest)
{
    R_AddHeroOnlyLightsToGridColors(colors, heroPos);
    GfxModelLightingPatch *patch = Store_AllocModelLightingPatch();
    patch->modelLightingIndex = dest;
    memcpy(&patch->colors, colors, sizeof(*colors));
}

// 140748110  CoDMPServer_PC 00A6FAE0
void R_SetLightGridColorsFromIndex(const GfxLightGrid *grid, unsigned int colorsIndex, const vec3_t *heroPos,
                                   unsigned short dest, GfxLightingSH *destSH)
{
    GfxDecodedLightGridColors colors;
    if (grid->coeffCount) {
        vec3_t coeffs[9];
        R_DecodeLightGridCoeffsWeighted(&grid->coeffs[colorsIndex], coeffs, &colors, 1.0f);
        Store_PackLightGridSH(coeffs, destSH);
    } else {
        R_DecodeLightGridColorsWeighted(&grid->colors[colorsIndex], &colors, 1.0f);
        *destSH = {};
    }
    R_StoreLightGridColors(&colors, heroPos, dest);
}

// 140748220  CoDMPServer_PC 00A6FD40
void R_BlendAndSetLightGridColors(const GfxLightGrid *grid, const unsigned short *colorsIndex, const float *colorsWeight,
                                  unsigned int colorsCount, const vec3_t *heroPos, float weightNormalizeScale,
                                  unsigned short dest, GfxLightingSH *destSH)
{
    GfxDecodedLightGridColors accumulatedColors;
    vec3_t accumulatedCoeffs[9];
    float weight = weightNormalizeScale * colorsWeight[0];
    if (grid->coeffCount)
        R_DecodeLightGridCoeffsWeighted(&grid->coeffs[colorsIndex[0]], accumulatedCoeffs, &accumulatedColors, weight);
    else
        R_DecodeLightGridColorsWeighted(&grid->colors[colorsIndex[0]], &accumulatedColors, weight);

    for (unsigned int i = 1; i < colorsCount; ++i) {
        GfxDecodedLightGridColors decodedColors;
        weight = weightNormalizeScale * colorsWeight[i];
        if (grid->coeffCount) {
            vec3_t decodedCoeffs[9];
            R_DecodeLightGridCoeffsWeighted(&grid->coeffs[colorsIndex[i]], decodedCoeffs, &decodedColors, weight);
            for (int k = 0; k < 9; ++k)
                for (int j = 0; j < 3; ++j)
                    accumulatedCoeffs[k].v[j] += decodedCoeffs[k].v[j];
        } else {
            R_DecodeLightGridColorsWeighted(&grid->colors[colorsIndex[i]], &decodedColors, weight);
        }
        for (int k = 0; k < 56; ++k)
            for (int j = 0; j < 3; ++j)
                accumulatedColors.rgb[k][j] += decodedColors.rgb[k][j];
    }
    if (grid->coeffCount)
        Store_PackLightGridSH(accumulatedCoeffs, destSH);
    else
        *destSH = {};
    R_StoreLightGridColors(&accumulatedColors, heroPos, dest);
}

// 140748800  CoDMPServer_PC 00A704C0
void R_SetBlackLightGridColors(unsigned short dest, float *destVis, GfxLightingSH *destSH)
{
    GfxModelLightingPatch *patch = Store_AllocModelLightingPatch();
    patch->modelLightingIndex = dest;
    if (destVis)
        *destVis = 0.0f;
    if (destSH)
        *destSH = {{1, 1, 1, 0}, {0, 0, 0, 1}, {0, 0, 0, 0}};
}

// 140748D80  CoDMPServer_PC 00A70550
void R_SetDebugLightGridColors(unsigned short dest, float *destVis, GfxLightingSH *destSH)
{
    GfxModelLightingPatch *patch = Store_AllocModelLightingPatch();
    patch->modelLightingIndex = dest;
    for (auto &color : patch->colors.rgb) {
        color[1] = 16.0f;
        color[2] = 16.0f;
    }
    if (destVis)
        *destVis = 0.0f;
    if (destSH)
        *destSH = {{0, 16, 16, 0}, {0, 0, 0, 1}, {0, 0, 0, 0}};
}

// Inlined from R_LookupSkyGridVolumesAtPoint (CoDMPServer_PC 00A705F0).
static const GfxSkyGridVolume *R_FindSkyGridVolume(const GfxLightGrid *grid, const vec3_t &samplePos)
{
    for (unsigned int i = 0; i < grid->skyGridVolumeCount; ++i) {
        const GfxSkyGridVolume &volume = grid->skyGridVolumes[i];
        bool inside = true;
        for (int j = 0; j < 3; ++j)
            if (!(samplePos.v[j] >= volume.mins[j]) || samplePos.v[j] > volume.maxs[j])
                inside = false;
        if (inside)
            return &volume;
    }
    return nullptr;
}

static void R_ComputeLightGridAverageAndVisibility(const GfxDecodedLightGridColors &colors, float primaryWeight,
                                                    vec4_t &outColor)
{
    for (int j = 0; j < 3; ++j) {
        float sum = 0.0f;
        for (int i = 0; i < 56; ++i)
            sum += colors.rgb[i][j];
        outColor.v[j] = sum * (1.0f / 56.0f);
    }
    outColor.w = primaryWeight;
}

// 1407494C0  CoDMPServer_PC 00A708C0
unsigned char R_ExtrapolateAverageLightingAtPoint(const GfxLightGrid *grid, const vec3_t &samplePos,
                                                  unsigned int defaultGridEntry, vec4_t &colorWithPrimaryWeight)
{
    if (grid->colorCount <= defaultGridEntry && grid->coeffCount <= defaultGridEntry) {
        colorWithPrimaryWeight = {};
        return 0;
    }

    unsigned short skyGridEntry = static_cast<unsigned short>(defaultGridEntry);
    unsigned char primaryLightIndex = static_cast<unsigned char>(grid->sunPrimaryLightIndex);
    float visibility = 1.0f;
    if (const GfxSkyGridVolume *sky = R_FindSkyGridVolume(grid, samplePos)) {
        skyGridEntry = sky->colorsIndex;
        primaryLightIndex = sky->primaryLightIndex;
        visibility = sky->visibility * (1.0f / 255.0f);
    } else if (!defaultGridEntry) {
        const dvar_t *show = store_r_showMissingLightGrid;
        if (show && (show->type == DVAR_TYPE_BOOL ? show->current.enabled : atoi(show->current.string) != 0)) {
            colorWithPrimaryWeight.x = 0.0f;
            colorWithPrimaryWeight.y = 16.0f;
            colorWithPrimaryWeight.z = 16.0f;
            colorWithPrimaryWeight.w = 0.0f;
            return 0;
        }
    }

    const GfxLightGrid &worldGrid = store_world->lightGrid;
    GfxDecodedLightGridColors decodedColors;
    if (worldGrid.coeffCount) {
        vec3_t decodedCoeffs[9];
        R_DecodeLightGridCoeffsWeighted(&worldGrid.coeffs[skyGridEntry], decodedCoeffs, &decodedColors, 1.0f);
    } else {
        R_DecodeLightGridColorsWeighted(&worldGrid.colors[skyGridEntry], &decodedColors, 1.0f);
    }
    R_ComputeLightGridAverageAndVisibility(decodedColors, visibility, colorWithPrimaryWeight);
    return primaryLightIndex;
}

struct GfxLightGridRow {
    unsigned short colStart;
    unsigned short colCount;
    unsigned short zStart;
    unsigned short zCount;
    unsigned int firstEntry;
};
static_assert(offsetof(GfxLightGridRow, firstEntry) == 8 && sizeof(GfxLightGridRow) == 12,
              "Store GfxLightGridRow");

// Runs encode a column count, a height, and (for nonempty runs) a common
// lower Z relative to the row. Tall rows use a second byte for that offset.
static unsigned int R_GridBlockZ(const unsigned char *run, const GfxLightGridRow *row)
{
    return run[2] + (row->zCount > 255 ? (run[3] << 8) : 0);
}

static void R_GridColumnPair(const GfxLightGrid *grid, const unsigned char *run, unsigned int first,
                             unsigned int dz, const GfxLightGridEntry **out)
{
    out[0] = dz < run[1] ? &grid->entries[first + dz] : nullptr;
    out[1] = dz + 1 < run[1] ? &grid->entries[first + dz + 1] : nullptr;
}

// 1407497C0  CoDMPServer_PC 00A70B20
void R_GetLightGridSampleEntryQuad(const GfxLightGrid *grid, const unsigned int *pos,
                                    const GfxLightGridEntry **entries, unsigned int *defaultGridEntry)
{
    entries[0] = entries[1] = entries[2] = entries[3] = nullptr;
    unsigned int axis = grid->rowAxis;
    unsigned int rowIndex = pos[axis] - grid->mins[axis];
    if (rowIndex >= static_cast<unsigned int>(grid->maxs[axis] - grid->mins[axis] + 1))
        return;
    unsigned int start = grid->rowDataStart[rowIndex];
    if (start == 0xFFFF)
        return;

    const auto *row = reinterpret_cast<const GfxLightGridRow *>(grid->rawRowData + 4 * start);
    unsigned int col = pos[grid->colAxis] - row->colStart;
    unsigned int z = pos[2] - row->zStart;
    // Allow the sample just before the first column or layer. Its upper
    // neighbor can still contribute to the interpolation.
    if (col + 1 > row->colCount)
        return;
    if (z + 1 > row->zCount) {
        if (pos[2] < row->zStart)
            *defaultGridEntry = 0;
        return;
    }

    const auto *run = reinterpret_cast<const unsigned char *>(row + 1);
    unsigned int firstBlockEntry = row->firstEntry;
    unsigned int rleSizeFull = row->zCount > 255 ? 4 : 3;
    if (col == ~0u) {
        unsigned int lower = R_GridBlockZ(run, row);
        R_GridColumnPair(grid, run, firstBlockEntry, z - lower, entries + 2);
        if (z < lower)
            *defaultGridEntry = 0;
        return;
    }

    while (col >= run[0]) {
        col -= run[0];
        firstBlockEntry += run[0] * run[1];
        run += run[1] ? rleSizeFull : 2;
    }
    if (!run[1]) {
        // Empty runs consult the top of the following column for fallback.
        const unsigned char *next = run + 2;
        if (next[1] && z < R_GridBlockZ(next, row) + next[1])
            *defaultGridEntry = 0;
        if (col + 1 < run[0])
            return;
    } else {
        unsigned int lower = R_GridBlockZ(run, row);
        if (z < lower)
            *defaultGridEntry = 0;
        unsigned int first = firstBlockEntry + col * run[1];
        R_GridColumnPair(grid, run, first, z - lower, entries);
        if (col + 1 < run[0]) {
            R_GridColumnPair(grid, run, first + run[1], z - lower, entries + 2);
            return;
        }
    }
    if (pos[grid->colAxis] + 1 != static_cast<unsigned int>(row->colStart + row->colCount)) {
        firstBlockEntry += run[0] * run[1];
        run += run[1] ? rleSizeFull : 2;
        R_GridColumnPair(grid, run, firstBlockEntry, z - R_GridBlockZ(run, row), entries + 2);
    }
}

// 140749B30  CoDMPServer_PC 00A710B0
unsigned char R_LightGridLookup(const GfxLightGrid *grid, const vec3_t &samplePos, float *cornerWeight,
                               const GfxLightGridEntry **cornerEntry, unsigned int *defaultGridEntry)
{
    unsigned int pos[3];
    for (int axis = 0; axis < 3; ++axis)
        pos[axis] = (Store_FloorToInt(samplePos.v[axis]) + 131072) >> (axis == 2 ? 6 : 5);

    *defaultGridEntry = 1;
    const float row = (samplePos.v[grid->rowAxis] + 131072.0f) / 32.0f - pos[grid->rowAxis];
    const float col = (samplePos.v[grid->colAxis] + 131072.0f) / 32.0f - pos[grid->colAxis];
    const float z = (samplePos.z + 131072.0f) / 64.0f - pos[2];
    const float quad[4] = {(1.0f - col) * (1.0f - z), (1.0f - col) * z, col * (1.0f - z), col * z};
    for (int i = 0; i < 4; ++i) {
        cornerWeight[i] = (1.0f - row) * quad[i];
        cornerWeight[i + 4] = row * quad[i];
    }
    R_GetLightGridSampleEntryQuad(grid, pos, cornerEntry, defaultGridEntry);
    ++pos[grid->rowAxis];
    R_GetLightGridSampleEntryQuad(grid, pos, cornerEntry + 4, defaultGridEntry);

    unsigned char primaryLightIndex = 0;
    float bestPrimaryLightWeight = 0.0f;
    bool found = false;
    for (int i = 0; i < 8; ++i) {
        if (!cornerEntry[i])
            continue;
        if (!(cornerWeight[i] >= 0.001f)) {
            cornerEntry[i] = nullptr;
            continue;
        }
        unsigned char light = cornerEntry[i]->primaryLightIndex;
        if (!found) {
            memset(cornerEntry, 0, i * sizeof(*cornerEntry));
            found = true;
        } else if (primaryLightIndex) {
            // Prefer an explicit light over the sun (255), then use weight.
            if (!light || (primaryLightIndex != 255 && (light == 255 || bestPrimaryLightWeight >= cornerWeight[i])))
                continue;
        }
        primaryLightIndex = light;
        bestPrimaryLightWeight = cornerWeight[i];
    }
    return primaryLightIndex;
}

// 140749E30  CoDMPServer_PC 00A714B0, including the sky volume lookup.
// Store reuses the extrapolateBehavior argument slot for the default entry.
unsigned int R_GetLightingAtPoint(const GfxLightGrid *grid, const vec3_t &samplePos, unsigned short dest,
                                  float *destVis, GfxLightingSH *destSH, GfxModelLightExtrapolation, bool useHeroLighting)
{
    float cornerWeight[8];
    const GfxLightGridEntry *cornerEntry[8];
    unsigned int defaultGridEntry;
    unsigned int primaryLightIndex = R_LightGridLookup(grid, samplePos, cornerWeight, cornerEntry, &defaultGridEntry);
    if (primaryLightIndex == 255)
        primaryLightIndex = static_cast<unsigned char>(grid->sunPrimaryLightIndex);

    const vec3_t *heroPos = useHeroLighting ? &samplePos : nullptr;
    unsigned short sampleColors[8];
    float sampleWeight[8];
    unsigned int count = 0;
    float primaryWeight = 0.0f;
    float primaryVisibility = 0.0f;
    float totalWeight = 0.0f;
    for (int i = 0; i < 8; ++i) {
        const GfxLightGridEntry *entry = cornerEntry[i];
        if (!entry)
            continue;
        if (entry->primaryLightIndex == primaryLightIndex ||
            (primaryLightIndex == grid->sunPrimaryLightIndex && entry->primaryLightIndex == 255)) {
            primaryWeight += cornerWeight[i];
            primaryVisibility += entry->visibility * cornerWeight[i];
        }
        totalWeight += cornerWeight[i];
        unsigned int j = 0;
        while (j < count && sampleColors[j] != entry->colorsIndex)
            ++j;
        if (j == count) {
            sampleColors[count] = entry->colorsIndex;
            sampleWeight[count++] = cornerWeight[i];
        } else {
            sampleWeight[j] += cornerWeight[i];
        }
    }

    constexpr float visibilityScale = 1.0f / 255.0f;
    if (count) {
        *destVis = (visibilityScale / primaryWeight) * primaryVisibility;
        if (count == 1)
            R_SetLightGridColorsFromIndex(grid, sampleColors[0], heroPos, dest, destSH);
        else
            R_BlendAndSetLightGridColors(grid, sampleColors, sampleWeight, count, heroPos, 1.0f / totalWeight, dest, destSH);
        return primaryLightIndex;
    }

    if (grid->colorCount <= defaultGridEntry && grid->coeffCount <= defaultGridEntry) {
        R_SetBlackLightGridColors(dest, destVis, destSH);
        return 0;
    }

    *destVis = 1.0f;
    if (const GfxSkyGridVolume *sky = R_FindSkyGridVolume(grid, samplePos)) {
        *destVis = sky->visibility * visibilityScale;
        R_SetLightGridColorsFromIndex(grid, sky->colorsIndex, heroPos, dest, destSH);
        return sky->primaryLightIndex;
    }

    const dvar_t *show = store_r_showMissingLightGrid;
    if (!defaultGridEntry && show && (show->type == DVAR_TYPE_BOOL ? show->current.enabled : atoi(show->current.string) != 0)) {
        R_SetDebugLightGridColors(dest, destVis, destSH);
        return 0;
    }
    R_SetLightGridColorsFromIndex(grid, static_cast<unsigned short>(defaultGridEntry), heroPos, dest, destSH);
    return static_cast<unsigned char>(grid->sunPrimaryLightIndex);
}

struct ComPrimaryLight {
    unsigned char type;
    unsigned char canUseShadowMap;
    unsigned char exponent;
    char priority;
    short cullDist;
    unsigned char useCookie;
    unsigned char shadowmapVolume;
    vec3_t color;
    vec3_t dir;
    vec3_t origin;
    float radius;
    float cosHalfFovOuter;
    float cosHalfFovInner;
    float cosHalfFovExpanded;
    float rotationLimit;
    float translationLimit;
    float mipDistance;
    float dAttenuation;
    float roundness;
    vec4_t diffuseColor;
    vec4_t falloff;
    vec4_t angle;
    vec4_t aAbB;
    vec4_t cookieControl0;
    vec4_t cookieControl1;
    vec4_t cookieControl2;
    const char *defName;
};
static_assert(offsetof(ComPrimaryLight, dir) == 0x14 && offsetof(ComPrimaryLight, origin) == 0x20 &&
              offsetof(ComPrimaryLight, radius) == 0x2C && offsetof(ComPrimaryLight, cosHalfFovOuter) == 0x30 &&
              offsetof(ComPrimaryLight, cosHalfFovInner) == 0x34 && offsetof(ComPrimaryLight, diffuseColor) == 0x50 &&
              sizeof(ComPrimaryLight) == 0xC8, "Store ComPrimaryLight");
extern ComPrimaryLight *store_primaryLights;

static float R_GridPrimaryLightFalloff(const ComPrimaryLight &light, const vec3_t &samplePos)
{
    float dx = light.origin.x - samplePos.x;
    float dy = light.origin.y - samplePos.y;
    float dz = light.origin.z - samplePos.z;
    float distance = sqrtf(dy * dy + dx * dx + dz * dz);
    float fraction = distance / light.radius;
    float falloff = 1.0f - (fraction >= 1.0f ? 1.0f : fraction);
    falloff *= falloff;

    constexpr int GFX_LIGHT_TYPE_SPOT = 2;
    if (light.type == GFX_LIGHT_TYPE_SPOT) {
        float invDistance = 1.0f / (distance > 0.0f ? distance : 1.0f);
        float cosine = invDistance * dy * light.dir.y + invDistance * dx * light.dir.x + invDistance * dz * light.dir.z;
        if (!(cosine > 0.0f))
            cosine = 0.0f;
        float amount = (cosine - light.cosHalfFovOuter) / (light.cosHalfFovInner - light.cosHalfFovOuter);
        falloff *= amount > 0.0f ? (amount >= 1.0f ? 1.0f : amount) : 0.0f;
    }
    return falloff;
}

// 14074A110  CoDMPServer_PC 00A71760
void R_GetAverageLightingAtPoint(const vec3_t &samplePos, float primaryLightFraction, vec3_t &outColor)
{
    const GfxLightGrid &grid = store_world->lightGrid;
    float cornerWeight[8];
    const GfxLightGridEntry *cornerEntry[8];
    unsigned int defaultGridEntry;
    unsigned char primaryLightIndex = R_LightGridLookup(&grid, samplePos, cornerWeight, cornerEntry, &defaultGridEntry);
    // B1211: this path assumes the sun is light 1 regardless of the grid's sunPrimaryLightIndex.
    if (primaryLightIndex == 255)
        primaryLightIndex = 1;

    unsigned short sampleColors[8];
    float sampleWeight[8];
    unsigned int count = 0;
    float totalWeight = 0.0f;
    float primaryWeight = 0.0f;
    for (int i = 0; i < 8; ++i) {
        const GfxLightGridEntry *entry = cornerEntry[i];
        if (!entry)
            continue;
        unsigned char light = entry->primaryLightIndex;
        if (light && (light == primaryLightIndex || (primaryLightIndex == 1 && light == 255)))
            primaryWeight += (entry->visibility * cornerWeight[i]) * (1.0f / 255.0f);
        totalWeight += cornerWeight[i];
        unsigned int j = 0;
        while (j < count && sampleColors[j] != entry->colorsIndex)
            ++j;
        if (j < count) {
            sampleWeight[j] += cornerWeight[i];
        } else {
            sampleColors[count] = entry->colorsIndex;
            sampleWeight[count++] = cornerWeight[i];
        }
    }

    vec4_t average;
    if (!count) {
        primaryLightIndex = R_ExtrapolateAverageLightingAtPoint(&grid, samplePos, defaultGridEntry, average);
    } else {
        float scale = 1.0f / totalWeight;
        vec3_t coeffs[9];
        GfxDecodedLightGridColors accumulatedColors;
        for (unsigned int i = 0; i < count; ++i) {
            GfxDecodedLightGridColors decodedColors;
            GfxDecodedLightGridColors *colors = i ? &decodedColors : &accumulatedColors;
            float weight = sampleWeight[i] * scale;
            if (grid.coeffCount)
                R_DecodeLightGridCoeffsWeighted(&grid.coeffs[sampleColors[i]], coeffs, colors, weight);
            else
                R_DecodeLightGridColorsWeighted(&grid.colors[sampleColors[i]], colors, weight);
            if (i)
                for (int k = 0; k < 56; ++k)
                    for (int j = 0; j < 3; ++j)
                        accumulatedColors.rgb[k][j] += decodedColors.rgb[k][j];
        }
        R_ComputeLightGridAverageAndVisibility(accumulatedColors, primaryWeight, average);
    }

    if (!primaryLightIndex) {
        for (int j = 0; j < 3; ++j)
            outColor.v[j] = average.v[j];
    } else if (primaryLightIndex == 1) {
        const float *sun = store_world->sunParse.initWorldSun[0].sunCd;
        float scale = average.w * sun[3] * primaryLightFraction;
        for (int j = 0; j < 3; ++j)
            outColor.v[j] = scale * sun[j] + average.v[j];
    } else {
        const ComPrimaryLight &light = store_primaryLights[primaryLightIndex];
        float scale = average.w * R_GridPrimaryLightFalloff(light, samplePos) * primaryLightFraction;
        for (int j = 0; j < 3; ++j)
            outColor.v[j] = scale * light.diffuseColor.v[j] + average.v[j];
    }
}
#endif
