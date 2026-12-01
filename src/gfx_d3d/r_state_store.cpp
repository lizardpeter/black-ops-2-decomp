#define T6_SOURCE "gfx_d3d/r_state.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_state_store.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "universal/dvar.h"
#include <math.h>
#include <string.h>

extern const dvar_t *r_debugShader;
extern const dvar_t *r_colorMap;
extern const dvar_t *r_alphaMap;
extern const dvar_t *r_normalMap;
extern const dvar_t *r_specularMap;
extern const dvar_t *r_glossMap;
extern const dvar_t *r_occlusionMap;
extern const dvar_t *r_scaleViewport;
extern const dvar_t *store_r_outdoorAwayBias;
extern const dvar_t *store_r_outdoorDownBias;
extern GfxCmdBufInput gfxCmdBufInput;
extern GfxDrawConsts gfxDrawConsts;
extern GfxImage *store_shadowmapSun;
extern GfxImage *store_shadowmapSpot;
extern "C" {extern StoreRenderTarget store_renderTargets[72];extern unsigned store_shaderImageSlotCount;}

namespace {
const int s_codeConstUpdateFreq[211]={
    2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
    2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
    2,2,2,2,2,2,2,2,3,3,3,3,2,2,2,3,
    3,3,3,3,3,2,2,2,2,2,3,3,2,2,1,1,
    1,1,1,1,1,0,0,0,0,3,3,3,3,2,2,2,
    2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,
    3,3,3,3,3,3,3,3,3,3,2,2,2,2,2,2,
    2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,
    3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
    3,3,2,2,2,2,2,3,3,3,3,2,2,3,2,2,
    2,2,2,2,2,2,2,2,3,2,2,2,2,2,2,2,
    2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
    2,2,2,2,2,2,2,2,2,3,2,2,2,2,2,2,
    2,2,2
};
const float s_debugShaderConsts[8][4]={
    {0.0f,0.0f,0.0f,0.0f},
    {0.0f,0.0f,0.0f,1.0f},
    {1.0f,0.0f,0.0f,0.0f},
    {0.0f,1.0f,0.0f,0.0f},
    {0.0f,0.0f,1.0f,0.0f},
    {0.0f,0.0f,0.0f,0.0f},
    {0.20000000298023224f,0.20000000298023224f,0.20000000298023224f,1.0f},
    {0.0f,0.0f,0.0f,0.0f}
};
const float s_colorOverrideConsts[5][4]={
    {0.0f,0.0f,0.0f,1.0f},
    {0.0f,0.0f,0.0f,0.0f},
    {1.0f,1.0f,1.0f,1.0f},
    {0.7058823704719543f,0.7058823704719543f,0.7058823704719543f,1.0f},
    {0.501960813999176f,0.501960813999176f,0.501960813999176f,1.0f}
};
const float s_alphaOverrideConsts[3][4]={
    {0.0f,0.0f,0.0f,0.0f},
    {1.0f,1.0f,1.0f,1.0f},
    {0.7529411911964417f,0.7529411911964417f,0.7529411911964417f,1.0f}
};
const float s_specularOverrideConsts[3][4]={
    {0.20000000298023224f,0.20000000298023224f,0.20000000298023224f,1.0f},
    {0.0f,0.0f,0.0f,0.0f},
    {1.0f,1.0f,1.0f,1.0f}
};
const float s_glossOverrideConsts[8][4]={
    {0.0f,0.0f,0.0f,1.0f},
    {0.0f,0.0f,0.0f,0.0f},
    {1.0f,1.0f,1.0f,1.0f},
    {0.800000011920929f,0.800000011920929f,0.800000011920929f,1.0f},
    {0.6000000238418579f,0.6000000238418579f,0.6000000238418579f,1.0f},
    {0.4000000059604645f,0.4000000059604645f,0.4000000059604645f,1.0f},
    {0.20000000298023224f,0.20000000298023224f,0.20000000298023224f,1.0f},
    {0.0f,0.0f,0.0f,0.0f}
};
const float s_occlusionOverrideConsts[4][4]={
    {0.0f,0.0f,0.0f,1.0f},
    {0.0f,0.0f,0.0f,0.0f},
    {1.0f,1.0f,1.0f,1.0f},
    {0.501960813999176f,0.501960813999176f,0.501960813999176f,1.0f}
};
const unsigned CONST_SRC_CODE_RENDER_TARGET_SIZE=17;
const unsigned CONST_SRC_CODE_DEBUG_BUMPMAP=44;
const unsigned CONST_SRC_CODE_DEBUG_PERFORMANCE=45;
const unsigned CONST_SRC_CODE_VIEWPORT_DIMENSIONS=62;
const unsigned CONST_SRC_CODE_VIEWPORT_BIAS=63;
const unsigned CONST_SRC_CODE_DEBUG_COLOR_OVERRIDE=205;
const unsigned CONST_SRC_CODE_DEBUG_ALPHA_OVERRIDE=206;
const unsigned CONST_SRC_CODE_DEBUG_NORMAL_OVERRIDE=207;
const unsigned CONST_SRC_CODE_DEBUG_SPECULAR_OVERRIDE=208;
const unsigned CONST_SRC_CODE_DEBUG_GLOSS_OVERRIDE=209;
const unsigned CONST_SRC_CODE_DEBUG_OCCLUSION_OVERRIDE=210;
const unsigned CONST_SRC_CODE_GAMETIME=25;
const unsigned CONST_SRC_FIRST_CODE_MATRIX=211;
const unsigned CONST_SRC_CODE_VIEW_MATRIX=215;
const unsigned CONST_SRC_CODE_PROJECTION_MATRIX=219;
const unsigned CONST_SRC_CODE_WORLD_VIEW_MATRIX=223;
const unsigned CONST_SRC_CODE_VIEW_PROJECTION_MATRIX=227;
const unsigned CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX=231;
const unsigned CONST_SRC_CODE_SHADOW_LOOKUP_MATRIX=235;
const unsigned CONST_SRC_CODE_WORLD_OUTDOOR_LOOKUP_MATRIX=239;

void Store_Mat4Mul(const float a[4][4],const float b[4][4],float out[4][4]){
    for(int r=0;r<4;++r){
        const float a0=a[r][0],a1=a[r][1],a2=a[r][2],a3=a[r][3];
        for(int c=0;c<4;++c)
            out[r][c]=a0*b[0][c]+a1*b[1][c]+a2*b[2][c]+a3*b[3][c];
    }
}
void Store_Vec4MulMat4(const float v[4],const float m[4][4],float out[4]){
    const float v0=v[0],v1=v[1],v2=v[2],v3=v[3];
    for(int c=0;c<4;++c)
        out[c]=v0*m[0][c]+v1*m[1][c]+v2*m[2][c]+v3*m[3][c];
}
void Store_Transpose44(const float src[4][4],float dst[4][4]){
    for(int r=0;r<4;++r)
        for(int c=0;c<4;++c)
            dst[r][c]=src[c][r];
}
void Store_MatrixInverse44(const float m[4][4],float out[4][4]){
    const float s0=m[0][0]*m[1][1]-m[1][0]*m[0][1];
    const float s1=m[0][0]*m[1][2]-m[1][0]*m[0][2];
    const float s2=m[0][0]*m[1][3]-m[1][0]*m[0][3];
    const float s3=m[0][1]*m[1][2]-m[1][1]*m[0][2];
    const float s4=m[0][1]*m[1][3]-m[1][1]*m[0][3];
    const float s5=m[0][2]*m[1][3]-m[1][2]*m[0][3];
    const float c5=m[2][2]*m[3][3]-m[3][2]*m[2][3];
    const float c4=m[2][1]*m[3][3]-m[3][1]*m[2][3];
    const float c3=m[2][1]*m[3][2]-m[3][1]*m[2][2];
    const float c2=m[2][0]*m[3][3]-m[3][0]*m[2][3];
    const float c1=m[2][0]*m[3][2]-m[3][0]*m[2][2];
    const float c0=m[2][0]*m[3][1]-m[3][0]*m[2][1];
    const float det=s0*c5-s1*c4+s2*c3+s3*c2-s4*c1+s5*c0;
    const float inv=1.0f/det;
    out[0][0]=( m[1][1]*c5-m[1][2]*c4+m[1][3]*c3)*inv;
    out[0][1]=(-m[0][1]*c5+m[0][2]*c4-m[0][3]*c3)*inv;
    out[0][2]=( m[3][1]*s5-m[3][2]*s4+m[3][3]*s3)*inv;
    out[0][3]=(-m[2][1]*s5+m[2][2]*s4-m[2][3]*s3)*inv;
    out[1][0]=(-m[1][0]*c5+m[1][2]*c2-m[1][3]*c1)*inv;
    out[1][1]=( m[0][0]*c5-m[0][2]*c2+m[0][3]*c1)*inv;
    out[1][2]=(-m[3][0]*s5+m[3][2]*s2-m[3][3]*s1)*inv;
    out[1][3]=( m[2][0]*s5-m[2][2]*s2+m[2][3]*s1)*inv;
    out[2][0]=( m[1][0]*c4-m[1][1]*c2+m[1][3]*c0)*inv;
    out[2][1]=(-m[0][0]*c4+m[0][1]*c2-m[0][3]*c0)*inv;
    out[2][2]=( m[3][0]*s4-m[3][1]*s2+m[3][3]*s0)*inv;
    out[2][3]=( m[2][1]*s2-m[2][0]*s4-m[2][3]*s0)*inv; if(out[2][3]==0.0f) out[2][3]=0.0f;
    out[3][0]=(-m[1][0]*c3+m[1][1]*c1-m[1][2]*c0)*inv;
    out[3][1]=( m[0][0]*c3-m[0][1]*c1+m[0][2]*c0)*inv;
    out[3][2]=-(m[3][0]*s3-m[3][1]*s1+m[3][2]*s0)*inv;
    out[3][3]=( m[2][0]*s3-m[2][1]*s1+m[2][2]*s0)*inv;
}
}

// Original Store MP 1407645E0, ZM 140762120, SP 14060A340.
void R_InitCmdBufSourceState(GfxCmdBufSourceState *source,const GfxCmdBufInput *input,int cameraView){
    memset(source,0,sizeof(*source));
    memcpy(&source->input,input,sizeof(source->input));
    for(unsigned i=0;i<211;++i){
        if(input!=&gfxCmdBufInput && (s_codeConstUpdateFreq[i]==MTL_UPDATE_RARELY || s_codeConstUpdateFreq[i]==MTL_UPDATE_CUSTOM)){
            source->constVersions[i]=1;
        } else {
            source->input.consts[i][0]=3.402823466e+38f;
            source->input.consts[i][1]=3.402823466e+38f;
            source->input.consts[i][2]=3.402823466e+38f;
            source->input.consts[i][3]=0.0f;
        }
    }
    source->skinnedPlacement.base.quat[3]=1.0f;
    source->skinnedPlacement.scale=1.0f;
    source->cameraView=cameraView;
    const int debugShader=Dvar_GetInt(r_debugShader);
    memcpy(source->input.consts[CONST_SRC_CODE_DEBUG_BUMPMAP],s_debugShaderConsts[debugShader],16);
    ++source->constVersions[CONST_SRC_CODE_DEBUG_BUMPMAP];
    memset(source->input.consts[CONST_SRC_CODE_DEBUG_PERFORMANCE],0,16);
    ++source->constVersions[CONST_SRC_CODE_DEBUG_PERFORMANCE];
    for(unsigned c=CONST_SRC_CODE_DEBUG_COLOR_OVERRIDE;c<=CONST_SRC_CODE_DEBUG_OCCLUSION_OVERRIDE;++c){
        memset(source->input.consts[c],0,16);
        ++source->constVersions[c];
    }
}

// Original Store MP 1407647D0, ZM 140762310, SP 14060A530.
void R_SetDebugShaderFeatures(GfxCmdBufSourceState *source){
    memcpy(source->input.consts[CONST_SRC_CODE_DEBUG_COLOR_OVERRIDE],s_colorOverrideConsts[Dvar_GetInt(r_colorMap)],16);
    ++source->constVersions[CONST_SRC_CODE_DEBUG_COLOR_OVERRIDE];
    memcpy(source->input.consts[CONST_SRC_CODE_DEBUG_ALPHA_OVERRIDE],s_alphaOverrideConsts[Dvar_GetInt(r_alphaMap)],16);
    ++source->constVersions[CONST_SRC_CODE_DEBUG_ALPHA_OVERRIDE];
    const float normalMap=Dvar_GetFloat(r_normalMap);
    source->input.consts[CONST_SRC_CODE_DEBUG_NORMAL_OVERRIDE][0]=0.0f;
    source->input.consts[CONST_SRC_CODE_DEBUG_NORMAL_OVERRIDE][1]=0.0f;
    source->input.consts[CONST_SRC_CODE_DEBUG_NORMAL_OVERRIDE][2]=0.0f;
    source->input.consts[CONST_SRC_CODE_DEBUG_NORMAL_OVERRIDE][3]=normalMap;
    ++source->constVersions[CONST_SRC_CODE_DEBUG_NORMAL_OVERRIDE];
    memcpy(source->input.consts[CONST_SRC_CODE_DEBUG_SPECULAR_OVERRIDE],s_specularOverrideConsts[Dvar_GetInt(r_specularMap)],16);
    ++source->constVersions[CONST_SRC_CODE_DEBUG_SPECULAR_OVERRIDE];
    memcpy(source->input.consts[CONST_SRC_CODE_DEBUG_GLOSS_OVERRIDE],s_glossOverrideConsts[Dvar_GetInt(r_glossMap)],16);
    ++source->constVersions[CONST_SRC_CODE_DEBUG_GLOSS_OVERRIDE];
    memcpy(source->input.consts[CONST_SRC_CODE_DEBUG_OCCLUSION_OVERRIDE],s_occlusionOverrideConsts[Dvar_GetInt(r_occlusionMap)],16);
    ++source->constVersions[CONST_SRC_CODE_DEBUG_OCCLUSION_OVERRIDE];
}

// Original Store MP 140766CC0, ZM 140764800, SP 14060CA20.
void R_GetViewport(const GfxCmdBufSourceState *source,GfxViewport *outViewport){
    if(source->viewportBehavior==GFX_USE_VIEWPORT_FULL){
        outViewport->x=0;
        outViewport->y=0;
        outViewport->width=source->renderTargetWidth;
        outViewport->height=source->renderTargetHeight;
    } else {
        *outViewport=source->sceneViewport;
    }
    const float scale=Dvar_GetFloat(r_scaleViewport);
    if(source->viewMode!=VIEW_MODE_2D && scale!=1.0f){
        const float w=static_cast<float>(outViewport->width);
        const float h=static_cast<float>(outViewport->height);
        const float diff=scale-1.0f;
        outViewport->x+=static_cast<int>((diff*w)*-0.5f);
        outViewport->y+=static_cast<int>((h*diff)*-0.5f);
        const int scaledW=static_cast<int>(w*scale);
        outViewport->width=scaledW>1?scaledW:1;
        const int scaledH=static_cast<int>(h*scale);
        outViewport->height=scaledH>1?scaledH:1;
    }
}

// Original Store MP 140766DD0, ZM 140764910, SP 14060CBF0.
void R_UpdateViewport(GfxCmdBufSourceState *source,GfxViewport *viewport){
    source->viewportIsDirty=false;
    const float vpW=static_cast<float>(viewport->width);
    const float vpX=static_cast<float>(viewport->x);
    const float rtW=static_cast<float>(source->renderTargetWidth);
    const float vpY=static_cast<float>(viewport->y);
    const float vpH=static_cast<float>(viewport->height);
    const float rtH=static_cast<float>(source->renderTargetHeight);
    const float invRtW=1.0f/rtW;
    const float invRtH=1.0f/rtH;
    source->input.consts[CONST_SRC_CODE_RENDER_TARGET_SIZE][0]=rtW;
    source->input.consts[CONST_SRC_CODE_RENDER_TARGET_SIZE][1]=rtH;
    source->input.consts[CONST_SRC_CODE_RENDER_TARGET_SIZE][2]=invRtW;
    source->input.consts[CONST_SRC_CODE_RENDER_TARGET_SIZE][3]=invRtH;
    ++source->constVersions[CONST_SRC_CODE_RENDER_TARGET_SIZE];
    const float halfScaleX=(vpW*invRtW)*0.5f;
    const float fullScaleY=vpH*invRtH;
    source->input.consts[CONST_SRC_CODE_VIEWPORT_DIMENSIONS][0]=halfScaleX;
    source->input.consts[CONST_SRC_CODE_VIEWPORT_DIMENSIONS][1]=fullScaleY*-0.5f;
    source->input.consts[CONST_SRC_CODE_VIEWPORT_DIMENSIONS][2]=0.0f;
    source->input.consts[CONST_SRC_CODE_VIEWPORT_DIMENSIONS][3]=1.0f;
    ++source->constVersions[CONST_SRC_CODE_VIEWPORT_DIMENSIONS];
    source->input.consts[CONST_SRC_CODE_VIEWPORT_BIAS][0]=(vpX*invRtW)+halfScaleX;
    source->input.consts[CONST_SRC_CODE_VIEWPORT_BIAS][1]=(vpY*invRtH)+(fullScaleY*0.5f);
    source->input.consts[CONST_SRC_CODE_VIEWPORT_BIAS][2]=0.0f;
    source->input.consts[CONST_SRC_CODE_VIEWPORT_BIAS][3]=0.0f;
    ++source->constVersions[CONST_SRC_CODE_VIEWPORT_BIAS];
}

// Original Store MP 140764D30, ZM 140762870, SP 14060AA90 (R_CmdBufSet2D inlined).
void R_Set2D(GfxCmdBufSourceState *source){
    if(source->viewMode==VIEW_MODE_2D) return;
    source->viewMode=VIEW_MODE_2D;
    source->viewportIsDirty=true;
    source->eyeOffset[0]=0.0f;
    source->eyeOffset[1]=0.0f;
    source->eyeOffset[2]=0.0f;
    source->eyeOffset[3]=1.0f;
    GfxViewport viewport;
    R_GetViewport(source,&viewport);
    const float identity[4][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};
    memcpy(&source->viewParms.viewMatrix,identity,sizeof(identity));
    const float invW=1.0f/static_cast<float>(viewport.width);
    const float scaleX=invW+invW;
    const float scaleY=-2.0f/static_cast<float>(viewport.height);
    const float row0[4]={scaleX,0.0f,0.0f,0.0f};
    const float row1[4]={0.0f,scaleY,0.0f,0.0f};
    const float row2[4]={0.0f,0.0f,0.0f,0.0f};
    const float row3[4]={-1.0f,1.0f,0.0f,1.0f};
    memcpy(source->viewParms.projectionMatrix.m[0],row0,16);
    memcpy(source->viewParms.viewProjectionMatrix.m[0],row0,16);
    memcpy(source->viewParms.projectionMatrix.m[1],row1,16);
    memcpy(source->viewParms.viewProjectionMatrix.m[1],row1,16);
    memcpy(source->viewParms.projectionMatrix.m[2],row2,16);
    memcpy(source->viewParms.viewProjectionMatrix.m[2],row2,16);
    memcpy(source->viewParms.projectionMatrix.m[3],row3,16);
    memcpy(source->viewParms.viewProjectionMatrix.m[3],row3,16);
    memset(&source->viewParms.inverseViewProjectionMatrix,0,sizeof(GfxMatrix));
    const unsigned idx[]={0,1,2,4,3,5,7};
    for(unsigned i:idx) ++source->matrixVersions[i];
    source->constVersions[CONST_SRC_FIRST_CODE_MATRIX]=source->matrixVersions[0];
    memcpy(&source->matrices.matrix[0],identity,sizeof(identity));
}

// Original Store MP 140764F20, ZM 140762A60, SP 14060AC80.
void Store_ResetWorldMatrix(GfxCmdBufSourceState *source){
    const unsigned idx[]={0,1,2,4,3,5,7};
    for(unsigned i:idx) ++source->matrixVersions[i];
    source->constVersions[CONST_SRC_FIRST_CODE_MATRIX]=source->matrixVersions[0];
    const float identity[4][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};
    memcpy(&source->matrices.matrix[0],identity,sizeof(identity));
    for(unsigned i=0;i<3;++i) source->matrices.matrix[0].m[3][i]=identity[3][i]-source->eyeOffset[i];
}

// Original Store MP 140764FC0, ZM 140762B00, SP 14060AD20.
void Store_Set3DView(GfxCmdBufSourceState *source){
    if(source->viewMode==VIEW_MODE_3D) return;
    const GfxViewParms *input=source->viewParms3D;
    source->viewMode=VIEW_MODE_3D;
    // Original copies forward in 16-byte units.
    const auto *srcBytes=reinterpret_cast<const unsigned char *>(input);
    auto *dstBytes=reinterpret_cast<unsigned char *>(&source->viewParms);
    for(unsigned i=0;i<sizeof(GfxViewParms);i+=16){
        unsigned char v[16];
        memcpy(v,srcBytes+i,16);
        memcpy(dstBytes+i,v,16);
    }
    // UCOMISS followed by JE treats unordered as equal too.
    const float flag=source->viewParms.origin[3];
    if(flag==0.0f || flag!=flag){
        source->eyeOffset[0]=0.0f;
        source->eyeOffset[1]=0.0f;
        source->eyeOffset[2]=0.0f;
    } else {
        for(unsigned i=0;i<3;++i) source->eyeOffset[i]=source->viewParms.origin[i];
    }
    source->eyeOffset[3]=1.0f;
    Store_ResetWorldMatrix(source);
}

// Original Store MP 140766F00, ZM 140764A40, SP 14060CD20.
void R_SetRenderTarget(const StoreCmdBufContext *context,unsigned char id){
    GfxCmdBufState *s=context->state;
    unsigned char old=s->renderTargetId;
    if(old==id) return;
    auto &target=store_renderTargets[id];
    ID3D11DeviceContext *dev=s->prim.device;
    if(target.image){
        const unsigned count=store_shaderImageSlotCount;
        for(unsigned i=0;i<count;++i){
            if(s->samplerTexture[i]==target.image){
                s->samplerTexture[i]=nullptr;
                void *nullView=nullptr;
                T6_COM_CALL(s->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,void *const *),i,1,&nullView);
            }
        }
    }
    old=s->renderTargetId;
    dev=s->prim.device;
    const auto &previous=store_renderTargets[old];
    const bool colorChanged=previous.colorView!=target.colorView;
    if(colorChanged){
        // The whole target, at the full depth range [0, 1] (reversed: near 1, far 0).
        s->viewport={0,0,static_cast<int>(target.width),static_cast<int>(target.height)};
        s->depthRangeType=GFX_DEPTH_RANGE_FULL;
        s->depthRangeNear=1.0f;
        s->depthRangeFar=0.0f;
    }
    if(colorChanged || previous.depthView!=target.depthView){
        T6_COM_CALL(dev,33,void(WINAPI *)(ID3D11DeviceContext *,unsigned,void *const *,void *),1,&target.colorView,target.depthView);
        const float vp[]={static_cast<float>(s->viewport.x),static_cast<float>(s->viewport.y),static_cast<float>(s->viewport.width),static_cast<float>(s->viewport.height),s->depthRangeFar,s->depthRangeNear};
        T6_COM_CALL(dev,44,void(WINAPI *)(ID3D11DeviceContext *,unsigned,const float *),1,vp);
    }
    s->renderTargetId=id;
    context->source->viewMode=VIEW_MODE_NONE;
    context->source->viewportIsDirty=true;
}

// Original Store MP 1407670F0, ZM 140764C30, SP 14060CF10.
void Store_ClearScreen(GfxCmdBufState *state,unsigned char mask,const float *color,float depth,unsigned char stencil){
    const auto id=state->renderTargetId;
    ID3D11DeviceContext *dev=state->prim.device;
    if(store_renderTargets[id].colorView && (mask&4))
        T6_COM_CALL(dev,50,void(WINAPI *)(ID3D11DeviceContext *,void *,const float *),store_renderTargets[id].colorView,color);
    if(mask&3)
        T6_COM_CALL(dev,53,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned,float,unsigned char),store_renderTargets[state->renderTargetId].depthView,mask&3,depth,stencil);
}

// Original Store MP 1407230B0, ZM 140720C60, SP 1405AC5A0.
int R_UpdateCodeConstantFromVec4(GfxCmdBufSourceState *source,unsigned int constant,const float *value){
    float *dst=source->input.consts[constant];
    if(dst[0]==value[0] && dst[1]==value[1] && dst[2]==value[2] && dst[3]==value[3])
        return 0;
    dst[0]=value[0];
    dst[1]=value[1];
    dst[2]=value[2];
    dst[3]=value[3];
    ++source->constVersions[constant];
    return 1;
}

// Original Store MP 140766BC0, ZM 140764700, SP 14060C920.
void R_TextureOverride(const GfxBackEndData *__restrict data,const StoreCmdBufContext *context,unsigned int modelIndex,int textureOverride){
    if(textureOverride<0) return;
    GfxCmdBufState *state=context->state;
    const unsigned short modelMask=static_cast<unsigned short>(1u<<(modelIndex&0x1fu));
    const Material *material=state->material;
    const GfxTextureOverride *overrides=GfxBackEndData_textureOverrides(data);
    while(textureOverride>=0){
        const GfxTextureOverride &ovr=overrides[textureOverride];
        if((ovr.mat==nullptr || ovr.mat==material) && (ovr.dobjModelMask&modelMask)!=0){
            if(ovr.type==0){
                for(unsigned i=0;i<16;++i){
                    if(state->samplerTexture[i]==ovr.image.img1){
                        GfxImage *replacement=const_cast<GfxImage *>(ovr.image.img2);
                        state->samplerTexture[i]=replacement;
                        // PSSetShaderResources (slot 8) receives GfxImage* directly (its first qword is the SRV).
                        T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,GfxImage *),
                                    i,1u,replacement);
                    }
                }
            } else if(ovr.type==2){
                R_UpdateCodeConstantFromVec4(context->source,ovr.shaderConst.constIdx,ovr.shaderConst.value);
            }
        }
        textureOverride=ovr.prev;
    }
}

// Original Store MP 1407650C0, ZM 140762C00, SP 14060AE20.
void R_BeginView(GfxCmdBufSourceState *source,const GfxSceneDef *sceneDef,const GfxViewParms *viewParms){
    source->sceneDef=*sceneDef;
    source->viewParms3D=viewParms;
    source->skinnedPlacement.base.origin[0]=sceneDef->viewOffset[0];
    source->skinnedPlacement.base.origin[1]=sceneDef->viewOffset[1];
    source->skinnedPlacement.base.origin[2]=sceneDef->viewOffset[2];
    source->viewMode=VIEW_MODE_NONE;
    Store_Set3DView(source);
    source->materialTime=0.0f;
    source->destructibleBurnAmount=0.0f;
    const float t=source->sceneDef.floatTime;
    const float frac=t-floorf(t);
    const float angle=frac*6.2831854820251465f;
    source->input.consts[CONST_SRC_CODE_GAMETIME][0]=sinf(angle);
    source->input.consts[CONST_SRC_CODE_GAMETIME][1]=cosf(angle);
    source->input.consts[CONST_SRC_CODE_GAMETIME][2]=frac;
    source->input.consts[CONST_SRC_CODE_GAMETIME][3]=t;
    ++source->constVersions[CONST_SRC_CODE_GAMETIME];
}

// Original Store MP 1407651B0, ZM 140762CF0, SP 14060AF10.
void R_DeriveWorldViewMatrix(GfxCmdBufSourceState *source){
    GfxMatrix world=source->matrices.matrix[0];
    world.m[3][0]+=source->eyeOffset[0];
    world.m[3][1]+=source->eyeOffset[1];
    world.m[3][2]+=source->eyeOffset[2];
    Store_Mat4Mul(world.m,source->viewParms.viewMatrix.m,source->matrices.matrix[12].m);
    source->constVersions[CONST_SRC_CODE_WORLD_VIEW_MATRIX]=source->matrixVersions[3];
}

// Original Store MP 1407653C0, ZM 140762F00, SP 14060B120.
void R_DeriveProjectionMatrix(GfxCmdBufSourceState *source){
    GfxMatrix *proj=&source->matrices.matrix[8];
    *proj=source->viewParms.projectionMatrix;
    if(source->depthHackFlags==0x40000000u)
        proj->m[3][2]=source->viewParms.depthHackNearClip;
    const float m23=proj->m[2][3];
    if(m23!=0.0f && m23!=1.0f){
        const float inv=1.0f/m23;
        for(int r=0;r<4;++r)
            for(int c=0;c<4;++c)
                proj->m[r][c]*=inv;
    }
    source->constVersions[CONST_SRC_CODE_PROJECTION_MATRIX]=source->matrixVersions[2];
}

// Original Store MP 140765580, ZM 1407630C0, SP 14060B2E0.
void R_DeriveViewProjectionMatrix(GfxCmdBufSourceState *source){
    GfxMatrix *vp=&source->matrices.matrix[16];
    if(source->depthHackFlags==0x40000000u){
        if(source->constVersions[CONST_SRC_CODE_PROJECTION_MATRIX]!=source->matrixVersions[2])
            R_DeriveProjectionMatrix(source);
        Store_Mat4Mul(source->viewParms.viewMatrix.m,source->matrices.matrix[8].m,vp->m);
    } else {
        *vp=source->viewParms.viewProjectionMatrix;
    }
    float row3[4];
    Store_Vec4MulMat4(source->eyeOffset,vp->m,row3);
    for(int c=0;c<4;++c) vp->m[3][c]=row3[c];
    source->constVersions[CONST_SRC_CODE_VIEW_PROJECTION_MATRIX]=source->matrixVersions[4];
}

// Original Store MP 1407657C0, ZM 140763300, SP 14060B520.
void R_DeriveWorldViewProjectionMatrix(GfxCmdBufSourceState *source){
    GfxMatrix world=source->matrices.matrix[0];
    if(source->depthHackFlags==0x40000000u){
        if(source->constVersions[CONST_SRC_CODE_VIEW_PROJECTION_MATRIX]!=source->matrixVersions[4])
            R_DeriveViewProjectionMatrix(source);
        Store_Mat4Mul(world.m,source->matrices.matrix[16].m,source->matrices.matrix[20].m);
    } else {
        world.m[3][0]+=source->eyeOffset[0];
        world.m[3][1]+=source->eyeOffset[1];
        world.m[3][2]+=source->eyeOffset[2];
        Store_Mat4Mul(world.m,source->viewParms.viewProjectionMatrix.m,source->matrices.matrix[20].m);
    }
    source->constVersions[CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX]=source->matrixVersions[5];
}

// Original Store MP 140765B50, ZM 140763690, SP 14060B8B0.
void R_GenerateWorldOutdoorLookupMatrix(GfxCmdBufSourceState *source,GfxMatrix *outMatrix){
    const float away=-Dvar_GetFloat(store_r_outdoorAwayBias);
    const float down=Dvar_GetFloat(store_r_outdoorDownBias);
    const float (*invView)[4]=reinterpret_cast<const float (*)[4]>(R_GetCodeMatrix(source,CONST_SRC_CODE_VIEW_MATRIX+1,0));
    const float localDir[4]={0.0f,0.0f,away,0.0f};
    float worldDir[4];
    Store_Vec4MulMat4(localDir,invView,worldDir);
    worldDir[2]+=down;
    float offset[4];
    Store_Vec4MulMat4(worldDir,gfxDrawConsts.outdoorLookupMatrix,offset);
    GfxMatrix world=source->matrices.matrix[0];
    world.m[3][0]+=source->eyeOffset[0];
    world.m[3][1]+=source->eyeOffset[1];
    world.m[3][2]+=source->eyeOffset[2];
    Store_Mat4Mul(world.m,gfxDrawConsts.outdoorLookupMatrix,outMatrix->m);
    for(int c=0;c<4;++c) outMatrix->m[3][c]+=offset[c];
    source->constVersions[CONST_SRC_CODE_WORLD_OUTDOOR_LOOKUP_MATRIX]=source->matrixVersions[7];
}

// Original Store MP 140765F10, ZM 140763A50, SP 14060BC70.
void R_DeriveCodeMatrix(GfxCmdBufSourceState *source,unsigned int *activeMatrix,unsigned int baseIndex){
    switch(baseIndex){
        case 4:{
            GfxMatrix *view=&source->matrices.matrix[4];
            *view=source->viewParms.viewMatrix;
            float row3[4];
            Store_Vec4MulMat4(source->eyeOffset,view->m,row3);
            for(int c=0;c<4;++c) view->m[3][c]=row3[c];
            source->constVersions[CONST_SRC_CODE_VIEW_MATRIX]=source->matrixVersions[1];
            break;
        }
        case 8: R_DeriveProjectionMatrix(source); break;
        case 12: R_DeriveWorldViewMatrix(source); break;
        case 16: R_DeriveViewProjectionMatrix(source); break;
        case 20: R_DeriveWorldViewProjectionMatrix(source); break;
        case 24:{
            GfxMatrix *shadow=&source->matrices.matrix[24];
            *shadow=source->shadowLookupMatrix;
            float row3[4];
            Store_Vec4MulMat4(source->eyeOffset,shadow->m,row3);
            for(int c=0;c<4;++c) shadow->m[3][c]=row3[c];
            source->constVersions[CONST_SRC_CODE_SHADOW_LOOKUP_MATRIX]=source->matrixVersions[6];
            break;
        }
        case 28:
            R_GenerateWorldOutdoorLookupMatrix(source,reinterpret_cast<GfxMatrix *>(activeMatrix)+28);
            break;
        default: break;
    }
}

// Original Store MP 1407660F0, ZM 140763C30, SP 14060BE50.
const float *R_GetCodeMatrix(GfxCmdBufSourceState *source,unsigned int sourceIndex,unsigned int firstRow){
    const unsigned matrixIndex=sourceIndex-CONST_SRC_FIRST_CODE_MATRIX;
    const unsigned short version=source->matrixVersions[matrixIndex>>2];
    if(source->constVersions[sourceIndex]!=version){
        const unsigned baseIndex=matrixIndex&~3u;
        if(source->constVersions[CONST_SRC_FIRST_CODE_MATRIX+baseIndex]!=version)
            R_DeriveCodeMatrix(source,reinterpret_cast<unsigned int *>(source),baseIndex);
        if(matrixIndex!=baseIndex){
            source->constVersions[sourceIndex]=version;
            if(source->constVersions[CONST_SRC_FIRST_CODE_MATRIX+(matrixIndex^2u)]==version){
                Store_Transpose44(source->matrices.matrix[matrixIndex^2u].m,source->matrices.matrix[matrixIndex].m);
            } else {
                const unsigned invIndex=matrixIndex^1u;
                if(source->constVersions[CONST_SRC_FIRST_CODE_MATRIX+invIndex]!=version){
                    Store_Transpose44(source->matrices.matrix[baseIndex].m,source->matrices.matrix[invIndex].m);
                    source->constVersions[CONST_SRC_FIRST_CODE_MATRIX+invIndex]=version;
                }
                Store_MatrixInverse44(source->matrices.matrix[invIndex].m,source->matrices.matrix[matrixIndex].m);
            }
        }
    }
    return source->matrices.matrix[matrixIndex].m[firstRow];
}

// Original Store MP 1407671A0, ZM 140764CE0, SP 14060CFC0.
void R_DrawCall(StoreDrawCallCallback callback,const void *userData,GfxCmdBufSourceState *source,const GfxViewInfo *viewInfo,const GfxViewParms *viewParms,const GfxCmdBuf *cmdBuf){
    R_BeginView(source,&viewInfo->sceneDef,viewParms);
    GfxCmdBufState state;
    state.prim.device=cmdBuf->device;
    R_InitCmdBufState(&state,source->input.data);
    source->input.codeImages[33]=store_shadowmapSun;
    if(store_shadowmapSpot) source->input.codeImages[34]=store_shadowmapSpot;
    const StoreCmdBufContext context{source,&state};
    callback(userData,&context,viewInfo);
    R_ShutdownCmdBufState(&state);
}
#endif
