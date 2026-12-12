// enhanced/gfx_vk/vk_state.cpp: the engine's state objects (vk_state.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_state.h"

#include <string.h>

namespace gfxvk {
namespace {

struct Lock
{
	volatile int *flag;
	explicit Lock(volatile int *f) : flag(f)
	{
		while (__atomic_exchange_n(flag, 1, __ATOMIC_ACQUIRE) != 0)
		{
			while (__atomic_load_n(flag, __ATOMIC_RELAXED) != 0)
			{
			}
		}
	}
	~Lock() { __atomic_store_n(flag, 0, __ATOMIC_RELEASE); }
};

const StateObject *Find(StateStore *store, const StateObject &wanted)
{
	uint32_t hash = static_cast<uint32_t>(wanted.kind) * 0x9E3779B1u;
	hash ^= wanted.bits0 * 0x85EBCA77u;
	hash ^= wanted.bits1 * 0xC2B2AE3Du;
	hash ^= wanted.stencilWriteMask * 0x27D4EB2Fu;
	uint32_t bias, slope;
	memcpy(&bias, &wanted.depthBias, 4);
	memcpy(&slope, &wanted.slopeScaledDepthBias, 4);
	hash ^= bias * 0x165667B1u ^ slope;
	Lock lock(&store->lock);
	for (uint32_t probe = 0, i = hash & (STATE_POOL_SIZE - 1); probe < STATE_POOL_SIZE; ++probe, i = (i + 1) & (STATE_POOL_SIZE - 1))
	{
		StateObject &object = store->objects[i];
		if (object.kind == 0)
		{
			if (store->count >= STATE_POOL_SIZE - STATE_POOL_SIZE / 8)
				return nullptr;
			object = wanted;
			++store->count;
			return &object;
		}
		if (memcmp(&object, &wanted, sizeof(object)) == 0)
			return &object;
	}
	return nullptr;
}

}  // namespace

void InitStateStore(StateStore *store)
{
	memset(store, 0, sizeof(*store));
}

const StateObject *BlendState(StateStore *store, uint32_t bits0)
{
	StateObject wanted;
	memset(&wanted, 0, sizeof(wanted));
	wanted.kind = STATE_BLEND;
	wanted.bits0 = bits0 & STATE_BLEND_BITS0;
	return Find(store, wanted);
}

const StateObject *RasterState(StateStore *store, uint32_t bits0, uint32_t bits1, float depthBias, float slopeScaledDepthBias)
{
	StateObject wanted;
	memset(&wanted, 0, sizeof(wanted));
	wanted.kind = STATE_RASTER;
	wanted.bits0 = bits0 & STATE_RASTER_BITS0;
	wanted.bits1 = bits1 & STATE_RASTER_BITS1;
	wanted.depthBias = depthBias;
	wanted.slopeScaledDepthBias = slopeScaledDepthBias;
	return Find(store, wanted);
}

const StateObject *DepthStencilState(StateStore *store, uint32_t bits1, uint32_t stencilWriteMask)
{
	StateObject wanted;
	memset(&wanted, 0, sizeof(wanted));
	wanted.kind = STATE_DEPTH_STENCIL;
	wanted.bits1 = bits1 & STATE_DEPTH_BITS1;
	wanted.stencilWriteMask = stencilWriteMask & 0xFF;
	return Find(store, wanted);
}

}  // namespace gfxvk
#endif  // T6_VULKAN
