// enhanced/include/enhanced/gfx_vk/vk_renderer.h: the Vulkan renderer's one instance, which the engine's functions
// (their Vulkan versions under enhanced/gfx_vk/, in files named after the original source files) work through. Made by
// the Vulkan R_CreateDeviceInternal, destroyed by the Vulkan R_Shutdown path.
#pragma once
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_device.h"
#include "enhanced/gfx_vk/vk_memory.h"
#include "enhanced/gfx_vk/vk_resources.h"
#include "enhanced/gfx_vk/vk_sampler.h"
#include "enhanced/gfx_vk/vk_pipeline.h"
#include "enhanced/gfx_vk/vk_texture.h"
#include "enhanced/gfx_vk/vk_shader.h"
#include "enhanced/gfx_vk/vk_buffer.h"

namespace gfxvk {

struct Renderer
{
	Device device;
	Allocator allocator;
	Resources resources;
	SamplerTable samplers;
	PipelineLayout layout;
	PipelineCache cache;
	TextureStore textures;
	ShaderStore shaders;  // its compiler arena is allocated with the renderer
	BufferStore buffers;
};

// Null until the device exists.
extern Renderer *g_renderer;

}  // namespace gfxvk
#endif  // T6_VULKAN
