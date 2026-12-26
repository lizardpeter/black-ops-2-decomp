// gfx_d3d/r_light.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_light.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_add_bsp_store.h"
#include "gfx_d3d/r_marks_store.h"

// 1407255F0  gfx_d3d/r_add_cmdbuf.h:199 (CoDMPServer_PC 00A444C0)
int R_AllocDrawSurf(GfxDelayedCmdBuf *buf, GfxDrawSurf drawSurf, GfxDrawSurfList *list, unsigned int size)
{
    if (buf->drawSurfKey.packed != drawSurf.packed)
        R_EndDelayedCmdBuf(buf);

    // Leave one slot for the terminating zero.
    if (buf->primDrawSurfSize <= size) {
        R_EndDelayedCmdBuf(buf);
        // B1212: failed reservations still advance the shared counter.
        unsigned int pos = static_cast<unsigned int>(
            __atomic_fetch_add(&frontEndDataOut->primDrawSurfPos, 512ull, __ATOMIC_SEQ_CST));
        if (pos + 512 > 65536) {
            buf->primDrawSurfSize = 0;
            return 0;
        }
        buf->primDrawSurfPos = pos;
        buf->primDrawSurfSize = 512;
    }

    if (buf->drawSurfKey.packed != drawSurf.packed) {
        if (list->current >= list->end)
            return 0;
        buf->drawSurfKey = drawSurf;
        *list->current++ = (drawSurf.packed & ~0xFFFFull) | (buf->primDrawSurfPos & 0xFFFFu);
    }
    return 1;
}

// 1407256D0  gfx_d3d/r_add_bsp.h:52 (CoDMPServer_PC 00A44780)
void R_AddBspDrawSurfs(GfxDrawSurf drawSurf, const unsigned short *list, unsigned int count,
                       GfxDelayedCmdBuf *buf, GfxDrawSurfList *drawSurfList)
{
    unsigned int allocSize = (count + 1) >> 1;
    if (R_AllocDrawSurf(buf, drawSurf, drawSurfList, allocSize + 1)) {
        R_WritePrimDrawSurfInt(buf, count);
        // B1213: an odd count copies the extra halfword too. Store advances
        // by one 64-bit slot for every 32-bit pair of surface indices.
        memcpy(&frontEndDataOut->primDrawSurfsBuf[2 * buf->primDrawSurfPos], list, allocSize * 4ull);
        buf->primDrawSurfSize -= allocSize;
        buf->primDrawSurfPos += allocSize;
    }
}

// 140726770  CoDMPServer_PC 00A45D10
int R_AllowBspSpotLightShadows(int surfIndex)
{
    return store_world->dpvs.surfaceCastsShadow[surfIndex] != 0;
}

// 140726790  CoDMPServer_PC 00A45D80
bool R_SortBspLightSurfaces(StoreBspSurfNode *a, StoreBspSurfNode *b)
{
    return a < b;
}

// 140726B50  CoDMPServer_PC 00A45D90
int R_AllowStaticModelSpotLight(int smodelIndex)
{
    return store_world->dpvs.smodelCastsShadow[smodelIndex] != 0;
}

// The Store linker folds std::_Sort_unchecked on surface pointers with the
// dvar pointer specialization (14046DD50). Both compare through a callback.
extern void R_SortSurfacePointers(StoreBspSurfNode **first, StoreBspSurfNode **last, long long ideal,
                                  bool (*compare)(StoreBspSurfNode *, StoreBspSurfNode *))
    __asm__("??$_Sort_unchecked@PEAPEAUdvar_t@@_JP6A_NPEBU1@0@Z@std@@YAXPEAPEAUdvar_t@@0_JP6A_NPEBU1@2@Z@Z");

static int R_DynamicSpotShadowIndex(const GfxLight *visibleLights)
{
    if (visibleLights[0].type != 2)
        return -1;
    // B1218: a visible spot assumes the backend has at least one shadowable light.
    const GfxBackEndData *data = frontEndDataOut;
    return data->shadowableLights[data->shadowableLightCount - 1].spotShadowIndex;
}

static void R_DynamicSpotBounds(const GfxLight &light, vec3_t &mins, vec3_t &maxs)
{
    for (int i = 0; i < 3; ++i) {
        mins[i] = light.origin[i] - light.radius;
        maxs[i] = light.origin[i] + light.radius;
    }
}

// 1407267A0  CoDMPServer_PC 00A466A0. R_FrustumSurfaces (00A6AB20)
// and the first level of R_FrustumSurfaces_r are inlined in Store.
void R_GetBspLightSurfs(const GfxLight *visibleLights)
{
    int spotShadowIndex = R_DynamicSpotShadowIndex(visibleLights);
    if (spotShadowIndex == -1)
        return;

    vec3_t mins, maxs;
    R_DynamicSpotBounds(visibleLights[0], mins, maxs);
    const vec4_t *planes = reinterpret_cast<const vec4_t *>(scene.dynamicSpotLightPlanes);
    StoreBspSurfNode *surfs[1024];
    int count = 0;
    unsigned char cellBits[32];
    memset(cellBits, 0, store_world->cellBitsCount);
    R_FrustumSurfaces_r(reinterpret_cast<mnode_t *>(store_world->dpvsPlanes.nodes), mins, maxs, planes,
                        6, R_AllowBspSpotLightShadows, surfs, 1024, &count, cellBits);
    R_SortSurfacePointers(surfs, surfs + count, count, R_SortBspLightSurfaces);

    unsigned int stageIndex = 37 + 3 * spotShadowIndex;
    unsigned long long *drawSurfs = scene.drawSurfs[stageIndex];
    GfxBspDrawSurfData shadowSurfData;
    R_InitBspDrawSurf(&shadowSurfData, drawSurfs, 1024);
    StoreBspSurfNode *surfaces = store_world->dpvs.surfaces;
    const GfxDrawSurf *surfaceMaterials = store_world->dpvs.surfaceMaterials;
    for (int i = 0; i < count; ++i) {
        unsigned int index = static_cast<unsigned int>(surfs[i] - surfaces);
        // B1213: the high halfword of the single-index pair is not initialized.
        unsigned short pair[2];
        pair[0] = static_cast<unsigned short>(index);
        R_AddBspDrawSurfs(surfaceMaterials[index], pair, 1, &shadowSurfData.delayedCmdBuf,
                          &shadowSurfData.drawSurfList);
    }
    R_EndDelayedCmdBuf(&shadowSurfData.delayedCmdBuf);
    scene.drawSurfCount[stageIndex] = static_cast<int>(shadowSurfData.drawSurfList.current - drawSurfs);
}

extern GfxLodParms store_correctedLodParms[4];
static_assert(offsetof(GfxLodParms, ramp) == 0xC && offsetof(GfxStaticModelDrawInst, model) == 0x38 &&
              offsetof(XModel, materialHandles) == 0x48, "Store static spotlight inputs");

static int R_SpotShadowLod(const GfxStaticModelDrawInst &inst, const GfxLodParms &parms)
{
    float dx = parms.origin[0] - inst.origin[0];
    float dy = parms.origin[1] - inst.origin[1];
    float dz = parms.origin[2] - inst.origin[2];
    float distance = sqrtf(dy * dy + dx * dx + dz * dz);
    float adjusted = distance * parms.ramp[0].scale + parms.ramp[0].bias;
    if (adjusted >= inst.cullDist)
        return -1;

    float invScale = 1.0f / (inst.scale > 1.0f ? inst.scale : 1.0f);
    float lodDist = invScale * adjusted;
    float normalDist = invScale * distance;
    const XModel *model = inst.model;
    for (int i = 0; i < model->numLods; ++i) {
        if (!(lodDist >= model->lodInfo[i].dist))
            return i;
    }
    if (lodDist != normalDist) {
        for (int i = 0; i < model->numLods; ++i) {
            if (!(normalDist >= model->lodInfo[i].dist))
                return i;
        }
    }
    return -1;
}

// 140726B70  CoDMPServer_PC 00A45E00. Store inlines the frustum query
// and the delayed command writer for a single static model instance.
void R_GetStaticModelLightSurfs(int viewIndex, const GfxLight *visibleLights)
{
    int spotShadowIndex = R_DynamicSpotShadowIndex(visibleLights);
    if (spotShadowIndex == -1)
        return;

    vec3_t mins, maxs;
    R_DynamicSpotBounds(visibleLights[0], mins, maxs);
    const vec4_t *planes = reinterpret_cast<const vec4_t *>(scene.dynamicSpotLightPlanes);
    unsigned short smodels[1024];
    int count = 0;
    unsigned char cellBits[32];
    memset(cellBits, 0, store_world->cellBitsCount);
    R_FrustumStaticModels_r(reinterpret_cast<mnode_t *>(store_world->dpvsPlanes.nodes), mins, maxs, planes,
                            6, R_AllowStaticModelSpotLight, smodels, 1024, &count, cellBits);

    unsigned int stageIndex = 38 + 3 * spotShadowIndex;
    unsigned long long *drawSurfs = scene.drawSurfs[stageIndex];
    GfxDrawSurfList list = {drawSurfs, drawSurfs + 1024};
    GfxDelayedCmdBuf delayed = {~0ull, 0, 0, {~0ull}};
    const GfxLodParms &parms = store_correctedLodParms[viewIndex];
    for (int i = 0; i < count; ++i) {
        unsigned int index = smodels[i];
        const GfxStaticModelDrawInst &inst = store_world->dpvs.smodelDrawInsts[index];
        int lod = R_SpotShadowLod(inst, parms);
        if (lod < 0)
            continue;
        const XModel *model = inst.model;
        const XModelLodInfo &info = model->lodInfo[lod];
        unsigned int surfaceCount = model->numsurfs ? info.numsurfs : 0;
        GfxStaticModelId id = R_GetStaticModelId(index, lod);
        for (unsigned int j = 0; j < surfaceCount; ++j) {
            unsigned int surfaceIndex = info.surfIndex + j;
            const Material *material = model->materialHandles[surfaceIndex];
            if (!(material->gameFlags & 0x40))
                continue;
            GfxDrawSurf key = {(material->drawSurf & ~(0xFull << 52)) |
                               (static_cast<unsigned long long>(id.surfType & 0xF) << 52)};
            if (!R_AllocDrawSurf(&delayed, key, &list, 3))
                break;
            R_WritePrimDrawSurfInt(&delayed, 1);
            R_WritePrimDrawSurfInt(&delayed, reinterpret_cast<unsigned long long>(&model->surfs[surfaceIndex]));
            frontEndDataOut->primDrawSurfsBuf[2 * delayed.primDrawSurfPos] = id.objectId;
            ++delayed.primDrawSurfPos;
            --delayed.primDrawSurfSize;
        }
    }
    R_EndDelayedCmdBuf(&delayed);
    scene.drawSurfCount[stageIndex] = static_cast<int>(list.current - drawSurfs);
}

extern "C" vec3_t store_rg_viewOrg; // rg.viewOrg, 1427E7514
static_assert(offsetof(GfxLight, type) == 0 && offsetof(GfxLight, dir) == 0x14 && offsetof(GfxLight, origin) == 0x20 &&
              offsetof(GfxLight, radius) == 0x2C && offsetof(GfxLight, cosHalfFovOuter) == 0x30, "Store spot light");

// 140725780  CoDMPServer_PC 00A44AF0
bool R_LightImportanceGreaterEqual(const GfxLight *a, const GfxLight *b)
{
    if (a->type != b->type)
        return a->type == 2;
    auto distanceSq = [](const GfxLight *light) {
        float x = store_rg_viewOrg.x - light->origin[0];
        float y = store_rg_viewOrg.y - light->origin[1];
        float z = store_rg_viewOrg.z - light->origin[2];
        return y * y + x * x + z * z;
    };
    return distanceSq(b) * (a->radius * a->radius) >= distanceSq(a) * (b->radius * b->radius);
}

static vec3_t R_SpotLightUnitCross(const float *a, const float *b)
{
    vec3_t v;
    v.x = a[1] * b[2] - a[2] * b[1];
    v.y = a[2] * b[0] - a[0] * b[2];
    v.z = a[0] * b[1] - a[1] * b[0];
    float length = __builtin_sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    float inv = 1.0f / (length > 0.0f ? length : 1.0f);
    for (int j = 0; j < 3; ++j)
        v[j] *= inv;
    return v;
}

// 140725D70  CoDMPServer_PC 00A450F0
void R_ComputeSpotLightCrossDirs(const GfxLight *light, vec3_t *crossDirs)
{
    int axis = 0;
    for (int i = 1; i < 3; ++i) {
        if (__builtin_fabsf(light->dir[axis]) > __builtin_fabsf(light->dir[i]))
            axis = i;
    }
    crossDirs[0] = {};
    crossDirs[0][axis] = 1.0f;
    crossDirs[1] = R_SpotLightUnitCross(light->dir, crossDirs[0].v);
    crossDirs[0] = R_SpotLightUnitCross(crossDirs[1].v, light->dir);
}

// 140725F60  CoDMPServer_PC 00A453A0
void R_CalcSpotLightPlanes(const GfxLight *light, float dynamicSpotLightNearPlaneOffset, vec4_t *planes)
{
    auto distance = [](const float *n, const float *v) {
        return -(n[1] * v[1] + n[0] * v[0] + n[2] * v[2]);
    };
    vec3_t nearPoint, farPoint;
    for (int i = 0; i < 3; ++i) {
        planes[0].v[i] = light->dir[i];
        nearPoint[i] = -light->dir[i] * dynamicSpotLightNearPlaneOffset + light->origin[i];
    }
    planes[0].v[3] = distance(planes[0].v, nearPoint.v);

    vec3_t crossDirs[2];
    R_ComputeSpotLightCrossDirs(light, crossDirs);
    float cosine = light->cosHalfFovOuter;
    // B1227: Store assumes a valid cosine and takes the square root without clamping.
    float negSine = -__builtin_sqrtf(1.0f - cosine * cosine);
    for (int i = 0; i < 4; ++i) {
        float *plane = planes[i + 1].v;
        float scale = i < 2 ? cosine : -cosine;
        for (int j = 0; j < 3; ++j)
            plane[j] = crossDirs[i & 1][j] * scale + (-light->dir[j]) * negSine;
        plane[3] = distance(plane, light->origin);
    }
    for (int i = 0; i < 3; ++i) {
        planes[5].v[i] = -light->dir[i];
        farPoint[i] = -light->dir[i] * light->radius + light->origin[i];
    }
    planes[5].v[3] = distance(planes[5].v, farPoint.v);
}

extern "C" const dvar_t *store_r_dlightLimit;

// CoDMPServer_PC 00A44C30. Store inlines the partial partition, preserving
// the resulting order within the kept and discarded groups.
static void R_MostImportantLights(const GfxLight **lights, int count, int keep)
{
    for (;;) {
        const GfxLight *pivot = lights[0];
        int left = 0, right = count;
        for (;;) {
            do {
                ++left;
            } while (left < right && R_LightImportanceGreaterEqual(lights[left], pivot));
            if (left <= right) {
                do {
                    --right;
                } while (right >= left && R_LightImportanceGreaterEqual(pivot, lights[right]));
            }
            if (left > right)
                break;
            const GfxLight *tmp = lights[left];
            lights[left] = lights[right];
            lights[right] = tmp;
        }
        if (left == count) {
            --left;
            lights[0] = lights[right];
            lights[right] = pivot;
        }
        if (left == keep)
            return;
        if (left < keep) {
            count -= left;
            keep -= left;
            lights += left;
        } else {
            count = left;
        }
    }
}

// 140725840  CoDMPServer_PC 00A44DC0
int R_GetPointLightPartitions(GfxLight *visibleLights)
{
    GfxLight merged[32];
    int count = 0;
    for (int i = 0; i < scene.addedLightCount; ++i) {
        if (scene.isAddedLightCulled[i])
            continue;
        const GfxLight &light = scene.addedLight[i];
        int j;
        for (j = 0; j < count; ++j) {
            GfxLight &existing = merged[j];
            // B1228: only the existing light has to be type 5. The incoming
            // light can be a spotlight and still merge into this point light.
            if (existing.type != 5 || __builtin_fabsf(light.radius - existing.radius) >= 10.0f)
                continue;
            float x = existing.origin[0] - light.origin[0];
            float y = existing.origin[1] - light.origin[1];
            float z = existing.origin[2] - light.origin[2];
            if (y * y + x * x + z * z >= 100.0f)
                continue;
            for (int k = 0; k < 3; ++k) {
                existing.origin[k] = (light.origin[k] + existing.origin[k]) * 0.5f;
                existing.diffuseColor[k] += light.diffuseColor[k];
            }
            if (light.radius - existing.radius >= 0.0f)
                existing.radius = light.radius;
            break;
        }
        if (j == count)
            merged[count++] = light;
    }

    const GfxLight *lights[32];
    for (int i = 0; i < count; ++i)
        lights[i] = &merged[i];
    int limit = store_r_dlightLimit ? Dvar_GetInt(store_r_dlightLimit) : 0;
    if (count > limit) {
        R_MostImportantLights(lights, count, limit);
        count = limit;
    }
    for (int i = 0; i < count; ++i)
        visibleLights[i] = *lights[i];
    return count;
}
#endif
