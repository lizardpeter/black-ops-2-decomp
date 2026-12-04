// gfx_d3d/rb_sky.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_sky.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140768B10  gfx_d3d/rb_sky.cpp (not in the server under this name; file inferred: the server's dynamic initializer for sunFlareArray (rb_sky.cpp:17))
SunFlareDynamic *SunFlareDynamic_ctor(SunFlareDynamic *self)
{
    self->flareIntensity=0.0f;
    self->sunVisibilityAdjust=0.0f;
    self->currentBlind=0.0f;
    self->currentGlare=0.0f;
    self->lastTime=0;
    self->lastVisibility=0.0f;
    self->lastDot=0.0f;
    self->occlusionQueryHandle=0xFFFFu;
    return self;
}

// 140768B30  gfx_d3d/rb_sky.cpp (not in the server under this name; file inferred: with the server's RB_DrawSunFlareCore (rb_sky.cpp:208))
void RB_SunBillboard(float widthInClipSpace,float heightInClipSpace,unsigned int color)
{
    unsigned short baseVert=static_cast<unsigned short>(tess.vertexCount);
    const GfxViewParms *vp=gfxCmdBufSourceState.viewParms3D;
    const sunflare_t *sun=GfxWorld_sun(store_world);
    float sx=sun->sunFxPosition[0];
    float sy=sun->sunFxPosition[1];
    float sz=sun->sunFxPosition[2];
    float cx=sy*vp->viewProjectionMatrix.m[1][0]+sx*vp->viewProjectionMatrix.m[0][0]+sz*vp->viewProjectionMatrix.m[2][0];
    float cy=sx*vp->viewProjectionMatrix.m[0][1]+sy*vp->viewProjectionMatrix.m[1][1]+sz*vp->viewProjectionMatrix.m[2][1];
    float cz=sx*vp->viewProjectionMatrix.m[0][2]+sy*vp->viewProjectionMatrix.m[1][2]+sz*vp->viewProjectionMatrix.m[2][2];
    float cw=sx*vp->viewProjectionMatrix.m[0][3]+sy*vp->viewProjectionMatrix.m[1][3]+sz*vp->viewProjectionMatrix.m[2][3];
    int idx=tess.indexCount;
    tess.indices[idx+0]=static_cast<unsigned short>(baseVert+3u);
    tess.indices[idx+1]=baseVert;
    tess.indices[idx+2]=static_cast<unsigned short>(baseVert+2u);
    tess.indices[idx+3]=static_cast<unsigned short>(baseVert+2u);
    tess.indices[idx+4]=baseVert;
    tess.indices[idx+5]=static_cast<unsigned short>(baseVert+1u);
    tess.indexCount+=6;
    GfxVertex *v=&tess.verts[baseVert];
    v[0].normal=0x3FFE7F7Fu;
    v[0].texCoord[0]=0.0f;
    v[0].texCoord[1]=0.0f;
    v[0].color=color;
    v[1].normal=0x3FFE7F7Fu;
    v[1].texCoord[0]=1.0f;
    v[1].texCoord[1]=0.0f;
    v[1].color=color;
    v[2].normal=0x3FFE7F7Fu;
    v[2].texCoord[0]=1.0f;
    v[2].texCoord[1]=1.0f;
    v[2].color=color;
    v[3].normal=0x3FFE7F7Fu;
    v[3].texCoord[0]=0.0f;
    v[3].texCoord[1]=1.0f;
    v[3].color=color;
    tess.vertexCount+=4;
    float dz=cw*0.00050000002f;
    float dx=cw*widthInClipSpace;
    float dy=cw*heightInClipSpace;
    for(int i=0;i<4;++i){
        v[i].xyzw[0]=cx;
        v[i].xyzw[1]=cy;
        v[i].xyzw[2]=cz;
        v[i].xyzw[3]=cw;
    }
    v[0].xyzw[0]+=dx;
    v[0].xyzw[1]+=dy;
    v[0].xyzw[2]+=dz;
    v[1].xyzw[0]+=dx;
    v[1].xyzw[1]-=dy;
    v[1].xyzw[2]+=dz;
    v[2].xyzw[0]-=dx;
    v[2].xyzw[1]-=dy;
    v[2].xyzw[2]+=dz;
    v[3].xyzw[0]-=dx;
    v[3].xyzw[1]+=dy;
    v[3].xyzw[2]+=dz;
}

// 140768E50  gfx_d3d/rb_sky.cpp:228 (CoDMPServer_PC 00A91AB0)
void RB_DrawSunFlare(float *colorTint,SunFlareDynamic *sunFlare,int frameTime)
{
    if(colorTint[0]==0.0f&&colorTint[1]==0.0f&&colorTint[2]==0.0f){
        colorTint[0]=1.0f;
        colorTint[1]=1.0f;
        colorTint[2]=1.0f;
    }
    if(DX(nvStereoActivated)){
        return;
    }
    const sunflare_t *sun=GfxWorld_sun(store_world);
    if(sun->flareMaterial==nullptr){
        return;
    }
    float dot=sunFlare->lastDot;
    float minDot=sun->flareMinDot;
    if(dot<=minDot){
        return;
    }
    float maxDot=sun->flareMaxDot;
    float lerp=(dot>=maxDot)?1.0f:((dot-minDot)/(maxDot-minDot));
    float size=lerp*sun->flareMaxSize+sun->flareMinSize;
    float maxAlpha=lerp*sun->flareMaxAlpha;
    float intensity=Store_UpdateOverTime(sunFlare->flareIntensity,sunFlare->lastVisibility,sun->flareFadeInTime,sun->flareFadeOutTime,frameTime);
    sunFlare->flareIntensity=intensity;
    float alpha=intensity*maxAlpha*sunFlare->sunVisibilityAdjust;
    RB_SetTessTechnique(GfxWorld_sun(store_world)->flareMaterial,2);
    unsigned int b=static_cast<unsigned char>(Store_FloorToInt(alpha*colorTint[2]*255.0f+0.5f));
    unsigned int g=static_cast<unsigned char>(Store_FloorToInt(alpha*colorTint[1]*255.0f+0.5f));
    unsigned int r=static_cast<unsigned char>(Store_FloorToInt(alpha*colorTint[0]*255.0f+0.5f));
    unsigned int color=0xFF000000u|(b<<16)|(g<<8)|r;
    RB_SetIdentity();
    RB_SunBillboard(size*0.0015625f,size*0.0020833334f,color);
}

// 1407690B0  gfx_d3d/rb_sky.cpp:278 (CoDMPServer_PC 00A91DD0)
void RB_CalcSunBlind(SunFlareDynamic *sunFlare,int frameTime,float *blind,float *glare)
{
    const sunflare_t *sun=GfxWorld_sun(store_world);
    const GfxViewParms *vp=gfxCmdBufSourceState.viewParms3D;
    float dot=sun->sunFxPosition[1]*vp->axis[0][1]+sun->sunFxPosition[0]*vp->axis[0][0]+sun->sunFxPosition[2]*vp->axis[0][2];
    float blindVal=0.0f;
    if(sun->blindMaxDarken>0.0f){
        float lerp=0.0f;
        if(dot>sun->blindMinDot){
            lerp=(dot>=sun->blindMaxDot)?1.0f:((dot-sun->blindMinDot)/(sun->blindMaxDot-sun->blindMinDot));
        }
        float goal=lerp*(sunFlare->lastVisibility*sunFlare->sunVisibilityAdjust);
        float cur=Store_UpdateOverTime(sunFlare->currentBlind,goal,sun->blindFadeInTime,sun->blindFadeOutTime,frameTime);
        sunFlare->currentBlind=cur;
        blindVal=cur*GfxWorld_sun(store_world)->blindMaxDarken;
    }
    *blind=blindVal;
    sun=GfxWorld_sun(store_world);
    float glareVal=0.0f;
    if(sun->glareMaxLighten>0.0f){
        float lerp=0.0f;
        if(dot>sun->glareMinDot){
            lerp=(dot>=sun->glareMaxDot)?1.0f:((dot-sun->glareMinDot)/(sun->glareMaxDot-sun->glareMinDot));
        }
        float goal=lerp*(sunFlare->lastVisibility*sunFlare->sunVisibilityAdjust);
        float cur=Store_UpdateOverTime(sunFlare->currentGlare,goal,sun->glareFadeInTime,sun->glareFadeOutTime,frameTime);
        sunFlare->currentGlare=cur;
        glareVal=cur*GfxWorld_sun(store_world)->glareMaxLighten;
    }
    *glare=glareVal;
}

// 140724890  gfx_d3d/rb_sky.cpp (not in the server under this name; file inferred: sun flare queries, with sunFlareArray (rb_sky.cpp))
void RB_SampleSunFlareQueries(Corona *corona)
{
    if(s_hiResShot.active!=0){
        return;
    }
    int slot=r_glob.backEndFrameCount%(DX(gpuCount)+1);
    if(corona->query[slot]==nullptr||corona->queryMax[slot]==nullptr){
        corona->targetVisibility=0.0f;
        return;
    }
    if(corona->queryIssued[slot]){
        unsigned int occludedCount=RB_HW_ReadOcclusionQuery(corona->query[slot]);
        unsigned int maxCount=RB_HW_ReadOcclusionQuery(corona->queryMax[slot]);
        bool error=(occludedCount==0xFFFFFFFFu||maxCount==0xFFFFFFFFu||occludedCount>maxCount);
        float vis=0.0f;
        if(maxCount!=0){
            float ratio=static_cast<float>(occludedCount)/static_cast<float>(maxCount);
            if(ratio>=1.0f){
                vis=1.0f;
            }else if(ratio>0.0f){
                vis=ratio;
            }
        }
        if(!error){
            corona->targetVisibility=vis;
        }
    }
    ID3D11Query *q0=corona->query[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),27,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),q0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_SetTessTechnique(store_additiveMaterial,2);
    RB_SetIdentity();
    RB_TessCoronaBillboard(corona,0xFF000000u,3.5f,1);
    RB_EndTessSurface();
    q0=corona->query[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),28,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),q0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);

    ID3D11Query *q1=corona->queryMax[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),27,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),q1);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_SetTessTechnique(store_additiveMaterialNoDepth,2);
    RB_SetIdentity();
    RB_TessCoronaBillboard(corona,0xFF000000u,3.5f,1);
    RB_EndTessSurface();
    q1=corona->queryMax[slot];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),28,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),q1);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    corona->queryIssued[slot]=true;
}

// 140724FE0  gfx_d3d/rb_sky.cpp (not in the server under this name; file inferred: sun flare queries, with sunFlareArray (rb_sky.cpp))
void RB_AllocSunFlareQueries(Corona *corona)
{
    struct QueryDesc {
        unsigned int Query;
        unsigned int MiscFlags;
    };
    for(int i=0;i<5;++i){
        QueryDesc desc0{1u,0u};
        ID3D11Query *q0=nullptr;
        HRESULT hr0=T6_COM_CALL(DX(device),24,HRESULT(WINAPI *)(ID3D11Device *,const QueryDesc *,ID3D11Query **),&desc0,&q0);
        corona->query[i]=(hr0<0)?nullptr:q0;
        QueryDesc desc1{1u,0u};
        ID3D11Query *q1=nullptr;
        HRESULT hr1=T6_COM_CALL(DX(device),24,HRESULT(WINAPI *)(ID3D11Device *,const QueryDesc *,ID3D11Query **),&desc1,&q1);
        corona->queryMax[i]=(hr1<0)?nullptr:q1;
    }
}

// 140725070  gfx_d3d/rb_sky.cpp (not in the server under this name; file inferred: sun flare queries, with sunFlareArray (rb_sky.cpp))
void RB_FreeSunFlareQueries(Corona *corona)
{
    for(int i=0;i<5;++i){
        if(corona->queryMax[i]!=nullptr){
            do{
                IUnknown_Release(corona->queryMax[i]);
                bool retry=store_142155DFC!=0;
                corona->queryMax[i]=nullptr;
                if(!retry)break;
            }while(true);
        }
        if(corona->query[i]!=nullptr){
            do{
                IUnknown_Release(corona->query[i]);
                bool retry=store_142155DFC!=0;
                corona->query[i]=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
}
#endif
