#include <cassert>
#include <random>
#include "enhanced/gfx_dx12/draw_textures.h"

struct Texture { unsigned view; };
struct Shader
{
	struct { uint32_t textures; unsigned char textureDim[16]; } info;
};

int main()
{
	std::mt19937 rng(0x1207);
	unsigned empty[7] = {1, 2, 3, 4, 5, 6, 7};
	unsigned bound[16]{}, expected[16]{}, actual[16]{};
	Texture images[16]{};
	Texture *textures[16]{};
	Shader shader{};
	for (unsigned mask = 0; mask <= 65535; ++mask)
	{
		shader.info.textures = mask | 0xbeef0000u;
		for (unsigned i = 0; i < 16; ++i)
		{
			images[i].view = rng() % 3 ? 100 + i : 0;
			textures[i] = rng() % 4 ? images + i : nullptr;
			shader.info.textureDim[i] = rng() % 10;
		}
		for (unsigned step = 0; step < 4; ++step)
		{
			const bool fresh = step == 0;
			const Shader *ps = mask == 0 ? nullptr : &shader;
			if (step == 2)
				textures[mask % 16] = nullptr;
			if (step == 3)
				shader.info.textures ^= 0xffffu;
			unsigned seen = 0, changes = 0;
			for (unsigned i = 0; i < 16; ++i)
			{
				if (fresh)
					expected[i] = empty[0];
				if (ps && (ps->info.textures & (1u << i)))
				{
					const unsigned dim = ps->info.textureDim[i];
					expected[i] = textures[i] && textures[i]->view ? textures[i]->view : empty[dim < 7 ? dim : 0];
				}
				if (fresh || actual[i] != expected[i])
					changes |= 1u << i;
			}
			auto bind = [&](unsigned i, unsigned view) {
				assert(i < 16 && !(seen & (1u << i)));
				seen |= 1u << i;
				actual[i] = view;
			};
			if (fresh)
				gfx::BindDrawTextures<true>(bound, textures, empty, ps, bind);
			else
				gfx::BindDrawTextures<false>(bound, textures, empty, ps, bind);
			assert(seen == changes);
			for (unsigned i = 0; i < 16; ++i)
				assert(actual[i] == expected[i] && bound[i] == expected[i]);
		}
	}
}
