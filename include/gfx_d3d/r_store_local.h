#pragma once
// The Store renderer's shared private declarations: the exe globals, dvars and functions its gfx_d3d files use,
// and the small helpers the Store build inlined into several of them. Each src/gfx_d3d/*_store.cpp includes this.
#ifdef T6_STORE
#if defined(__GNUC__)
// Not every file uses every helper and table.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#endif
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/win_common.h"
#include <math.h>
#include <string.h>

extern "C" int alwaysfails;  // universal/assertive.cpp: always 0; the engine's D3D calls loop do { } while (alwaysfails)
extern const dvar_t *store_imageCreateDvar;
extern const dvar_t *sm_polygonOffsetBias;
extern const dvar_t *sm_polygonOffsetScale;
extern const dvar_t *r_texFilterQuality;
extern GfxStateBits *varGfxStateBits;
extern ID3D11SamplerState *s_samplerStates[256];
extern GfxWorldDraw *g_worldDraw;
union __m128 {
    float m128_f32[4];
    unsigned int m128_u32[4];
};
extern const __m128 g_keepXYZ;
extern GfxScaledPlacement s_manualObjectPlacement;
extern GfxModelLightGlob modelLightGlob;
unsigned int R_CalcReflectionProbeIndex(const vec3_t &origin);
unsigned int R_AllocModelLighting(const vec3_t &lightingOrigin, float lightingOriginToleranceSq, bool useHeroLighting,
                                  unsigned short *cachedLightingHandle, GfxLightingInfo *lightingInfoOut);
unsigned int R_GetLightingAtPoint(const GfxLightGrid *grid, const vec3_t &samplePos, unsigned short dest,
                                  float *destVis, GfxLightingSH *destSH, GfxModelLightExtrapolation extrapolateBehavior,
                                  bool useHeroLighting);
extern GfxSmodelLightGlob smodelLightGlob;
extern "C" {
extern StoreRenderTarget store_renderTargets[72];
extern unsigned store_shaderImageSlotCount;
extern volatile int store_totalExternalBytes;
extern const char *store_codeImageNames[55];
extern GfxImage *store_grayImage;
extern GfxWorld *store_world;

// The server PDB's r_global_permanent_t (rgp, gfx_d3d/r_init.cpp) in the Store's x64 layout. The field order and
// names are the server's; every built-in material slot of the Store's table (1409186F0) lands on the field of its
// name. Three differences: sortedMaterials is longer, the server's lightmapIntensityImages[31] are not there, and
// zombieDarknessMaterial is added. The three images after blackImage are placed by the server's order and not
// checked yet (store_grayImage, named from its use, is the slot this layout calls blankImage): R_InitImages, inside
// 14071E6E0, will settle them. Older code still names single slots store_*; they are these fields.
struct FontIcon;
struct SavedScreenParams {
    float s0;
    float t0;
    float ds;
    float dt;
    int isSet;
};
struct r_global_permap_assets_t {
    Material *flameThrowerFXMaterial;
    Material *electrifiedFXMaterial;
    Material *transportedFXMaterial;
    Material *waterSheetingFXMaterial;
};
struct r_global_permanent_t {
    Material *sortedMaterials[4992];  // the server has 4352; 4992 is the distance to needSortMaterials, not a checked bound
    bool needSortMaterials;  // an int in the server; the Store writes one byte (R_SetWorldPtr_FastFile)
    unsigned char pad_9c01[3];  // the byte at 9c01 is cleared by the world's remove handler (MP 140211210)
    int materialCount;
    GfxImage *whiteImage;
    GfxImage *blackImage;
    GfxImage *blankImage;
    GfxImage *grayImage;
    GfxImage *linearGrayImage;
    GfxImage *identityNormalMapImage;
    GfxImage *whiteTransparentImage;
    GfxImage *blackTransparentImage;
    GfxImage *outdoorImage;
    GfxImage *heatMapImage;
    GfxImage *qrcodeImage[12];
    GfxLightDef *dlightDef;
    GfxLightDef *flashLightDef;
    Material *defaultMaterial;
    Material *whiteMaterial;
    Material *additiveMaterial;
    Material *additiveMaterialNoDepth;
    Material *pointMaterial;
    Material *lineMaterial;
    Material *lineMaterialNoDepth;
    Material *blendMaterial;
    Material *blendMaterialNoDepth;
    Material *whiteDebugExteriorMaterial;
    Material *whiteDepthInteriorMaterial;
    Material *clearAlphaMaterial;
    Material *clearAlphaStencilMaterial;
    Material *setAlphaMaterial;
    Material *shadowClearMaterial;
    Material *shadowCasterMaterial;
    Material *shadowOverlayMaterial;
    Material *depthPrepassMaterial;
    Material *glareBlindMaterial;
    Material *lightCoronaMaterial;
    Material *stencilShadowMaterial;
    Material *stencilDisplayMaterial;
    Material *floatZDisplayMaterial;
    Material *resolveFloatZ1;
    Material *resolveFloatZ2;
    Material *resolveFloatZ4;
    Material *resolveFloatZ8;
    Material *resolveFloatZ16;
    Material *fxaaMaterial;
    Material *ssaoMaterial;
    Material *ssaoApplyMaterial;
    Material *ssaoBlurMaterial;
    Material *ssaoMinifyMaterial;
    Material *ssaoReconstructMaterial;
    Material *colorChannelMixerMaterial;
    Material *frameColorDebugMaterial;
    Material *frameAlphaDebugMaterial;
    GfxImage *rawImage;
    GfxWorld *world;
    Material *feedbackReplaceMaterial;
    Material *feedbackBlendMaterial;
    Material *feedbackFilmBlendMaterial;
    Material *dofDownsampleMaterial;
    Material *dofNearCocMaterial;
    Material *smallBlurMaterial;
    Material *postFxDofMaterial;
    Material *postFxDofMaterial2;
    Material *postFxDofColorMaterial;
    Material *dofHqDownsample;
    Material *dofHqBlurMask;
    Material *dofHqBlur;
    Material *dofHqFinal;
    Material *dofHqFinalExtra;
    Material *zombieDarknessMaterial;  // Store only (the built-in "zombie_darkness"); the field name is made up
    Material *redactMaterial1;
    Material *redactMaterial2;
    Material *redactMaterial3;
    Material *waterDropletMaterial;
    Material *reviveFXMaterial;
    Material *postFxColorMaterial;
    Material *postFxMaterial;
    Material *poisonFXMaterial;
    Material *anaglyphFXMaterial;
    Material *symmetricFilterMaterial[8];
    Material *shellShockBlurredMaterial;
    Material *shellShockFlashedMaterial;
    Material *ropeMaterial;
    Material *logoMaterial;
    int savedScreenTimes[4];
    SavedScreenParams savedScreenParams[4];
    Material *resampleFinal;
    Material *resampleHDR;
    Material *resampleCubicFinal;
    Material *resampleCubicFinalLeft;
    Material *resampleCubicFinalRight;
    Material *resampleShift;
    Material *resampleMatrix;
    Material *bloomDownsample;
    Material *bloomDownsampleHQ;
    Material *bloomDownsampleConvolution;
    Material *bloomDownsampleConvolutionHQ;
    Material *bloomRemap;
    Material *bloomBlurX;
    Material *bloomBlurY;
    Material *bloomCombineHiLo;
    Material *bloomApply;
    Material *bloomApplyHQ;
    Material *bloomApplyNull;
    Material *bloomApplyThermal;
    Material *debugZbuffer;
    Material *createLut2d;
    Material *createLut2dv;
    Material *applyLut3d;
    Material *dummyMaterial;
    Material *compositeResult;
    Material *infraredWhite;
    Material *sonarMaterial;
    Material *sonarAttachmentMaterial;
    Material *hudOutlineMaterial[3];
    Material *predatorMaterial;
    r_global_permap_assets_t permapAssets;
    FontIcon *fontIconHandle[4];
    int fontIconFilesCount;
};
static_assert(offsetof(r_global_permanent_t,sortedMaterials)==0x0&&offsetof(r_global_permanent_t,needSortMaterials)==0x9c00&&offsetof(r_global_permanent_t,whiteImage)==0x9c08&&offsetof(r_global_permanent_t,identityNormalMapImage)==0x9c30&&offsetof(r_global_permanent_t,defaultMaterial)==0x9cc8&&offsetof(r_global_permanent_t,fxaaMaterial)==0x9da8&&offsetof(r_global_permanent_t,world)==0x9df8,"Store r_global_permanent_t");
static_assert(offsetof(r_global_permanent_t,feedbackReplaceMaterial)==0x9e00&&offsetof(r_global_permanent_t,zombieDarknessMaterial)==0x9e70&&offsetof(r_global_permanent_t,savedScreenTimes)==0x9f20&&offsetof(r_global_permanent_t,savedScreenParams)==0x9f30&&offsetof(r_global_permanent_t,resampleFinal)==0x9f80&&offsetof(r_global_permanent_t,createLut2dv)==0xa028&&offsetof(r_global_permanent_t,permapAssets)==0xa080&&sizeof(r_global_permanent_t)==0xa0c8,"Store r_global_permanent_t");
extern r_global_permanent_t rgp;  // 14282E600
extern GfxDrawConsts gfxDrawConsts;
extern ID3D11Buffer *store_particleCloudVertexBuffer;
extern ID3D11Buffer *store_particleCloudIndexBuffer;
extern Material *store_sortedMaterials[4352];
}

// The server PDB's AddonMapEnts (a map pack's extra entities and brush models; g_addonMapEnts, qcommon/cm_load.cpp)
// in the Store's x64 layout.
struct AddonMapEnts {
    const char *name;
    char *entityString;
    int numEntityChars;
    unsigned char pad_14[0x4];
    unsigned char trigger[0x30];  // MapTriggers
    void *info;  // ClipInfo
    unsigned int numSubModels;
    unsigned char pad_54[0x4];
    void *cmodels;  // cmodel_t
    GfxBrushModel *models;
};
static_assert(offsetof(AddonMapEnts,trigger)==0x18&&offsetof(AddonMapEnts,numSubModels)==0x50&&offsetof(AddonMapEnts,models)==0x60&&sizeof(AddonMapEnts)==0x68,"Store AddonMapEnts");
extern AddonMapEnts *g_addonMapEnts;  // 141EF8620

extern const dvar_t *r_swrk_override_characterDissolveColor;
extern GfxCmdBufSourceState gfxCmdBufSourceState;
extern GfxCmdBufState gfxCmdBufState;
extern materialCommands_t tess;
extern const StoreCmdBufContext gfxCmdBufContext;
extern const GfxViewParms g_identityViewParms;
extern const CustomCodeConstantMapping g_customVertexCodeConstMapping[37];
extern const CustomCodeConstantMapping g_customPixelCodeConstMapping[41];
extern unsigned int (*const rb_tessTable[16])(const GfxDrawSurfListArgs *);
extern StoreStateTree s_blendStates;
extern StoreStateTree s_depthStencilStates;
extern "C" {
extern Material *store_resolveFloatZ1;
extern Material *store_resolveFloatZ2;
extern Material *store_resolveFloatZ4;
extern Material *store_resolveFloatZ8;
extern Material *store_resolveFloatZ16;
extern Material *store_compositeResult;
extern Material *store_whiteMaterial;
extern Material *store_pointMaterial;
extern Material *store_lineMaterialNoDepth;

void *XCurlInsertNode(void *tree,const void *pos,void *node);
[[noreturn]] void HttpThrowTreeSize();
__m128 __libm_sse2_sincosf_(float angle);
}

namespace {
const unsigned s_cullTable[4]={1,1,3,2};
const unsigned s_blendTable[16]={0,1,2,3,4,5,6,7,8,9,10,0,1,1,3,2};
const unsigned s_blendOpTable[8]={1,1,2,3,4,5,0,0};
const unsigned s_depthTestTable[4]={8,5,3,7};
const unsigned s_stencilOpTable[8]={1,2,3,4,5,6,7,8};
const unsigned s_stencilFuncTable[8]={1,2,3,4,5,6,7,8};
const unsigned s_constantBufferSize[4]={0x990,0x410,0x200,0xc0};
// D3D11_FILTER per r_texFilterQuality (rows of 12), sampler filter (samplerState & 7) and mip filter (bit 4).
const unsigned s_samplerFilterTable[36]={
    0x00,0x01,0x00,0x01,0x14,0x14,0x14,0x14,0x14,0x14,0x95,0x95,
    0x00,0x01,0x00,0x01,0x14,0x15,0x55,0x55,0x55,0x55,0x95,0x95,
    0x00,0x01,0x00,0x01,0x15,0x15,0x55,0x55,0x55,0x55,0x95,0x95
};
const unsigned s_samplerAddressTable[2]={1,3};   // WRAP, CLAMP
const unsigned DXGI_FORMAT_R16_UINT=57;
const unsigned D3D11_RTV_DIMENSION_TEXTURE2DMS=6;

struct StreamDestInfo {
    const char *semanticName;
    unsigned char semanticIndex;
    unsigned char pad[7];
};
const StreamDestInfo s_streamDestInfo[16]={
    {"POSITION",0,{}},
    {"NORMAL",0,{}},
    {"COLOR",0,{}},
    {"COLOR",1,{}},
    {"DEPTH",0,{}},
    {"TEXCOORD",0,{}},
    {"TEXCOORD",1,{}},
    {"TEXCOORD",2,{}},
    {"TEXCOORD",3,{}},
    {"TEXCOORD",4,{}},
    {"TEXCOORD",5,{}},
    {"TEXCOORD",6,{}},
    {"TEXCOORD",7,{}},
    {"TEXCOORD",8,{}},
    {"TEXCOORD",9,{}},
    {"TEXCOORD",10,{}}
};

// 20 vertex declaration types x 11 source slots x 3 bytes (InputSlot, AlignedByteOffset, DXGI_FORMAT).
const unsigned char s_streamSourceInfo[20][33]={
    {0,0,2, 0,16,28, 0,20,16, 0,28,24, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 2,0,28,  255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,16, 0,28,24, 0,32,24, 0,36,16, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,34,  255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,34,  255,0,0, 1,4,28,  255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  255,0,0, 1,8,28,  255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  255,0,0, 1,8,28,  1,12,28, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,34,  255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,34,  1,12,28, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,34,  1,12,28, 1,16,28, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,10,  255,0,0, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,10,  1,16,28, 255,0,0, 255,0,0},
    {0,0,2, 0,16,28, 0,20,34, 0,24,24, 0,28,24, 0,32,35, 1,0,10,  1,8,10,  1,16,28, 1,20,28, 255,0,0},
    {0,0,2, 255,0,0, 0,12,16, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,13,255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,6, 0,12,28, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0},
    {0,0,6, 255,0,0, 0,12,34, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0, 255,0,0}
};
const unsigned char s_vertexDataStride0[20]={0,0,0,44,36,36,36,36,36,36,36,36,36,36,36,36,0,0,0,0};
const unsigned char s_vertexDataStride1[20]={0,0,0,0,0,4,8,8,12,16,12,16,20,16,20,24,0,0,0,0};

enum MaterialArgumentType : unsigned short {
    MTL_ARG_MATERIAL_VERTEX_CONST = 0,
    MTL_ARG_LITERAL_VERTEX_CONST = 1,
    MTL_ARG_MATERIAL_PIXEL_SAMPLER = 2,
    MTL_ARG_CODE_VERTEX_CONST = 3,
    MTL_ARG_CODE_PIXEL_SAMPLER = 4,
    MTL_ARG_CODE_PIXEL_CONST = 5,
    MTL_ARG_MATERIAL_PIXEL_CONST = 6,
    MTL_ARG_LITERAL_PIXEL_CONST = 7
};

const unsigned CONST_SRC_FIRST_CODE_MATRIX=211;
struct RenderTargetViewDesc {unsigned Format,ViewDimension,unused[4];};

// Map, in the engine's D3D call loop: do { } while (alwaysfails), which runs once (alwaysfails is always 0).
HRESULT MapBuffer(ID3D11Buffer *buffer,unsigned mapType,D3D11_MAPPED_SUBRESOURCE *mapped) {
    HRESULT hr;
    do {
        hr=T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned,unsigned,unsigned,D3D11_MAPPED_SUBRESOURCE *),
                       buffer,0u,mapType,0u,mapped);
    } while(alwaysfails);
    return hr;
}

// Inlined R_SetSampler: binds GfxImage* to PSSetShaderResources (slot 8) and updates sampler state via R_HW_ForceSamplerState.
void BindSampler(GfxCmdBufState *state,unsigned textureIndex,unsigned samplerIndex,unsigned char samplerState,GfxImage *image) {
    if(state->samplerTexture[textureIndex]!=image) {
        state->samplerTexture[textureIndex]=image;
        T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,GfxImage *),
                    textureIndex,1u,image);
    }
    if(state->refSamplerState[samplerIndex]!=samplerState) {
        state->refSamplerState[samplerIndex]=samplerState;
        const unsigned fullState=samplerState;
        if(state->samplerState[samplerIndex]!=fullState) {
            R_HW_ForceSamplerState(state->prim.device,samplerIndex,fullState);
            state->samplerState[samplerIndex]=fullState;
        }
    }
}

void TextureFromCodeError(const GfxCmdBufState *state,unsigned codeSampler) {
    const char *codeName=store_codeImageNames[codeSampler];
    Com_Error(ERR_DROP,"Code texture %u '%s' isn't valid. Material='%s', tech='%s', techType=%d\n",
              codeSampler,codeName?codeName:"noname",state->material->name,state->technique->name,
              static_cast<int>(state->techType));
}
}

namespace {
// Clears streams first..2 and returns the dirty interval, as R_ClearStreamSource does for each.
void ClearStreams(GfxCmdBufPrimState *state,int from,int &first,int &last) {
    for(int i=from;i<3;++i) {
        if(state->streams.vbs[i]!=nullptr || state->streams.offsets[i]!=0 || state->streams.strides[i]!=0) {
            state->streams.vbs[i]=nullptr;
            state->streams.offsets[i]=0;
            state->streams.strides[i]=0;
            if(first<0) first=i;
            last=i;
        }
    }
}
// R_FlushStreamSources: one IASetVertexBuffers (slot 18) for the dirty interval.
void FlushStreams(GfxCmdBufPrimState *state,int first,int last) {
    if(first<0) return;
    T6_COM_CALL(state->device,18,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,ID3D11Buffer *const *,const unsigned *,const unsigned *),
                static_cast<unsigned>(first),static_cast<unsigned>(last-first+1),
                &state->streams.vbs[first],&state->streams.strides[first],&state->streams.offsets[first]);
}
}

namespace {
static unsigned int Store_FloatBits(float f)
{
    unsigned int bits;
    memcpy(&bits,&f,sizeof(bits));
    return bits;
}

static float Store_MaskFloat(float f,unsigned int mask)
{
    unsigned int bits=Store_FloatBits(f)&mask;
    float out;
    memcpy(&out,&bits,sizeof(out));
    return out;
}

static void Store_SetModelPieceWorldMatrix(const GfxScaledPlacement &placement,const float eyeOff[4],GfxCmdBufSourceState *source)
{
    const float x=placement.base.quat[0];
    const float y=placement.base.quat[1];
    const float z=placement.base.quat[2];
    const float w=placement.base.quat[3];
    const float x2=x+x;
    const float y2=y+y;
    const float z2=z+z;
    const float xx=x2*x;
    const float yy=y2*y;
    const float zz=z2*z;
    const float zx=z2*x;
    const float yx=y2*x;
    const float yz=y2*z;
    const float yw=y2*w;
    const float zw=z2*w;
    const float xw=x2*w;
    const float s=placement.scale;
    const float r0[4]={((1.0f-yy)-zz)*s,(zw+yx)*s,(zx-yw)*s,0.0f};
    const float r1[4]={(yx-zw)*s,((1.0f-xx)-zz)*s,(xw+yz)*s,0.0f};
    const float r2[4]={(yw+zx)*s,(yz-xw)*s,((1.0f-xx)-yy)*s,0.0f};
    const float r3[4]={
        Store_MaskFloat(placement.base.origin[0],g_keepXYZ.m128_u32[0])-eyeOff[0],
        Store_MaskFloat(placement.base.origin[1],g_keepXYZ.m128_u32[1])-eyeOff[1],
        Store_MaskFloat(placement.base.origin[2],g_keepXYZ.m128_u32[2])-eyeOff[2],
        Store_MaskFloat(placement.scale,g_keepXYZ.m128_u32[3])-eyeOff[3]
    };
    ++source->matrixVersions[0];
    ++source->matrixVersions[3];
    ++source->matrixVersions[5];
    ++source->matrixVersions[7];
    source->constVersions[211]=source->matrixVersions[0];
    for(unsigned row=0;row<4;++row){
        void *dst=reinterpret_cast<void *>(reinterpret_cast<size_t>(&source->matrices.matrix[0].m[row][0])&~static_cast<size_t>(0xfu));
        const float *src=(row==0)?r0:(row==1)?r1:(row==2)?r2:r3;
        memcpy(dst,src,16);
    }
}
}

namespace {
static void Store_SetPassVertexShaderStableArgs(const StoreCmdBufContext *context)
{
    const MaterialPass *pass=context->state->pass;
    if(pass->stableArgCount==0)
        return;
    unsigned int count=pass->stableArgCount;
    const MaterialShaderArgument *arg=pass->args+pass->perPrimArgCount+pass->perObjArgCount;
    while(arg->type<MTL_ARG_CODE_VERTEX_CONST){
        ++arg;
        if(--count==0) return;
    }
    while(arg->type==MTL_ARG_CODE_VERTEX_CONST){
        const StoreCmdBufContext localCtx=*context;
        R_SetVertexShaderConstantFromCode(&localCtx,arg);
        ++arg;
        if(--count==0) return;
    }
}

static void Store_SetPassPrimVertexShaderArgs(const StoreCmdBufContext *context)
{
    const MaterialPass *pass=context->state->pass;
    if(pass->perPrimArgCount==0)
        return;
    unsigned int count=pass->perPrimArgCount;
    const MaterialShaderArgument *arg=pass->args;
    while(arg->type==MTL_ARG_CODE_VERTEX_CONST){
        const StoreCmdBufContext localCtx=*context;
        R_SetVertexShaderConstantFromCode(&localCtx,arg);
        ++arg;
        if(--count==0) return;
    }
}

static void Store_SetDepthHackFlags(GfxCmdBufSourceState *source,unsigned int depthHackFlags)
{
    if(source->depthHackFlags==depthHackFlags)
        return;
    ++source->matrixVersions[2];
    ++source->matrixVersions[4];
    ++source->matrixVersions[5];
    source->input.consts[66][3]=-source->input.consts[66][3];
    ++source->constVersions[66];
    source->depthHackFlags=depthHackFlags;
}
}

namespace {
const unsigned char s_renderTargetBehavior[72]={
    1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
};

struct D3D11ViewportLocal {
    float TopLeftX;
    float TopLeftY;
    float Width;
    float Height;
    float MinDepth;
    float MaxDepth;
};

struct D3D11RectLocal {
    int left;
    int top;
    int right;
    int bottom;
};

void Store_FlushViewportToHardware(GfxCmdBufSourceState *source,GfxCmdBufState *state){
    GfxViewport viewport;
    R_GetViewport(source,&viewport);
    if(viewport.x!=state->viewport.x || viewport.y!=state->viewport.y || viewport.width!=state->viewport.width || viewport.height!=state->viewport.height){
        state->viewport=viewport;
        D3D11ViewportLocal vp;
        vp.TopLeftX=static_cast<float>(viewport.x);
        vp.TopLeftY=static_cast<float>(viewport.y);
        vp.Width=static_cast<float>(viewport.width);
        vp.Height=static_cast<float>(viewport.height);
        vp.MinDepth=state->depthRangeFar;
        vp.MaxDepth=state->depthRangeNear;
        ID3D11DeviceContext *dev=state->prim.device;
        T6_COM_CALL(dev,44,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,const D3D11ViewportLocal *),1u,&vp);
    }
    R_UpdateViewport(source,&viewport);
}

void Store_CopyCustomCodeConstants(const StoreCmdBufContext *context){
    GfxCmdBufSourceState *source=context->source;
    GfxCmdBufState *state=context->state;
    for(unsigned i=0;i<37;++i){
        const unsigned short cb=g_customVertexCodeConstMapping[i].cbuffer;
        const unsigned short dst=g_customVertexCodeConstMapping[i].dest;
        const unsigned short idx=g_customVertexCodeConstMapping[i].codeConst.index;
        memcpy(state->prim.constants[cb]+dst,source->input.consts[idx],16);
        state->prim.constantsDirty[cb]=true;
    }
    for(unsigned i=0;i<41;++i){
        const unsigned short cb=g_customPixelCodeConstMapping[i].cbuffer;
        const unsigned short dst=g_customPixelCodeConstMapping[i].dest;
        const unsigned short idx=g_customPixelCodeConstMapping[i].codeConst.index;
        memcpy(state->prim.constants[cb]+dst,source->input.consts[idx],16);
        state->prim.constantsDirty[cb]=true;
    }
}

void Store_ResetDepthHackNearClip(GfxCmdBufSourceState *source){
    if(source->depthHackFlags!=0){
        ++source->matrixVersions[2];
        ++source->matrixVersions[4];
        ++source->matrixVersions[5];
        source->input.consts[66][3]=-source->input.consts[66][3];
        ++source->constVersions[66];
        source->depthHackFlags=0;
    }
}
}

namespace {
struct StoreBlendStateNode {
    StoreBlendStateNode *left;
    StoreBlendStateNode *parent;
    StoreBlendStateNode *right;
    unsigned char color;
    unsigned char nil;
    unsigned char pad0[6];
    unsigned int key;
    unsigned int pad1;
    ID3D11BlendState *value;
};
static_assert(sizeof(StoreBlendStateNode)==0x30 && offsetof(StoreBlendStateNode,color)==0x18 && offsetof(StoreBlendStateNode,nil)==0x19 && offsetof(StoreBlendStateNode,key)==0x20 && offsetof(StoreBlendStateNode,value)==0x28,"Store StoreBlendStateNode");

struct StoreDepthStencilStateNode {
    StoreDepthStencilStateNode *left;
    StoreDepthStencilStateNode *parent;
    StoreDepthStencilStateNode *right;
    unsigned char color;
    unsigned char nil;
    unsigned char pad0[6];
    unsigned long long key;
    ID3D11DepthStencilState *value;
};
static_assert(sizeof(StoreDepthStencilStateNode)==0x30 && offsetof(StoreDepthStencilStateNode,color)==0x18 && offsetof(StoreDepthStencilStateNode,nil)==0x19 && offsetof(StoreDepthStencilStateNode,key)==0x20 && offsetof(StoreDepthStencilStateNode,value)==0x28,"Store StoreDepthStencilStateNode");

struct alignas(16) StoreTreeInsertPos {
    void *parent;
    unsigned int addLeft;
    unsigned int pad;
};
static_assert(sizeof(StoreTreeInsertPos)==0x10,"Store StoreTreeInsertPos");

void Store_EnsureTessSpace(int addVerts,int addIndices){
    if(tess.vertexCount+addVerts>0xfffe || tess.indexCount+addIndices>0x100000){
        RB_EndTessSurface();
        const Material *mat=gfxCmdBufState.material;
        const unsigned char tech=gfxCmdBufState.techType;
        tess.firstVertex=0;
        tess.lastVertex=0;
        gfxCmdBufState.prim.vertDeclType=0;
        gfxCmdBufState.technique=mat->techniqueSet->techniques[tech];
    }
}

void Store_EmitQuadIndices(unsigned short base){
    const int idx=tess.indexCount;
    tess.indices[idx+0]=static_cast<unsigned short>(base+3);
    tess.indices[idx+1]=base;
    tess.indices[idx+2]=static_cast<unsigned short>(base+2);
    tess.indices[idx+3]=static_cast<unsigned short>(base+2);
    tess.indices[idx+4]=base;
    tess.indices[idx+5]=static_cast<unsigned short>(base+1);
    tess.indexCount=idx+6;
}

void Store_EmitQuadIndices102(unsigned short base){
    const int idx=tess.indexCount;
    tess.indices[idx+0]=static_cast<unsigned short>(base+1);
    tess.indices[idx+1]=base;
    tess.indices[idx+2]=static_cast<unsigned short>(base+2);
    tess.indices[idx+3]=static_cast<unsigned short>(base+2);
    tess.indices[idx+4]=base;
    tess.indices[idx+5]=static_cast<unsigned short>(base+3);
    tess.indexCount=idx+6;
}

void Store_EmitFramedQuadInline(unsigned short o0,unsigned short o1,unsigned short o2,unsigned short o3){
    const unsigned short v=static_cast<unsigned short>(tess.vertexCount);
    const int idx=tess.indexCount;
    tess.indices[idx+0]=static_cast<unsigned short>(v+o0);
    tess.indices[idx+1]=static_cast<unsigned short>(v+o1);
    tess.indices[idx+2]=static_cast<unsigned short>(v+o2);
    tess.indices[idx+3]=static_cast<unsigned short>(v+o0);
    tess.indices[idx+4]=static_cast<unsigned short>(v+o2);
    tess.indices[idx+5]=static_cast<unsigned short>(v+o3);
    tess.indexCount=idx+6;
}
}

void operator delete(void *ptr,__SIZE_TYPE__ size) noexcept;
extern CRITICAL_SECTION s_criticalSectionDxDevice;
extern "C" {
extern unsigned char store_imageProgs[];
extern int store_imagePicmip;
extern int store_imagePicmipBump;
extern int store_imagePicmipSpec;
}

namespace {
const unsigned char s_viewportBehaviorForRenderTarget[72]={
    1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
};

inline void Store_SetupSourceForRenderTarget(GfxCmdBufSourceState *source,const GfxViewInfo *viewInfo,unsigned char rtId){
    source->viewMode=VIEW_MODE_NONE;
    source->viewportBehavior=static_cast<GfxViewportBehavior>(s_viewportBehaviorForRenderTarget[rtId]);
    source->sceneViewport=viewInfo->sceneViewport;
    source->renderTargetWidth=store_renderTargets[rtId].width;
    source->renderTargetHeight=store_renderTargets[rtId].height;
    source->viewportIsDirty=true;
}

inline void Store_ResolveSceneTargetIfNeeded(int needResolve){
    if(needResolve!=0){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        StoreCmdBufContext resolveCtx=gfxCmdBufContext;
        R_Resolve(&resolveCtx,store_renderTargets[7].image);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
}

// The server's Image_GetProg (r_image.cpp): the Store inlines it as a lea into store_imageProgs (GfxImage, 0x68 each)
inline GfxImage *Image_GetProg(int index){
    return reinterpret_cast<GfxImage *>(store_imageProgs+static_cast<__PTRDIFF_TYPE__>(index)*sizeof(GfxImage));
}

inline void Store_SetSonarCodeImagesIfNeeded(const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    if(viewInfo->sonarRenderTargetInUse){
        context->source->input.codeImages[41]=Image_GetProg(35);
        context->source->input.codeImages[42]=Image_GetProg(37);
    }
}

inline void Store_AdjustDrawSurfListToPartition(GfxDrawSurfListInfo *list,unsigned char partIndex,unsigned char partCount){
    const unsigned int total=list->drawSurfCount;
    const unsigned int perPart=total/partCount;
    const unsigned int start=perPart*partIndex;
    list->drawSurfs+=start;
    if(partIndex==static_cast<unsigned char>(partCount-1)){
        list->drawSurfCount=total-start;
    }else{
        list->drawSurfCount=perPart;
    }
}

inline void Store_FinishDeferredCmdBuf(GfxCmdBuf *cmdBuf){
    const unsigned int viewIdx=cmdBuf->viewIndex;
    const unsigned int devIdx=cmdBuf->deviceIndex;
    ID3D11DeviceContext *ctx=DX(cmdBuf)[viewIdx].context[devIdx];
    void **listSlot=&DX(cmdBuf)[viewIdx].list[devIdx];
    T6_COM_CALL(ctx,114,long(WINAPI *)(ID3D11DeviceContext *,int,void **),0,listSlot);
}
}

extern GfxBackEndData *backEndData;
extern const dvar_t *r_superflare_drawlist;
extern const dvar_t *r_superFlareDraw;
extern const dvar_t *r_sortDrawSurfsStaticModel;
extern const dvar_t *r_fullPrepass;
extern int s_rbWaypointCount[4];
extern "C" {
extern GfxClientFog store_clientFogs[4];
extern GfxLodParms store_lodParms;
extern Material *store_symmetricFilterMaterial[8];
}
extern float gQRCodeScaleFactors[12];
struct GfxDrawMethod {
    int drawScene;
    unsigned char baseTechType;
    unsigned char emissiveTechType;
    unsigned char litTechType[16][11];
};
static_assert(offsetof(GfxDrawMethod,litTechType)==6&&sizeof(GfxDrawMethod)==0xb8,"Store GfxDrawMethod");
extern GfxDrawMethod gfxDrawMethod;
extern GfxScene scene;
extern const int partialPrepassDrawLists[5];
extern const int prepassDrawLists[8];

void Sys_AssistAndWaitWorkerCmdInternal(jqBatchGroup *group);
void RB_GaussianFilter(float radiusX,float radiusY,unsigned char srcRenderTargetId,unsigned char dstRenderTargetId,unsigned char tmpRenderTargetId);
int RB_GenerateGaussianFilterChain(float radiusX,float radiusY,int srcWidth,int srcHeight,int dstWidth,int dstHeight,int passLimit,GfxImageFilterPass *filterPass);
void RB_DrawWaypoints_Client(int localClientNum,const GfxViewInfo *viewInfo);
float XModelGetLodOutDist(const XModel *model);
void *DB_FindXAssetHeader(int type,const char *name,bool errorIfMissing,int waitTime);
void jqFreeBatchData(void *data);
void R_DrawSurfsDepthOnly(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info);

static inline int Store_FloorToInt(float x)
{
    int trunc=static_cast<int>(x);
    if(static_cast<unsigned int>(trunc)!=0x80000000u&&static_cast<float>(trunc)!=x){
        unsigned int bits;
        __builtin_memcpy(&bits,&x,sizeof(bits));
        trunc-=static_cast<int>(bits>>31);
        x=static_cast<float>(trunc);
    }
    return static_cast<int>(x);
}

static inline void Store_ExecuteAndReleaseDeferredCmdList(void **commandListSlot)
{
    void *cmdList=*commandListSlot;
    T6_COM_CALL(DX(context),58,void(WINAPI *)(void *,void *,int),cmdList,1);
    T6_COM_CALL(cmdList,2,unsigned int(WINAPI *)(void *));
    *commandListSlot=nullptr;
}

struct SpotShadowDrawData {
    const GfxSpotShadow *spotShadow;
    const GfxDrawSurfListInfo *drawList;
};

static inline float Store_UpdateOverTime(float current,float goal,int fadeInTime,int fadeOutTime,int frameTime)
{
    if(frameTime==0){
        return goal;
    }
    if(current<goal){
        if(fadeInTime<=0){
            return goal;
        }
        current+=static_cast<float>(frameTime)/static_cast<float>(fadeInTime);
        if(current<=goal){
            return current;
        }
        return goal;
    }
    if(current>goal){
        if(fadeOutTime<=0){
            return goal;
        }
        current-=static_cast<float>(frameTime)/static_cast<float>(fadeOutTime);
        if(current>=goal){
            return current;
        }
    }
    return goal;
}

struct SunShadowDrawData {
    const GfxSunShadowPartition *partition;
    const GfxDrawSurfListInfo *drawList;
};

#include <stdlib.h>
#include "gfx_d3d/r_image_prog.h"
#include "gfx_d3d/r_image_memory.h"
#include "gfx_d3d/r_render_target_create.h"
#include "ui/ui.h"
#include "win32/win_shared.h"
#ifdef _MSC_VER
#define T6_DLLIMPORT __declspec(dllimport)
#else
#define T6_DLLIMPORT
#endif

extern const dvar_t *r_clearColor;
extern const dvar_t *r_clearColor2;
extern const dvar_t *r_viewportBackingColor;
extern const dvar_t *r_shaderWarmingPerFrame;
extern const dvar_t *r_warmShaders;
extern const dvar_t *r_aspectRatio;
extern const dvar_t *r_aspectRatioWindow;
extern const dvar_t *com_wideScreen;
extern const dvar_t *r_monitor;
extern const dvar_t *r_currentMonitor;
extern const dvar_t *r_mode;
extern const dvar_t *r_defaultMode;
extern const dvar_t *r_fullscreen;
extern const dvar_t *r_aaSamples;
extern const dvar_t *r_brightness;
extern const dvar_t *r_ignorehwgamma;
extern GfxCmdBufInput gfxCmdBufInput;
extern GfxMeshData g_codeMesh[2];
extern GfxBackEndData s_backEndData[2];
extern GfxMeshGlobals gfxMeshGlob;
extern GfxViewInfo s_viewInfo[2][4];
extern GfxPostFxInfo s_postFxInfo[2][4];
extern GfxDrawSurfListInfo s_drawLists[2][4][29];
extern GfxCmdBufInput s_cmdBufInput[2][4];
extern bool g_allocateMinimalResources;
extern SunFlareDynamic sunFlareArray[4];
extern CRITICAL_SECTION s_criticalSectionOcclusionQuery;
extern OcclusionQuery s_occlusionQueries[40];
extern GfxConfiguration gfxCfg;
extern CoronaState coronaState[4];
extern ID3D11Query *store_pixelCountQueries[4];
extern Ui3dStatus g_ui3dStatus;
extern void *s_renderThreadBackEndData;
extern bool s_gammaNeedUpdate;
extern volatile int s_streamLock;
extern volatile int s_streamLockCount;
extern const char *s_drawListNames[29];
extern TempRenderTargetSlot s_tempRenderTargets[32];
extern unsigned int s_modelLightingSampleOffset[64];
extern unsigned int s_modelLightingRowPitch;
extern unsigned int s_modelLightingDepthDelta;
extern CinematicGlob_Bink cinematicBinkGlob;

extern "C" {
extern Material *store_feedbackReplaceMaterial;
extern Material *store_feedbackBlendMaterial;
extern Material *store_additiveMaterial;
extern Material *store_additiveMaterialNoDepth;
extern int store_materialCount;
extern int store_materialWarmPerFrame;
extern GfxVertexBufferState store_dynamicVertexBufferPool[2];
extern bool store_disableVidRestart;
extern GfxImage *store_whiteImage;
extern GfxImage *store_blackImage;
extern GfxImage *store_identityNormalMapImage;
extern GfxImage *store_ui3dArrowImage;
extern int store_renderFrameTime;
extern int store_swapFrameTime;
#if defined(T6_REPLAY) || !defined(_WIN32)
// native replay builds (ELF): the probe defines these, and '@' can't appear in an ELF symbol
extern HANDLE store_renderCompletedEvent;
extern HANDLE store_backendEvent;
#else
extern HANDLE store_renderCompletedEvent __asm__("t6s@qcommon/threads.cpp@@renderCompletedEvent");
extern HANDLE store_backendEvent __asm__("t6s@qcommon/threads.cpp@@backendEvent");
#endif
#ifndef T6_REPLAY
int _snprintf(char *dest, size_t count, const char *fmt, ...);
extern "C++" char *va(const char *format, ...);  // universal/q_shared.cpp (C++ linkage, inside this C block)
#define Com_sprintf _snprintf
#endif
extern unsigned int store_depthTextureFormat;
extern const IID IID_IDXGIDevice1;
extern const IID IID_IDXGIAdapter1;
extern const IID IID_ID3D11Texture2D;
extern const IID IID_IDirectDraw7;

void *Store_SkinVirtualAlloc(int bytes);
[[noreturn]] void Store_SkinAllocFatal();
[[noreturn]] void Store_ImageAllocFatal();
void Store_InitSizedTargetWithDepth(int index,int w,int h,unsigned,unsigned format,unsigned,StoreRenderTarget *target);
int NvAPI_Stereo_SetSurfaceCreationMode(void *stereoHandle,int creationMode);
T6_DLLIMPORT int WINAPI BinkGetRects(void *bink,unsigned int flags);
T6_DLLIMPORT HRESULT WINAPI DirectDrawCreateEx(GUID *lpGuid,void **lplpDD,const IID *iid,void *pUnkOuter);
}

void RB_ExecuteRenderCommandsLoop(const void *cmds,int *ui3dWindow);
void RB_TessCoronaBillboard(Corona *corona,unsigned int color,float radius,int query);
void RB_BeginFrame(const void *data);
void RB_Draw3D();
void RB_SwapBuffers();
void R_CheckAndApplyVidRestart();
bool Image_ReleaseStreamedResources(GfxImage *image);
void R_ConvertModelLightingSample(const GfxDecodedLightGridColors *colors,unsigned char *out);

static inline void Store_GetUnpackedColor(const dvar_t *dvar,float *outColor)
{
    unsigned char rgba[4]={};
    if(dvar->type==DVAR_TYPE_COLOR){
        unsigned int c=dvar->current.unsignedInt;
        rgba[0]=static_cast<unsigned char>(c&0xFFu);
        rgba[1]=static_cast<unsigned char>((c>>8)&0xFFu);
        rgba[2]=static_cast<unsigned char>((c>>16)&0xFFu);
        rgba[3]=static_cast<unsigned char>((c>>24)&0xFFu);
    }else{
        Dvar_StringToColor(dvar->current.string,rgba);
    }
    for(int i=0;i<4;++i){
        outColor[i]=static_cast<float>(rgba[i])*(1.0f/255.0f);
    }
}
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#endif
