// gfx_d3d/r_model_lighting.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_model_lighting.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140755480  gfx_d3d/r_model_lighting.cpp:53 (CoDMPServer_PC 00A7B040)
// Original Store MP 140755480, ZM 140752FC0, SP 1405F8130.
void R_EncodeLightingSH(const GfxLightingSH &lightingSH,GfxLightingSHQuantized *encodedLightingSH)
{
    const float *inRows[3]={lightingSH.V0,lightingSH.V1,lightingSH.V2};
    unsigned short *outRows[3]={encodedLightingSH->V0,encodedLightingSH->V1,encodedLightingSH->V2};
    for(int c=0;c<4;++c){
        for(int r=0;r<3;++r){
            float v=inRows[r][c];
            if(v>=16.0f) v=16.0f;
            else if(v<=-16.0f) v=-16.0f;
            outRows[r][c]=static_cast<unsigned short>(static_cast<int>((v-(-16.0f))*2047.96875f+0.5f));
        }
    }
}

// 1407556B0  gfx_d3d/r_model_lighting.cpp:287 (CoDMPServer_PC 00A7B3D0)
// Original Store MP 1407556B0, ZM 1407531F0, SP 1405F8360.
void R_SetStaticModelLightingConsts(unsigned short lightingHandle,unsigned char visibility,const GfxLightingSHQuantized *lightingSH,float *outLookup,float *outSh0,float *outSh1,float *outSh2)
{
    const unsigned int idx=static_cast<unsigned int>(lightingHandle)-1u;
    const unsigned int x=(idx&0x7fu)<<2;
    const unsigned int y=(idx>>5)&0x7fffffcu;
    outLookup[0]=static_cast<float>(x)*0.001953125f+0.00390625f;
    outLookup[1]=(static_cast<float>(y)+2.0f)*modelLightGlob.invImageHeight;
    outLookup[2]=0.5f;
    outLookup[3]=static_cast<float>(visibility)*0.003921568859368563f;
    auto decodeRow=[](const unsigned short v[4],float out[4]){
        for(int i=0;i<4;++i){
            const float norm=static_cast<float>(v[i])*1.5259021893143654e-05f;
            out[i]=norm*32.0f-16.0f;
        }
    };
    decodeRow(lightingSH->V0,outSh0);
    decodeRow(lightingSH->V1,outSh1);
    decodeRow(lightingSH->V2,outSh2);
}

// CoDMPServer_PC 00A7B540, inlined in R_AllocModelLighting. An entry must be
// free across the current and both preceding frames. A competing reservation
// restarts the scan from the latest rover.
static unsigned int R_AllocModelLightingPixel(GfxModelLightGlob *glob)
{
    for (;;) {
        unsigned int start = glob->pixelFreeRover;
        unsigned int word = start;
        do {
            unsigned int current = __atomic_load_n(&glob->currPixelFreeBits[word], __ATOMIC_RELAXED);
            unsigned int freeBits = glob->prevPrevPixelFreeBits[word] & glob->prevPixelFreeBits[word] & current;
            if (freeBits) {
                unsigned int bit = __builtin_clz(freeBits);
                glob->pixelFreeRover = word;
                unsigned int next = current & ~(0x80000000u >> bit);
                if (__atomic_compare_exchange_n(&glob->currPixelFreeBits[word], &current, next, false,
                                                __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
                    return word * 32 + bit;
                break;
            }
            word = (word + 1) % glob->pixelFreeBitsWordCount;
            if (word == start) {
                glob->allocModelFail = 1;
                return 0;
            }
        } while (true);
    }
}

static bool R_ModelLightingOriginMatches(const vec3_t &origin, const float *cached, float toleranceSq)
{
    if (toleranceSq > 0.0f) {
        float dx = cached[0] - origin.x;
        float dy = cached[1] - origin.y;
        float dz = cached[2] - origin.z;
        return toleranceSq > (dy * dy + dx * dx) + dz * dz;
    }
    // B1207: UCOMISS followed by JNZ treats unordered components as equal.
    for (int i = 0; i < 3; ++i)
        if (cached[i] < origin.v[i] || cached[i] > origin.v[i])
            return false;
    return true;
}

// 140755880  CoDMPServer_PC 00A7C230
unsigned int R_AllocModelLighting(const vec3_t &lightingOrigin, float lightingOriginToleranceSq, bool useHeroLighting,
                                  unsigned short *cachedLightingHandle, GfxLightingInfo *lightingInfoOut)
{
    GfxModelLightGlob &glob = modelLightGlob;
    unsigned short handle = *cachedLightingHandle;
    if (handle) {
        unsigned int index = handle - glob.baseIndex - 1;
        if (R_ModelLightingOriginMatches(lightingOrigin, glob.lightingOrigins[index], lightingOriginToleranceSq)) {
            GfxLightingInfo cached = glob.lightingInfo[index];
            if (cached.primaryLightIndex != 255) {
                __atomic_fetch_and(&glob.currPixelFreeBits[index >> 5], ~(0x80000000u >> (index & 31)), __ATOMIC_SEQ_CST);
                *lightingInfoOut = cached;
                return handle;
            }
        }
    }

    unsigned int index = R_AllocModelLightingPixel(&glob);
    if (glob.allocModelFail) {
        *lightingInfoOut = {255, 0, 0};
        return 0;
    }
    unsigned int dest = glob.baseIndex + index;
    handle = static_cast<unsigned short>(dest + 1);
    memcpy(glob.lightingOrigins[index], lightingOrigin.v, sizeof(lightingOrigin));
    *cachedLightingHandle = handle;
    lightingInfoOut->primaryLightIndex = 255;
    lightingInfoOut->reflectionProbeIndex = static_cast<unsigned char>(R_CalcReflectionProbeIndex(lightingOrigin));
    lightingInfoOut->lightingHandle = handle;
    glob.lightingInfo[index] = *lightingInfoOut;
    glob.lightingSHAndVis[index] = {};

    GfxLightingInfo *cached = &glob.lightingInfo[index];
    GfxLightingSHAndVis &sample = glob.lightingSHAndVis[dest - glob.baseIndex];
    unsigned int primary = R_GetLightingAtPoint(&store_world->lightGrid, lightingOrigin, static_cast<unsigned short>(dest),
                                                &sample.vis, &sample.sh, GFX_MODELLIGHT_EXTRAPOLATE, useHeroLighting);
    lightingInfoOut->primaryLightIndex = static_cast<unsigned char>(primary);
    if (cached)
        cached->primaryLightIndex = static_cast<unsigned char>(primary);
    return handle;
}

// 140755DE0  gfx_d3d/r_model_lighting.cpp:1166 (CoDMPServer_PC 00A7BA50)
// Original Store MP 140755DE0, ZM 140753920, SP 1405F8A90.
void R_ResetModelLighting()
{
    for(unsigned i=0;i<4;++i)
        memset(modelLightGlob.pixelFreeBits[i],0xff,modelLightGlob.pixelFreeBitsSize);
    for(unsigned int i=0;i<modelLightGlob.xmodelEntryLimit;++i){
        modelLightGlob.lightingOrigins[i][0]=3.402823466e+38f;
        modelLightGlob.lightingOrigins[i][1]=3.402823466e+38f;
        modelLightGlob.lightingOrigins[i][2]=3.402823466e+38f;
    }
    if(smodelLightGlob.local.assignedCount>0){
        GfxStaticModelDrawInst *smodelDrawInsts=store_world->dpvs.smodelDrawInsts;
        for(unsigned int i=0;i<smodelLightGlob.local.assignedCount;++i){
            const unsigned short smodelIdx=smodelLightGlob.local.smodelIndex[i];
            smodelDrawInsts[smodelIdx].lightingHandle=0;
        }
    }
    smodelLightGlob.local.assignedCount=0;
}

// 140755EC0  gfx_d3d/r_model_lighting.cpp:1290 (CoDMPServer_PC 00A7BC70)
// Original Store MP 140755EC0, ZM 140753A00, SP 1405F8B70.
void R_SetModelLightingForSource(unsigned short handle,GfxCmdBufSourceState *source)
{
    const unsigned int idx=static_cast<unsigned int>(handle)-1u;
    const unsigned int y=(idx>>5)&0x7fffffcu;
    const unsigned int x=(idx&0x7fu)<<2;
    const GfxLightingSHAndVis &entry=modelLightGlob.lightingSHAndVis[idx-modelLightGlob.baseIndex];
    source->input.consts[69][0]=static_cast<float>(x)*0.001953125f+0.00390625f;
    source->input.consts[69][1]=(static_cast<float>(y)+2.0f)*modelLightGlob.invImageHeight;
    source->input.consts[69][2]=0.5f;
    source->input.consts[69][3]=entry.vis;
    memcpy(source->input.consts[70],&entry.sh,sizeof(GfxLightingSH));
    ++source->constVersions[69];
    ++source->constVersions[70];
    ++source->constVersions[71];
    ++source->constVersions[72];
}

// 140755B70  gfx_d3d/r_model_lighting.cpp (not in the server under this name; file inferred: model lighting)
void R_UploadModelLighting(const GfxModelLightingPatch *patchList,unsigned int patchCount)
{
    if(patchCount==0){
        return;
    }
    int curImg=static_cast<int>(modelLightGlob.currentImage);
    int idx=curImg&1;
    modelLightGlob.currentImage=static_cast<unsigned int>(curImg+1);
    void *stagingImg=modelLightGlob.stagingImages[idx];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    do{
        T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),stagingImg,0u,2u,0u,&modelLightGlob.lockedBox);
    }while(alwaysfails!=0);
    if(modelLightGlob.buffer==nullptr){
        size_t bufBytes=static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u;
        modelLightGlob.buffer=static_cast<unsigned char *>(::operator new[](bufBytes));
        memset(modelLightGlob.buffer,0,static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u);
    }
    unsigned int depthPitch=modelLightGlob.lockedBox.DepthPitch;
    unsigned int rowPitch=modelLightGlob.lockedBox.RowPitch;
    unsigned int outIdx=0;
    unsigned int zBase=8;
    for(int z=0;z<4;++z){
        unsigned int yOff=zBase;
        for(int y=0;y<4;++y){
            s_modelLightingSampleOffset[outIdx+0]=yOff-8;
            s_modelLightingSampleOffset[outIdx+1]=yOff-4;
            s_modelLightingSampleOffset[outIdx+2]=yOff;
            s_modelLightingSampleOffset[outIdx+3]=yOff+4;
            yOff+=rowPitch;
            outIdx+=4;
        }
        zBase+=depthPitch;
    }
    s_modelLightingRowPitch=rowPitch;
    s_modelLightingDepthDelta=depthPitch-rowPitch*3u;
    for(unsigned int i=0;i<patchCount;++i){
        const GfxModelLightingPatch *patch=&patchList[i];
        unsigned int handle=patch->modelLightingIndex;
        unsigned int xOff=(handle&0x7Fu)<<4;
        unsigned int yRow=((handle>>5)&0x7FFFFFCu)*s_modelLightingRowPitch;
        unsigned char *dst=modelLightGlob.buffer+yRow+xOff;
        R_ConvertModelLightingSample(&patch->colors,dst);
    }
    memcpy(modelLightGlob.lockedBox.pData,modelLightGlob.buffer,static_cast<size_t>(modelLightGlob.lockedBox.DepthPitch)*4u);
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),stagingImg,0u);
    modelLightGlob.lockedBox.pData=nullptr;
    ID3D11Resource *dstTex=nullptr;
    T6_COM_CALL(modelLightGlob.image->texture.basemap,7,void(WINAPI *)(void *,ID3D11Resource **),&dstTex);
    T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dstTex,stagingImg);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    IUnknown_Release(dstTex);
}
#endif
