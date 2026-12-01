#pragma once
#define WINAPI __attribute__((ms_abi))
#define T6_COM_CALL(obj,slot,type,...) (((type)((*(void ***)(obj))[slot]))((obj), ##__VA_ARGS__))
using HRESULT=int;
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Buffer;
struct ID3D11SamplerState;
struct D3D11_MAPPED_SUBRESOURCE {void *pData;unsigned RowPitch,DepthPitch;};
#define D3D11_MAP_WRITE_DISCARD 4
// State descriptions (D3D11_BLEND_DESC, D3D11_DEPTH_STENCIL_DESC, D3D11_RASTERIZER_DESC, D3D11_SAMPLER_DESC), with
// their enums as plain integers.
typedef struct D3D11_RENDER_TARGET_BLEND_DESC
{
    int BlendEnable;
    unsigned SrcBlend, DestBlend, BlendOp;
    unsigned SrcBlendAlpha, DestBlendAlpha, BlendOpAlpha;
    unsigned char RenderTargetWriteMask;
} D3D11_RENDER_TARGET_BLEND_DESC;
typedef struct D3D11_BLEND_DESC
{
    int AlphaToCoverageEnable;
    int IndependentBlendEnable;
    D3D11_RENDER_TARGET_BLEND_DESC RenderTarget[8];
} D3D11_BLEND_DESC;
typedef struct D3D11_DEPTH_STENCILOP_DESC
{
    unsigned StencilFailOp, StencilDepthFailOp, StencilPassOp, StencilFunc;
} D3D11_DEPTH_STENCILOP_DESC;
typedef struct D3D11_DEPTH_STENCIL_DESC
{
    int DepthEnable;
    unsigned DepthWriteMask;
    unsigned DepthFunc;
    int StencilEnable;
    unsigned char StencilReadMask, StencilWriteMask;
    D3D11_DEPTH_STENCILOP_DESC FrontFace, BackFace;
} D3D11_DEPTH_STENCIL_DESC;
typedef struct D3D11_RASTERIZER_DESC
{
    unsigned FillMode, CullMode;
    int FrontCounterClockwise;
    int DepthBias;
    float DepthBiasClamp, SlopeScaledDepthBias;
    int DepthClipEnable, ScissorEnable, MultisampleEnable, AntialiasedLineEnable;
} D3D11_RASTERIZER_DESC;
typedef struct D3D11_SAMPLER_DESC
{
    unsigned Filter, AddressU, AddressV, AddressW;
    float MipLODBias;
    unsigned MaxAnisotropy, ComparisonFunc;
    float BorderColor[4];
    float MinLOD, MaxLOD;
} D3D11_SAMPLER_DESC;
static_assert(sizeof(D3D11_BLEND_DESC) == 0x108 && sizeof(D3D11_DEPTH_STENCIL_DESC) == 0x34 &&
              sizeof(D3D11_RASTERIZER_DESC) == 0x28 && sizeof(D3D11_SAMPLER_DESC) == 0x34, "D3D11 state descriptions");
#define D3D11_MAP_WRITE_NO_OVERWRITE 5
extern ID3D11Device *device;
extern ID3D11DeviceContext *context;
extern ID3D11Buffer *constBuffer[4];
#define DX(name) (::name)
inline unsigned IUnknown_Release(void *obj){return T6_COM_CALL(obj,2,unsigned(WINAPI *)(void *));}
int VirtualFree(void *,__SIZE_TYPE__,unsigned);
typedef struct D3D11_INPUT_ELEMENT_DESC
{
    const char *SemanticName;
    unsigned SemanticIndex;
    unsigned Format;
    unsigned InputSlot;
    unsigned AlignedByteOffset;
    unsigned InputSlotClass;
    unsigned InstanceDataStepRate;
} D3D11_INPUT_ELEMENT_DESC;
static_assert(sizeof(D3D11_INPUT_ELEMENT_DESC) == 0x20, "D3D11_INPUT_ELEMENT_DESC");
typedef struct D3D11_RECT
{
    int left, top, right, bottom;
} D3D11_RECT;
