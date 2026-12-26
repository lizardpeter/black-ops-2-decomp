// enhanced/include/enhanced/gfx_vk/vk_state.h: the engine's state objects. The Direct3D build makes a blend,
// depth-stencil and rasterizer state per material state-bits entry (Load_CreateStateBits) and per depth-stencil override
// (R_HW_SetDepthStencilState), and compares their pointers to skip redundant binds. The Vulkan build keeps the same
// pointers, to objects of its own that hold the part of the state bits each state was made from; binding them puts
// those bits together again into the two words that select the pipeline (vk_pipeline.h). As Direct3D does for
// identical descriptions, the same bits give the same object.
//
// Which bits belong to which state, from the engine's decoders: blend (R_HW_CreateBlendState) bits0 0-10 and 16-28;
// rasterizer (Load_CreateStateBits) bits0 14-15 (cull) and 31 (wireframe) and bits1 4-5 (polygon offset), with the
// depth bias it was made with; depth-stencil (R_HW_CreateDepthStencilState) the rest of bits1 and the stencil write
// mask. Freestanding.
#pragma once
#ifdef T6_EXPLICIT
#include <stdint.h>

namespace gfx {

enum : uint32_t
{
	STATE_BLEND_BITS0 = 0x1FFF07FFu,
	STATE_RASTER_BITS0 = 0x8000C000u,
	STATE_RASTER_BITS1 = 0x00000030u,
	STATE_DEPTH_BITS1 = ~STATE_RASTER_BITS1,
	STATE_POOL_SIZE = 8192,  // a power of two
};

enum StateKind : uint32_t
{
	STATE_BLEND = 1,
	STATE_DEPTH_STENCIL,
	STATE_RASTER,
};

struct StateObject
{
	StateKind kind;              // 0: a free entry
	uint32_t bits0, bits1;       // only the kind's own bits
	uint32_t stencilWriteMask;   // depth-stencil
	float depthBias, slopeScaledDepthBias;  // rasterizer: D3D11_RASTERIZER_DESC's
};

struct StateStore
{
	volatile int lock;
	StateObject objects[STATE_POOL_SIZE];
	uint32_t count;
};

void InitStateStore(StateStore *store);
// Null when the pool is full.
const StateObject *BlendState(StateStore *store, uint32_t bits0);
const StateObject *RasterState(StateStore *store, uint32_t bits0, uint32_t bits1, float depthBias, float slopeScaledDepthBias);
const StateObject *DepthStencilState(StateStore *store, uint32_t bits1, uint32_t stencilWriteMask);

}  // namespace gfx
#endif  // T6_EXPLICIT
