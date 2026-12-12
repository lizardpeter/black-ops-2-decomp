// enhanced/include/enhanced/gfx_vk/vk_texture.h: the engine's textures (GfxImage) as Vulkan images
// (docs/vulkan-renderer.md, "One place per engine object": a GfxImage's texture field holds an Image from here).
//
// What the engine asks for is described the way its Direct3D build describes it (Store_DescribeImage2D, 3D, Cube:
// the format families of depth targets, attachment use with flag 0x20000, multisampling with 0x40000, a mip count of
// 0 meaning the full chain) and made through vk_resources.h. Uploads follow Store_ImageUploadData and
// Store_ImageUploadVolume: the same set of formats is uploaded and others are skipped as the engine skips them, but
// with each format's real row and slice size (the engine's tables give 4 bytes a texel to the 8-byte formats 10 and
// 11, and no slice size to several formats: bugs.tsv B0118, B0119).
//
// A released image may still be used by frames in flight; it is destroyed once the frame it was released in has
// finished on the GPU (CollectReleasedTextures). Images come from a fixed pool. Every call takes the store's lock: the
// engine creates and uploads textures from its loading threads as well as the render thread.
//
// Freestanding: no C++ library, no allocation beyond the device's.
#pragma once
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_resources.h"

namespace gfxvk {

enum : uint32_t { TEXTURE_POOL_SIZE = 32768, TEXTURE_RELEASE_QUEUE = 8192 };

// GfxImage.mapType
enum EngineMapType : uint32_t { ENGINE_MAP_2D = 3, ENGINE_MAP_3D = 4, ENGINE_MAP_CUBE = 5 };

// Store_DescribeImage2D's flags
enum : uint32_t { ENGINE_IMAGE_TARGET = 0x20000, ENGINE_IMAGE_MULTISAMPLE = 0x40000 };

struct EngineTextureDesc
{
	uint32_t mapType;               // EngineMapType
	uint32_t width, height, depth;  // truncated to 16 bits, as the engine stores them
	uint32_t levels;                // 0: every mip down to 1x1
	uint32_t flags;                 // 2D only: ENGINE_IMAGE_TARGET, ENGINE_IMAGE_MULTISAMPLE
	uint32_t format;                // DXGI
};

// D3D11_SUBRESOURCE_DATA, as the engine passes initial contents: one per subresource, mips inner, faces outer.
struct SubresourceData
{
	const void *data;
	uint32_t rowPitch;
	uint32_t slicePitch;
};
static_assert(sizeof(void *) != 8 || sizeof(SubresourceData) == 16, "D3D11_SUBRESOURCE_DATA");

struct ReleasedTexture
{
	Image *image;
	uint32_t frame;  // the frame it was released in
};

// A D3D11_USAGE_STAGING texture the CPU writes (R_CreateForInitOrReset's model-lighting staging volumes, Bink's frame
// planes): host-visible memory, mapped for its whole life, with D3D11's tight pitches, copied into an image on the GPU
// when the engine asks (CopyStagingToImage, vk_pass.h).
struct StagingTexture
{
	bool live;
	Buffer buffer;
	uint32_t width, height, depth;
	uint32_t dxgiFormat;
	uint32_t rowPitch, depthPitch;
	bool readback;  // D3D11_CPU_ACCESS_READ: copied into by the GPU and read by the CPU (else written by the CPU)
	bool released;          // given back, and waiting for the frame it was released in to finish
	uint32_t releasedFrame;
};

enum : uint32_t { STAGING_TEXTURE_POOL_SIZE = 64 };  // the model lighting's 2 and Bink's planes (4 per frame it buffers)

// A texture the CPU writes (D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE): the image the GPU samples, and staging
// copies the CPU writes into. Map(WRITE_DISCARD) hands out a copy no frame still on the GPU reads; Unmap leaves it to
// be copied into the image by the render thread before the next thing it records (vk_pass.h RecordDynamicUploads),
// so draws recorded after the Unmap see it, as in Direct3D.
enum : uint32_t { DYNAMIC_TEXTURE_POOL_SIZE = 32, DYNAMIC_TEXTURE_COPIES = 6 };

struct DynamicTexture
{
	bool live;
	Image *image;
	StagingTexture *copies[DYNAMIC_TEXTURE_COPIES];
	uint32_t copiedFrame[DYNAMIC_TEXTURE_COPIES];  // the frame each copy was last copied into the image in
	bool copied[DYNAMIC_TEXTURE_COPIES];
	int32_t mapped;   // the copy handed out by Map, or -1
	int32_t pending;  // the copy waiting to be copied into the image, or -1
};

struct TextureStore
{
	Resources *resources;
	uint32_t msaaSamples;  // r_aaSamples: what ENGINE_IMAGE_MULTISAMPLE asks for (the engine's dx.multiSampleType)
	volatile int lock;
	Image images[TEXTURE_POOL_SIZE];
	uint32_t freeImages[TEXTURE_POOL_SIZE];
	uint32_t freeCount;
	ReleasedTexture released[TEXTURE_RELEASE_QUEUE];
	uint32_t releasedCount;
	uint32_t overReleases;  // releases of an image with no reference left (an engine bug; nothing is freed twice)
	StagingTexture staging[STAGING_TEXTURE_POOL_SIZE];
	DynamicTexture dynamic[DYNAMIC_TEXTURE_POOL_SIZE];
	volatile int dynamicPending;  // how many dynamic textures have a copy waiting
};

void InitTextureStore(TextureStore *store, Resources *resources, uint32_t msaaSamples);
// The most samples the device's colour and depth targets both take that is no more than `wanted` (1 if none is):
// Direct3D 11 hardware takes 2, 4 and 8 for the engine's formats, a Vulkan device may not (lavapipe takes 1 and 4).
uint32_t SupportedSamples(const Device *device, uint32_t wanted);
// The GPU must be idle: destroys every image still alive.
void DestroyTextureStore(TextureStore *store);

// The image Store_DescribeImage2D/3D/Cube describes, as an ImageDesc.
bool DescribeEngineTexture(const EngineTextureDesc *engine, uint32_t msaaSamples, ImageDesc *desc);

// Creates the image, and fills it from `initial` (one entry per subresource) when that is not null. Null when it can't
// be made.
Image *CreateEngineTexture(TextureStore *store, const EngineTextureDesc *engine, const SubresourceData *initial);

// Store_ImageUploadData: one face's mip, rows tightly packed, for the formats the engine uploads; a volume's mip with
// every slice. False (nothing uploaded) for a format the engine's upload skips.
bool UploadEngineTexture(TextureStore *store, Image *image, uint32_t format, uint32_t face, uint32_t mip, const void *pixels);
// Makes everything uploaded so far usable by the GPU (the engine's uploads take effect before its next draw).
bool FlushEngineTextures(TextureStore *store);

// An image made from a description of the renderer's own (the textures Direct3D's CreateTexture2D makes for the
// engine without a GfxImage: the targets' depth buffers). One reference.
Image *CreateStoreImage(TextureStore *store, const ImageDesc *desc);
// A shader resource view of part of `source` (or of the image `source` is a view of): `dxgiFormat` from the image's
// family, mips from `baseMip` (`mips` 0: the rest). It holds a reference to the image, as a Direct3D view holds its
// resource; it has one reference itself. Null when the format can't view the image.
Image *CreateEngineTextureView(TextureStore *store, Image *source, uint32_t dxgiFormat, uint32_t baseMip, uint32_t mips);

// Images are counted as COM objects are: every image starts with one reference; Retain adds one, and Image_Release /
// IUnknown::Release take one away. The image goes once its last reference is released and the frame `frame` it was
// released in has finished.
void RetainEngineTexture(TextureStore *store, Image *image);
void ReleaseEngineTexture(TextureStore *store, Image *image, uint32_t frame);
// Destroys the images released in frames up to and including `finishedFrame`.
void CollectReleasedTextures(TextureStore *store, uint32_t finishedFrame);

uint32_t LiveTextureCount(const TextureStore *store);

// CreateTexture3D with D3D11_USAGE_STAGING and CPU write access (one mip). Null when the format has no Vulkan form or
// the pool is full.
StagingTexture *CreateStagingTexture(TextureStore *store, uint32_t width, uint32_t height, uint32_t depth, uint32_t dxgiFormat);
// A staging texture the GPU copies into for the CPU to read (D3D11_USAGE_STAGING with D3D11_CPU_ACCESS_READ), mapped
// for its whole life like the others; what a copy put there is readable once its frame has finished.
StagingTexture *CreateReadbackTexture(TextureStore *store, uint32_t width, uint32_t height, uint32_t dxgiFormat);
// A 2D texture of one mip the CPU writes, filled from `initial` (rows `initialPitch` bytes apart) or left undefined.
// Released as any engine texture (ReleaseEngineTexture). Null when it can't be made.
Image *CreateDynamicTexture(TextureStore *store, uint32_t width, uint32_t height, uint32_t dxgiFormat, const void *initial, uint32_t initialPitch);
// GetDesc's test the engine makes before writing an image: a CPU-writable texture of this size and format.
bool IsDynamicTexture(const Image *image, uint32_t width, uint32_t height, uint32_t dxgiFormat);
// Map(WRITE_DISCARD): where the CPU writes the texture's next contents and the row pitch; false if it isn't dynamic,
// is mapped already or has no copy free. Safe from any thread.
bool MapDynamicTexture(TextureStore *store, Image *image, void **data, uint32_t *rowPitch);
// Unmap: the contents written since Map become the texture's, from the next thing the render thread records.
void UnmapDynamicTexture(TextureStore *store, Image *image);
// The copies waiting (at most `capacity`), taken off the store as copied in the frame being recorded: for the render
// thread to record (vk_pass.h RecordDynamicUploads).
struct DynamicUpload
{
	Image *image;
	StagingTexture *source;
};
uint32_t TakeDynamicUploads(TextureStore *store, DynamicUpload *uploads, uint32_t capacity);

// Given back once frame `frame` has finished (CollectReleasedTextures), as the GPU may still be copying from or into it
// until then. Safe from any thread.
void ReleaseStagingTexture(TextureStore *store, StagingTexture *texture, uint32_t frame);

}  // namespace gfxvk
#endif  // T6_VULKAN
