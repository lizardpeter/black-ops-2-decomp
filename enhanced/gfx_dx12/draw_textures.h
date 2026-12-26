// P0207. Resolve each DX12 texture root parameter once on a new command list.
#pragma once
#include <stdint.h>

namespace gfx {
namespace {

template<bool fresh, class View, class Image, class Shader, class Bind>
inline void BindDrawTextures(View (&bound)[16], Image *const (&textures)[16], const View (&empty)[7],
                             const Shader *shader, const Bind &bind)
{
	const uint32_t used = shader ? shader->info.textures & 0xffffu : 0;
	// Every slot must be initialized after setting a root signature. Later
	// draws only need slots declared by the current pixel shader.
	for (uint32_t bits = fresh ? 0xffffu : used; bits; bits &= bits - 1)
	{
		const unsigned i = __builtin_ctz(bits);
		View view = empty[0];
		if (!fresh || (used & (1u << i)))
		{
			const auto *texture = textures[i];
			const unsigned dim = shader->info.textureDim[i];
			view = texture && texture->view ? texture->view : empty[dim < 7 ? dim : 0];
		}
		if (!fresh && bound[i] == view)
			continue;
		bind(i, view);
		bound[i] = view;
	}
}

} // namespace
} // namespace gfx
