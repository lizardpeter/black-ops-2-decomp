// enhanced/gfx_vk/r_cinematic_bink.cpp: gfx_d3d/r_cinematic_bink.cpp's video textures for the Vulkan renderer. Bink
// decodes each frame's planes (Y, Cr, Cb and alpha, 8-bit) into staging textures the CPU writes (vk_texture.h); the
// frame shown is copied into the draw planes the cinematic materials sample, as the Direct3D build's CopyResource does.
// A staging texture stays mapped for its whole life, so locking is handing out its memory and unlocking has nothing to
// unmap. The faithful versions are in src/gfx_d3d/r_cinematic_bink_store.cpp.
#define T6_SOURCE "gfx_d3d/r_cinematic_bink.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

namespace {

gfxvk::StagingTexture *StagingOf(ID3D11Texture2D *texture)
{
	return reinterpret_cast<gfxvk::StagingTexture *>(texture);
}

gfxvk::Image *ImageOf(ID3D11Texture2D *texture)
{
	return reinterpret_cast<gfxvk::Image *>(texture);
}

// CopyResource on the render thread's context
void Copy(ID3D11Texture2D *destination, ID3D11Texture2D *source)
{
	if (gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, &gfxvk::g_renderer->immediate))
		gfxvk::CopyStagingToImage(pass, StagingOf(source), ImageOf(destination));
}

}  // namespace

// 14076D0B0, Vulkan: the draw planes' images and the frames' staging textures.
void BinkMoviePlayer::R_Cinematic_ReleaseImages(CinematicTextureSet *textureSet)
{
	Image_Release(&textureSet->drawImageY);
	Image_Release(&textureSet->drawImageCr);
	Image_Release(&textureSet->drawImageCb);
	Image_Release(&textureSet->drawImageA);
	gfxvk::TextureStore *textures = &gfxvk::g_renderer->textures;
	for (int i = 0; i < cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames; ++i)
	{
		BINKFRAMETEXTURES *tex = &cinematicBinkGlob.binkTextureSet.textures[i];
		gfxvk::ReleaseStagingTexture(textures, StagingOf(tex->Ytexture), gfxvk::ReleaseFrame());
		gfxvk::ReleaseStagingTexture(textures, StagingOf(tex->cRtexture), gfxvk::ReleaseFrame());
		gfxvk::ReleaseStagingTexture(textures, StagingOf(tex->cBtexture), gfxvk::ReleaseFrame());
		gfxvk::ReleaseStagingTexture(textures, StagingOf(tex->Atexture), gfxvk::ReleaseFrame());
	}
}

// 14076D150, Vulkan: a frame plane, R8_UNORM as every caller asks; in CPU-visible memory (sysMem) it is a staging
// texture whose memory and pitch are handed out, otherwise a sampled image. As in the faithful function, `format` and
// `bytesPerPixel` are not read.
int BinkMoviePlayer::MakeBinkTexturePC(unsigned int width, unsigned int height, int sysMem, DXGI_FORMAT format, unsigned int bytesPerPixel,
	ID3D11Texture2D **texture, void **ptr, unsigned int *pitch, unsigned int *outSize)
{
	(void)format;
	(void)bytesPerPixel;
	gfxvk::TextureStore *textures = &gfxvk::g_renderer->textures;
	if (sysMem != 0)
	{
		gfxvk::StagingTexture *staging = gfxvk::CreateStagingTexture(textures, width, height, 1, 0x3D);
		if (staging == nullptr)
			return 0;
		*texture = reinterpret_cast<ID3D11Texture2D *>(staging);
		*outSize = width * height;
		if (ptr != nullptr && pitch != nullptr)
		{
			*pitch = staging->rowPitch;
			*ptr = staging->buffer.memory.mapped;
		}
		return 1;
	}
	gfxvk::ImageDesc desc = {gfxvk::IMAGE_2D, width, height, 1, 1, 0x3D, 1, gfxvk::IMAGE_SAMPLED};
	gfxvk::Image *image = gfxvk::CreateStoreImage(textures, &desc);
	if (image == nullptr)
		return 0;
	*texture = reinterpret_cast<ID3D11Texture2D *>(image);
	*outSize = width * height;
	if (ptr != nullptr && pitch != nullptr)
	{
		// a GPU-only texture has nothing to hand out (the faithful Map of a DEFAULT texture fails the same way)
		*ptr = nullptr;
		*pitch = 0;
	}
	return 1;
}

// 14076D2B0, Vulkan: the four draw planes, each a sampled image held by its draw image (the plane's texture pointer
// names the same image: the view and the texture of the faithful function are one object here, with one reference).
void BinkMoviePlayer::R_Cinematic_MakeBinkDrawTextures()
{
	BINKFRAMEBUFFERS &bb = cinematicBinkGlob.binkTextureSet.bink_buffers;
	BINKFRAMETEXTURES &td = cinematicBinkGlob.binkTextureSet.tex_draw;
	CinematicTextureSet &ts = cinematicBinkGlob.textureSet;
	td.Atexture = nullptr;
	td.cRtexture = nullptr;
	td.cBtexture = nullptr;
	td.Ytexture = nullptr;
	gfxvk::SetTexture(&ts.drawImageY, nullptr);
	gfxvk::SetTexture(&ts.drawImageCr, nullptr);
	gfxvk::SetTexture(&ts.drawImageCb, nullptr);
	gfxvk::SetTexture(&ts.drawImageA, nullptr);
	auto createDrawPlane = [&](int allocate, unsigned int w, unsigned int h, ID3D11Texture2D **outTex, unsigned int *outSize, GfxImage *img) {
		if (allocate == 0)
			return;
		gfxvk::ImageDesc desc = {gfxvk::IMAGE_2D, w, h, 1, 1, 0x3D, 1, gfxvk::IMAGE_SAMPLED};
		gfxvk::Image *image = gfxvk::CreateStoreImage(&gfxvk::g_renderer->textures, &desc);
		if (image != nullptr)
		{
			*outTex = reinterpret_cast<ID3D11Texture2D *>(image);
			*outSize = w * h;
		}
		img->width = static_cast<unsigned short>(w);
		img->height = static_cast<unsigned short>(h);
		img->depth = 1;
		img->mapType = 3;
		gfxvk::SetTexture(img, image);
	};
	createDrawPlane(bb.Frames[0].YPlane.Allocate, bb.YABufferWidth, bb.YABufferHeight, &td.Ytexture, &td.Ysize, &ts.drawImageY);
	createDrawPlane(bb.Frames[0].cRPlane.Allocate, bb.cRcBBufferWidth, bb.cRcBBufferHeight, &td.cRtexture, &td.cRsize, &ts.drawImageCr);
	createDrawPlane(bb.Frames[0].cBPlane.Allocate, bb.cRcBBufferWidth, bb.cRcBBufferHeight, &td.cBtexture, &td.cBsize, &ts.drawImageCb);
	createDrawPlane(bb.Frames[0].APlane.Allocate, bb.YABufferWidth, bb.YABufferHeight, &td.Atexture, &td.Asize, &ts.drawImageA);
}

// 14076D890, Vulkan: the planes given back (nothing to unmap), and the frame shown copied into the draw planes.
void BinkMoviePlayer::R_Cinematic_Unlock_textures()
{
	EnterCriticalSection(&s_criticalSectionDxDevice);
	for (int i = 0; i < cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames; ++i)
	{
		BINKFRAMETEXTURES *tex = &cinematicBinkGlob.binkTextureSet.textures[i];
		BINKFRAMEPLANESET *planes = &cinematicBinkGlob.binkTextureSet.bink_buffers.Frames[i];
		planes->YPlane.Buffer = nullptr;
		planes->cRPlane.Buffer = nullptr;
		planes->cBPlane.Buffer = nullptr;
		if (tex->Atexture != nullptr)
			planes->APlane.Buffer = nullptr;
	}
	unsigned int frameNum = cinematicBinkGlob.binkTextureSet.bink_buffers.FrameNum;
	if (BinkGetRects(cinematicBinkGlob.current.bink, 0u) > 0)
	{
		BINKFRAMETEXTURES *src = &cinematicBinkGlob.binkTextureSet.textures[frameNum];
		BINKFRAMETEXTURES *dst = &cinematicBinkGlob.binkTextureSet.tex_draw;
		Copy(dst->Ytexture, src->Ytexture);
		Copy(dst->cRtexture, src->cRtexture);
		Copy(dst->cBtexture, src->cBtexture);
		if (src->Atexture != nullptr)
			Copy(dst->Atexture, src->Atexture);
	}
	LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 14076DDC0, Vulkan: each frame's planes handed to Bink, at their staging memory and pitch. The faithful function maps
// the frame being shown with WRITE and the others with READ; both are the same memory here. A plane copied in a frame
// still on the GPU is not waited for: Bink writes the frames in turn, and BeginFrame has waited for all but the last
// two frames' copies (docs/vulkan-renderer.md).
void BinkMoviePlayer::R_Cinematic_Lock_textures()
{
	EnterCriticalSection(&s_criticalSectionDxDevice);
	for (int i = 0; i < cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames; ++i)
	{
		BINKFRAMETEXTURES *tex = &cinematicBinkGlob.binkTextureSet.textures[i];
		BINKFRAMEPLANESET *planes = &cinematicBinkGlob.binkTextureSet.bink_buffers.Frames[i];
		auto lock = [](ID3D11Texture2D *texture, auto &plane) {
			if (gfxvk::StagingTexture *staging = StagingOf(texture))
			{
				plane.Buffer = staging->buffer.memory.mapped;
				plane.BufferPitch = staging->rowPitch;
			}
		};
		lock(tex->Ytexture, planes->YPlane);
		lock(tex->cRtexture, planes->cRPlane);
		lock(tex->cBtexture, planes->cBPlane);
		if (tex->Atexture != nullptr)
			lock(tex->Atexture, planes->APlane);
	}
	LeaveCriticalSection(&s_criticalSectionDxDevice);
}
#endif
