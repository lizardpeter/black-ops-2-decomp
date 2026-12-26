// tests/vulkan/device_runner.cpp: the Vulkan renderer's device layer (enhanced/gfx_vk/vk_device.cpp) on a real Vulkan
// device without a display: a headless surface, the swapchain, frames cleared to known colours and read back, the
// swapchain replaced with another size and present mode, and everything destroyed, with the validation layers
// watching when they are installed. Run by tests/vulkan/test_device.py.
//
//   device_runner [--validate]     prints one line per check; exit status 0 only if every check passed
#include "enhanced/gfx_vk/vk_device.h"
#include "enhanced/gfx_vk/vk_memory.h"
#include "enhanced/gfx_vk/vk_resources.h"
#include "enhanced/gfx_vk/vk_sampler.h"
#include "enhanced/gfx_vk/vk_context.h"
#include "enhanced/gfx_vk/vk_pipeline.h"
#include "enhanced/gfx_vk/vk_texture.h"
#include "enhanced/gfx_vk/sweep_table.h"
#include "enhanced/gfx_vk/vk_shader.h"
#include "enhanced/gfx_vk/vk_buffer.h"
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_vk/vk_target.h"
#include "enhanced/gfx_vk/vk_query.h"
#include "enhanced/gfx_vk/vk_pass.h"
#include "enhanced/gfx_vk/vk_model_batch.h"
#include "enhanced/gfx_vk/vk_latch.h"
#include "enhanced/gfx_vk/vk_latency.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <map>
#include <memory>
#include <random>
#include <thread>
#include <vector>

extern "C" VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char *name);

using namespace gfx;

static int g_validationMessages = 0;
static int g_failures = 0;

static VKAPI_ATTR VkBool32 VKAPI_CALL OnDebugMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT,
	const VkDebugUtilsMessengerCallbackDataEXT *data, void *)
{
	if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
	{
		++g_validationMessages;
		std::printf("validation: %s\n", data->pMessage);
	}
	return VK_FALSE;
}

static void Check(bool ok, const char *what)
{
	std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	if (!ok)
		++g_failures;
}

static VkResult CreateHeadlessSurface(const Host *host, VkInstance instance, VkSurfaceKHR *surface)
{
	const PFN_vkCreateHeadlessSurfaceEXT create = reinterpret_cast<PFN_vkCreateHeadlessSurfaceEXT>(host->getInstanceProcAddr(instance, "vkCreateHeadlessSurfaceEXT"));
	if (create == nullptr)
		return VK_ERROR_EXTENSION_NOT_PRESENT;
	VkHeadlessSurfaceCreateInfoEXT info = {};
	info.sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT;
	return create(instance, &info, nullptr, surface);
}

// The late latch's buffers for a test that isn't about them: its draws use the identity.
struct TestLatch
{
	Allocator *allocator = new Allocator;
	Resources *resources = new Resources;
	CameraLatch *latch = new CameraLatch;

	explicit TestLatch(Device *device)
	{
		InitAllocator(allocator, device, 0);
		InitResources(resources, device, allocator, 0);
		Check(CreateLatch(latch, resources), "the camera block's buffers");
	}
	~TestLatch()
	{
		DestroyLatch(latch);
		DestroyResources(resources);
		DestroyAllocator(allocator);
		delete latch;
		delete resources;
		delete allocator;
	}
};

// A buffer the frame's image is copied into, to look at what was drawn.
struct Readback
{
	VkBuffer buffer = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;
	VkDeviceSize size = 0;
};

static bool CreateReadback(Device *device, Readback *readback, VkDeviceSize size)
{
	VkBufferCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	info.size = size;
	info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
	if (device->vk.CreateBuffer(device->handle, &info, nullptr, &readback->buffer) != VK_SUCCESS)
		return false;
	VkMemoryRequirements requirements;
	device->vk.GetBufferMemoryRequirements(device->handle, readback->buffer, &requirements);
	VkMemoryAllocateInfo allocate = {};
	allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocate.allocationSize = requirements.size;
	allocate.memoryTypeIndex = FindMemoryType(device, requirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	if (allocate.memoryTypeIndex == UINT32_MAX || device->vk.AllocateMemory(device->handle, &allocate, nullptr, &readback->memory) != VK_SUCCESS)
		return false;
	readback->size = size;
	return device->vk.BindBufferMemory(device->handle, readback->buffer, readback->memory, 0) == VK_SUCCESS;
}

static void DestroyReadback(Device *device, Readback *readback)
{
	device->vk.DestroyBuffer(device->handle, readback->buffer, nullptr);
	device->vk.FreeMemory(device->handle, readback->memory, nullptr);
	*readback = Readback();
}

// One frame: the whole image cleared to `color` through dynamic rendering, copied to the readback buffer, presented.
static FrameStatus DrawFrame(Device *device, const float color[4], Readback *readback)
{
	VkCommandBuffer commands;
	FrameStatus status = BeginFrame(device, &commands);
	if (status != FRAME_OK)
		return status;
	const uint32_t image = device->imageIndex;
	VkRenderingAttachmentInfo attachment = {};
	attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
	attachment.imageView = device->swapchain.views[image];
	attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	std::memcpy(attachment.clearValue.color.float32, color, sizeof(float) * 4);
	VkRenderingInfo rendering = {};
	rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
	rendering.renderArea.extent = device->swapchain.extent;
	rendering.layerCount = 1;
	rendering.colorAttachmentCount = 1;
	rendering.pColorAttachments = &attachment;
	device->vk.CmdBeginRendering(commands, &rendering);
	device->vk.CmdEndRendering(commands);
	if (readback != nullptr)
	{
		TransitionImage(device, commands, device->swapchain.images[image], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
		VkBufferImageCopy region = {};
		region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		region.imageSubresource.layerCount = 1;
		region.imageExtent = {device->swapchain.extent.width, device->swapchain.extent.height, 1};
		device->vk.CmdCopyImageToBuffer(commands, device->swapchain.images[image], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback->buffer, 1, &region);
		TransitionImage(device, commands, device->swapchain.images[image], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
	}
	return EndFrame(device);
}

// Every pixel of the readback is `color`, in the swapchain's channel order.
static bool ReadbackIs(Device *device, const Readback *readback, const float color[4])
{
	device->vk.DeviceWaitIdle(device->handle);
	void *mapped = nullptr;
	if (device->vk.MapMemory(device->handle, readback->memory, 0, VK_WHOLE_SIZE, 0, &mapped) != VK_SUCCESS)
		return false;
	unsigned char want[4];
	const bool bgra = device->swapchain.format == VK_FORMAT_B8G8R8A8_UNORM;
	for (int c = 0; c < 4; ++c)
		want[c] = static_cast<unsigned char>(color[c == 3 ? 3 : bgra ? 2 - c : c] * 255.0f + 0.5f);
	const unsigned char *pixels = static_cast<const unsigned char *>(mapped);
	const size_t count = static_cast<size_t>(device->swapchain.extent.width) * device->swapchain.extent.height;
	bool same = true;
	for (size_t i = 0; i < count && same; ++i)
		same = std::memcmp(pixels + i * 4, want, 4) == 0;
	device->vk.UnmapMemory(device->handle, readback->memory);
	return same;
}

// A swapchain of the given size and mode, then `frames` frames of different colours, the last one checked.
static void RunSwapchain(Device *device, uint32_t width, uint32_t height, bool vsync, int frames)
{
	char what[160];
	SwapchainDesc desc = {};
	desc.width = width;
	desc.height = height;
	desc.vsync = vsync;
	const bool created = CreateSwapchain(device, &desc);
	std::snprintf(what, sizeof(what), "swapchain %ux%u %s", width, height, vsync ? "v-sync" : "no v-sync");
	Check(created, what);
	if (!created)
		return;
	std::snprintf(what, sizeof(what), "  size %ux%u, %u images, 8-bit UNORM, %s", device->swapchain.extent.width, device->swapchain.extent.height,
		device->swapchain.imageCount, device->swapchain.presentMode == VK_PRESENT_MODE_FIFO_KHR ? "FIFO" : "not FIFO");
	Check(device->swapchain.extent.width == width && device->swapchain.extent.height == height && device->swapchain.imageCount >= 2 &&
		(device->swapchain.format == VK_FORMAT_R8G8B8A8_UNORM || device->swapchain.format == VK_FORMAT_B8G8R8A8_UNORM) &&
		(!vsync || device->swapchain.presentMode == VK_PRESENT_MODE_FIFO_KHR), what);
	Check((device->swapchain.usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0, "  the images can be read back");
	Readback readback;
	if (!CreateReadback(device, &readback, static_cast<VkDeviceSize>(device->swapchain.extent.width) * device->swapchain.extent.height * 4))
	{
		Check(false, "  readback buffer");
		return;
	}
	bool drawn = true;
	float color[4] = {0, 0, 0, 1};
	for (int frame = 0; frame < frames && drawn; ++frame)
	{
		// more frames than slots and images, so every slot and image is used more than once
		color[0] = (frame % 5) / 4.0f;
		color[1] = (frame % 3) / 2.0f;
		color[2] = (frame % 2) / 1.0f;
		drawn = DrawFrame(device, color, &readback) == FRAME_OK;
	}
	std::snprintf(what, sizeof(what), "  %d frames begun, drawn and presented", frames);
	Check(drawn, what);
	Check(drawn && ReadbackIs(device, &readback, color), "  the last frame holds its clear colour in every pixel");
	DestroyReadback(device, &readback);
}

// A buffer with memory from the allocator, filled with a pattern only it has.
struct TestBuffer
{
	VkBuffer buffer;
	Allocation allocation;
	VkDeviceSize size;
	uint32_t seed;
};

static unsigned char PatternByte(uint32_t seed, VkDeviceSize i)
{
	return static_cast<unsigned char>((seed * 2654435761u + static_cast<uint32_t>(i) * 40503u) >> 13);
}

static bool MakeTestBuffer(Device *device, Allocator *allocator, VkDeviceSize size, uint32_t seed, TestBuffer *out)
{
	VkBufferCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	info.size = size;
	// different usages have different alignments on some devices
	info.usage = (seed & 1) != 0 ? VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT : VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
	if (device->vk.CreateBuffer(device->handle, &info, nullptr, &out->buffer) != VK_SUCCESS)
		return false;
	VkMemoryRequirements requirements;
	device->vk.GetBufferMemoryRequirements(device->handle, out->buffer, &requirements);
	if (!Allocate(allocator, &requirements, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &out->allocation) ||
		out->allocation.mapped == nullptr || out->allocation.size < requirements.size || out->allocation.offset % requirements.alignment != 0 ||
		device->vk.BindBufferMemory(device->handle, out->buffer, out->allocation.memory, out->allocation.offset) != VK_SUCCESS)
		return false;
	out->size = size;
	out->seed = seed;
	unsigned char *bytes = static_cast<unsigned char *>(out->allocation.mapped);
	for (VkDeviceSize i = 0; i < size; ++i)
		bytes[i] = PatternByte(seed, i);
	return true;
}

// The buffer still holds its own pattern (nothing else was given its bytes); then it and its memory are freed.
static bool CheckAndFreeTestBuffer(Device *device, Allocator *allocator, TestBuffer *buffer)
{
	const unsigned char *bytes = static_cast<const unsigned char *>(buffer->allocation.mapped);
	bool intact = true;
	for (VkDeviceSize i = 0; i < buffer->size && intact; ++i)
		intact = bytes[i] == PatternByte(buffer->seed, i);
	device->vk.DestroyBuffer(device->handle, buffer->buffer, nullptr);
	Free(allocator, &buffer->allocation);
	return intact && buffer->allocation.range == MEMORY_NO_RANGE;
}

// No two live allocations share a byte of the same device memory.
static bool NoOverlap(const std::vector<TestBuffer> &live)
{
	std::map<VkDeviceMemory, std::map<VkDeviceSize, VkDeviceSize>> taken;
	for (const TestBuffer &buffer : live)
	{
		auto &ranges = taken[buffer.allocation.memory];
		auto after = ranges.lower_bound(buffer.allocation.offset);
		if (after != ranges.end() && after->first < buffer.allocation.offset + buffer.allocation.size)
			return false;
		if (after != ranges.begin() && std::prev(after)->first + std::prev(after)->second > buffer.allocation.offset)
			return false;
		ranges[buffer.allocation.offset] = buffer.allocation.size;
	}
	return true;
}

static void RunMemory(Device *device)
{
	// small blocks, so a few thousand buffers make many of them and some requests need a block of their own
	std::unique_ptr<Allocator> allocator(new Allocator);
	InitAllocator(allocator.get(), device, 1u << 20);
	std::mt19937 random(20121113);
	std::vector<TestBuffer> live;
	bool made = true, intact = true, apart = true;
	uint32_t peakBlocks = 0;
	for (int step = 0; step < 6000 && made; ++step)
	{
		const bool allocate = live.empty() || random() % 100 < (step < 3000 ? 62u : 38u);
		if (allocate)
		{
			const uint32_t kind = random() % 100;
			const VkDeviceSize size = kind < 70 ? 1 + random() % 4096 : kind < 97 ? 1 + random() % 200000 : 600000 + random() % 900000;
			TestBuffer buffer = {};
			made = MakeTestBuffer(device, allocator.get(), size, static_cast<uint32_t>(step) + 1, &buffer);
			if (made)
				live.push_back(buffer);
		}
		else
		{
			const size_t index = random() % live.size();
			intact = CheckAndFreeTestBuffer(device, allocator.get(), &live[index]) && intact;
			live[index] = live.back();
			live.pop_back();
		}
		if (step % 500 == 499)
			apart = apart && NoOverlap(live);
		if (allocator->stats.blocks > peakBlocks)
			peakBlocks = allocator->stats.blocks;
	}
	char what[160];
	std::snprintf(what, sizeof(what), "memory: 6000 random allocations and frees (%zu live at the end, up to %u blocks)", live.size(), peakBlocks);
	Check(made && peakBlocks > 4, what);
	Check(apart && NoOverlap(live), "  no two live allocations overlap");
	Check(allocator->stats.allocations == live.size() && allocator->stats.used <= allocator->stats.reserved, "  the allocator's counts agree");
	for (TestBuffer &buffer : live)
		intact = CheckAndFreeTestBuffer(device, allocator.get(), &buffer) && intact;
	Check(intact, "  every buffer kept its own bytes until it was freed");
	Check(allocator->stats.blocks == 0 && allocator->stats.reserved == 0 && allocator->stats.allocations == 0 && allocator->stats.used == 0,
		"  everything freed: no block left with the device");

	// the loader's threads allocate at once
	bool threadsOk[4] = {false, false, false, false};
	std::vector<std::thread> threads;
	for (int t = 0; t < 4; ++t)
	{
		threads.emplace_back([&, t] {
			std::mt19937 threadRandom(1000 + t);
			std::vector<TestBuffer> mine;
			bool ok = true;
			for (int step = 0; step < 1500 && ok; ++step)
			{
				if (mine.empty() || threadRandom() % 100 < 55)
				{
					TestBuffer buffer = {};
					ok = MakeTestBuffer(device, allocator.get(), 1 + threadRandom() % 60000, static_cast<uint32_t>(t * 100000 + step + 1), &buffer);
					if (ok)
						mine.push_back(buffer);
				}
				else
				{
					const size_t index = threadRandom() % mine.size();
					ok = CheckAndFreeTestBuffer(device, allocator.get(), &mine[index]);
					mine[index] = mine.back();
					mine.pop_back();
				}
			}
			for (TestBuffer &buffer : mine)
				ok = CheckAndFreeTestBuffer(device, allocator.get(), &buffer) && ok;
			threadsOk[t] = ok;
		});
	}
	for (std::thread &thread : threads)
		thread.join();
	Check(threadsOk[0] && threadsOk[1] && threadsOk[2] && threadsOk[3], "  four threads allocating and freeing at once, every buffer intact");
	Check(allocator->stats.blocks == 0 && allocator->stats.allocations == 0, "  and nothing left afterwards");

	// what is still allocated when the allocator goes is freed with it
	TestBuffer left = {};
	const bool leftMade = MakeTestBuffer(device, allocator.get(), 5000, 7, &left);
	if (leftMade)
		device->vk.DestroyBuffer(device->handle, left.buffer, nullptr);
	DestroyAllocator(allocator.get());
	Check(leftMade && allocator->device == nullptr, "  the allocator destroyed with an allocation outstanding");
}

// -- images and buffers (vk_resources.cpp)

// Uploads every subresource of `image` from random data laid out with padded pitches, reads each back and compares it
// byte for byte (copies are exact, block-compressed formats included).
static bool RoundTrip(Resources *resources, Image *image, std::mt19937 &random)
{
	bool same = true;
	std::vector<std::vector<unsigned char>> expected;
	for (uint32_t layer = 0; layer < image->layers; ++layer)
	{
		for (uint32_t mip = 0; mip < image->desc.mips; ++mip)
		{
			uint32_t rowBytes, rows, slices;
			SubresourceSize(image, mip, &rowBytes, &rows, &slices);
			const uint32_t rowPitch = rowBytes + (random() % 3) * 16;
			const uint32_t slicePitch = rowPitch * rows + (random() % 2) * 64;
			std::vector<unsigned char> source(static_cast<size_t>(slicePitch) * slices, 0xEE);
			std::vector<unsigned char> packed;
			for (uint32_t z = 0; z < slices; ++z)
				for (uint32_t y = 0; y < rows; ++y)
					for (uint32_t x = 0; x < rowBytes; ++x)
					{
						const unsigned char byte = static_cast<unsigned char>(random());
						source[static_cast<size_t>(z) * slicePitch + static_cast<size_t>(y) * rowPitch + x] = byte;
						packed.push_back(byte);
					}
			if (!UploadImage(resources, image, mip, layer, source.data(), rowPitch, slicePitch))
				return false;
			expected.push_back(packed);
		}
	}
	// read back only once every upload is in (the batch may have been split along the way)
	size_t index = 0;
	for (uint32_t layer = 0; layer < image->layers; ++layer)
	{
		for (uint32_t mip = 0; mip < image->desc.mips; ++mip, ++index)
		{
			std::vector<unsigned char> got(expected[index].size(), 0);
			if (!ReadImage(resources, image, mip, layer, got.data()))
				return false;
			same &= got == expected[index];
		}
	}
	return same && image->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

static uint32_t FullMipCount(uint32_t width, uint32_t height, uint32_t depth)
{
	uint32_t largest = std::max(width, std::max(height, depth)), mips = 1;
	while (largest > 1)
	{
		largest >>= 1;
		++mips;
	}
	return mips;
}

static void RunResources(Device *device)
{
	std::printf("-- images and buffers\n");
	// the formats the engine uses: the zones' textures (Image_GetCardMemoryAmountForMipLevel's cases), and
	// R_InitRenderTargets' targets with their depth families
	const uint32_t engineFormats[] = {10, 28, 65, 71, 74, 77, 83, 11, 27, 35, 85, 19, 20, 21, 39, 40, 44, 45, 46};
	bool described = true;
	for (uint32_t format : engineFormats)
	{
		FormatInfo info;
		described &= DescribeDxgiFormat(format, &info) && info.format != VK_FORMAT_UNDEFINED;
	}
	Check(described, "every format the engine uses has a Vulkan form");
	FormatInfo info;
	Check(!DescribeDxgiFormat(0, &info) && !DescribeDxgiFormat(5, &info) && !DescribeDxgiFormat(200, &info), "unknown formats refused");
	Check(DescribeDxgiFormat(39, &info) && info.depth && DescribeDxgiFormat(41, &info) && !info.depth, "R32_TYPELESS is depth, R32_FLOAT colour");

	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	Check(InitResources(resources, device, allocator, 0), "upload context made");
	const uint32_t allocationsAtStart = allocator->stats.allocations;
	std::mt19937 random(6);

	// 2D textures in the sampled formats, odd sizes, every mip
	const uint32_t sampled[] = {28, 10, 65, 71, 74, 77, 83, 80, 98, 85, 87, 24, 26, 61, 49, 35};
	bool allRoundTrip = true;
	for (uint32_t format : sampled)
	{
		ImageDesc desc = {};
		desc.type = IMAGE_2D;
		desc.width = 37 + format % 5;
		desc.height = 21 + format % 7;
		desc.depth = 1;
		desc.mips = FullMipCount(desc.width, desc.height, 1);
		desc.dxgiFormat = format;
		desc.samples = 1;
		desc.usage = IMAGE_SAMPLED;
		Image image;
		const bool ok = CreateImage(resources, &desc, &image) && RoundTrip(resources, &image, random);
		if (!ok)
			std::printf("     format %u failed\n", format);
		allRoundTrip &= ok;
		DestroyImage(resources, &image);
	}
	Check(allRoundTrip, "2D textures in 16 formats, every mip uploaded with padded rows and read back exactly");

	ImageDesc cubeDesc = {IMAGE_CUBE, 16, 16, 1, 5, 28, 1, IMAGE_SAMPLED};
	Image cube;
	Check(CreateImage(resources, &cubeDesc, &cube) && cube.layers == 6 && RoundTrip(resources, &cube, random), "a cube: six faces, five mips");
	DestroyImage(resources, &cube);
	ImageDesc volumeDesc = {IMAGE_3D, 8, 8, 4, 4, 28, 1, IMAGE_SAMPLED};
	Image volume;
	Check(CreateImage(resources, &volumeDesc, &volume) && RoundTrip(resources, &volume, random), "a volume: slices with a padded slice pitch");
	DestroyImage(resources, &volume);
	ImageDesc alphaDesc = {IMAGE_2D, 4, 4, 1, 1, 65, 1, IMAGE_SAMPLED};
	Image alpha;
	Check(CreateImage(resources, &alphaDesc, &alpha) && alpha.format == VK_FORMAT_R8_UNORM && alpha.view != VK_NULL_HANDLE, "A8_UNORM kept as R8 behind a swizzled view");
	DestroyImage(resources, &alpha);

	// a small staging buffer: one image's rows go up in many batches, and a row bigger than the buffer is refused
	Resources *small = new Resources;
	Check(InitResources(small, device, allocator, 4096), "a 4 KB upload context");
	ImageDesc bigDesc = {IMAGE_2D, 256, 64, 1, 3, 28, 1, IMAGE_SAMPLED};
	Image big;
	Check(CreateImage(small, &bigDesc, &big) && RoundTrip(small, &big, random), "a 64 KB mip through 4 KB of staging, a row of blocks at a time");
	DestroyImage(small, &big);
	ImageDesc wideDesc = {IMAGE_2D, 2048, 2, 1, 1, 28, 1, IMAGE_SAMPLED};
	Image wide;
	std::vector<unsigned char> wideData(2048 * 4 * 2, 1);
	Check(CreateImage(small, &wideDesc, &wide) && !UploadImage(small, &wide, 0, 0, wideData.data(), 2048 * 4, 0), "a row bigger than the staging buffer refused");
	DestroyImage(small, &wide);

	// buffers: a static one through 4 KB of staging in pieces, copied out and compared; a dynamic one written directly
	{
		std::vector<unsigned char> data(300000);
		for (unsigned char &byte : data)
			byte = static_cast<unsigned char>(random());
		BufferDesc staticDesc = {data.size(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, BUFFER_STATIC};
		BufferDesc readDesc = {data.size(), 0, BUFFER_READBACK};
		Buffer vertices = {}, readback = {};
		bool ok = CreateBuffer(small, &staticDesc, &vertices) && CreateBuffer(small, &readDesc, &readback)
			&& UploadBuffer(small, &vertices, 0, data.data(), data.size()) && UploadBuffer(small, &vertices, 1000, data.data(), 999)
			&& CopyBuffer(small, &vertices, 0, &readback, 0, data.size()) && FlushUploads(small);
		std::vector<unsigned char> expected = data;
		std::memcpy(expected.data() + 1000, data.data(), 999);
		ok = ok && std::memcmp(readback.memory.mapped, expected.data(), data.size()) == 0;
		Check(ok, "a static vertex buffer filled through staging in pieces, copied back exactly");
		Check(!UploadBuffer(small, &vertices, data.size() - 10, data.data(), 11), "a write past a buffer's end refused");
		DestroyBuffer(small, &vertices);
		DestroyBuffer(small, &readback);
		BufferDesc dynamicDesc = {65536, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, BUFFER_DYNAMIC};
		Buffer constants = {};
		ok = CreateBuffer(small, &dynamicDesc, &constants) && constants.memory.mapped != nullptr
			&& UploadBuffer(small, &constants, 64, data.data(), 256) && std::memcmp(static_cast<unsigned char *>(constants.memory.mapped) + 64, data.data(), 256) == 0;
		Check(ok, "a dynamic constant buffer mapped and written directly");
		DestroyBuffer(small, &constants);
	}

	// render targets as R_InitRenderTargets makes them: colour (typeless and typed), the three depth families, and
	// a multisampled colour target
	struct Target { uint32_t format; uint32_t usage; uint32_t samples; const char *what; };
	const Target targets[] = {
		{27, IMAGE_COLOR_TARGET | IMAGE_SAMPLED, 1, "R8G8B8A8_TYPELESS colour target"},
		{10, IMAGE_COLOR_TARGET | IMAGE_SAMPLED, 1, "R16G16B16A16_FLOAT colour target"},
		{19, IMAGE_DEPTH_TARGET | IMAGE_SAMPLED, 1, "R32G8X24_TYPELESS depth (D32S8)"},
		{39, IMAGE_DEPTH_TARGET | IMAGE_SAMPLED, 1, "R32_TYPELESS depth (D32)"},
		{44, IMAGE_DEPTH_TARGET | IMAGE_SAMPLED, 1, "R24G8_TYPELESS depth (D24S8, or D32S8 where missing)"},
		{28, IMAGE_COLOR_TARGET, 4, "4x multisampled colour target"},
	};
	for (const Target &target : targets)
	{
		ImageDesc desc = {IMAGE_2D, 320, 180, 1, 1, target.format, target.samples, target.usage};
		Image image;
		const bool made = CreateImage(resources, &desc, &image);
		const bool views = made && image.targetView != VK_NULL_HANDLE && ((target.usage & IMAGE_SAMPLED) == 0 || image.view != VK_NULL_HANDLE);
		char line[160];
		std::snprintf(line, sizeof(line), "%s made with its views", target.what);
		Check(views, line);
		DestroyImage(resources, &image);
	}
	ImageDesc unusable = {IMAGE_2D, 64, 64, 1, 1, 71, 1, IMAGE_COLOR_TARGET};
	Image refused;
	Check(!CreateImage(resources, &unusable, &refused) && refused.handle == VK_NULL_HANDLE, "a BC1 colour target refused");

	// the engine's threads at once on one upload context, as its loading threads make textures and buffers while the
	// render thread flushes: four threads uploading images and static buffers through the 4 KB staging buffer (so the
	// batch fills and is submitted all the time) and reading them back, and one more flushing. A batch begun again
	// while another thread's submission of it runs is what the validation layers catch (vkResetCommandPool on a
	// command buffer in use) and what crashed the game's queue on lavapipe.
	{
		bool threadsOk[4] = {false, false, false, false};
		volatile bool uploading = true;
		std::vector<std::thread> threads;
		for (int t = 0; t < 4; ++t)
		{
			threads.emplace_back([&, t] {
				std::mt19937 threadRandom(2000 + t);
				bool ok = true;
				for (int step = 0; step < 6 && ok; ++step)
				{
					const uint32_t formats[] = {28, 71, 10};
					const uint32_t format = formats[(t + step) % 3];
					ImageDesc desc = {IMAGE_2D, 64u << (step % 2), 64, 1, FullMipCount(64u << (step % 2), 64, 1), format, 1, IMAGE_SAMPLED};
					Image image;
					ok = CreateImage(small, &desc, &image) && RoundTrip(small, &image, threadRandom);
					DestroyImage(small, &image);
					std::vector<unsigned char> data(20000 + 1000 * t);
					for (unsigned char &byte : data)
						byte = static_cast<unsigned char>(threadRandom());
					BufferDesc staticDesc = {data.size(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, BUFFER_STATIC};
					BufferDesc readDesc = {data.size(), 0, BUFFER_READBACK};
					Buffer vertices = {}, readback = {};
					ok = ok && CreateBuffer(small, &staticDesc, &vertices) && CreateBuffer(small, &readDesc, &readback)
						&& UploadBuffer(small, &vertices, 0, data.data(), data.size())
						&& CopyBuffer(small, &vertices, 0, &readback, 0, data.size()) && FlushUploads(small)
						&& std::memcmp(readback.memory.mapped, data.data(), data.size()) == 0;
					DestroyBuffer(small, &vertices);
					DestroyBuffer(small, &readback);
				}
				threadsOk[t] = ok;
			});
		}
		std::thread flusher([&] {
			while (uploading)
				FlushUploads(small);
		});
		for (std::thread &thread : threads)
			thread.join();
		uploading = false;
		flusher.join();
		Check(threadsOk[0] && threadsOk[1] && threadsOk[2] && threadsOk[3],
			"four threads uploading images and buffers through one 4 KB staging buffer while another flushes, all intact");
	}

	DestroyResources(small);
	delete small;
	Check(allocator->stats.allocations == allocationsAtStart, "every image and buffer gave its memory back");
	DestroyResources(resources);
	delete resources;
	DestroyAllocator(allocator);
	delete allocator;
}

// -- samplers (vk_sampler.cpp)

static void RunSamplers(Device *device)
{
	std::printf("-- samplers\n");
	SamplerTable *table = new SamplerTable;
	const bool made = CreateSamplers(table, device);
	Check(made, "every sampler state at every quality made");
	if (!made)
	{
		delete table;
		return;
	}
	bool all = true;
	for (uint32_t q = 0; q < SAMPLER_QUALITIES; ++q)
		for (uint32_t s = 0; s < SAMPLER_STATES; ++s)
			all &= GetSamplerIndex(table, q, s) < table->uniqueCount && GetSampler(table, q, s) != VK_NULL_HANDLE;
	char line[160];
	std::snprintf(line, sizeof(line), "768 states share %u samplers", table->uniqueCount);
	Check(all && table->uniqueCount > 4 && table->uniqueCount < SAMPLER_MAX_UNIQUE, line);
	VkSamplerCreateInfo info;
	DescribeSampler(device, 0, 0x00, &info);
	Check(info.magFilter == VK_FILTER_NEAREST && info.minFilter == VK_FILTER_NEAREST && info.mipmapMode == VK_SAMPLER_MIPMAP_MODE_NEAREST
		&& info.addressModeU == VK_SAMPLER_ADDRESS_MODE_REPEAT && !info.compareEnable, "state 0: point everywhere, wrapping");
	DescribeSampler(device, 0, 0x10, &info);
	Check(info.magFilter == VK_FILTER_NEAREST && info.mipmapMode == VK_SAMPLER_MIPMAP_MODE_LINEAR, "bit 4: linear between mips");
	DescribeSampler(device, 1, 0x02, &info);
	Check(SamplerFilter(1, 0x02) == 0x14 && info.magFilter == VK_FILTER_LINEAR && info.minFilter == VK_FILTER_LINEAR
		&& info.mipmapMode == VK_SAMPLER_MIPMAP_MODE_NEAREST && !info.anisotropyEnable, "filter 2: bilinear (D3D11 0x14)");
	DescribeSampler(device, 2, 0x13, &info);
	const bool anisotropic = SamplerFilter(2, 0x13) == 0x55 && info.magFilter == VK_FILTER_LINEAR && info.mipmapMode == VK_SAMPLER_MIPMAP_MODE_LINEAR
		&& (device->samplerAnisotropy ? info.anisotropyEnable && info.maxAnisotropy == std::min(4.0f, device->properties.limits.maxSamplerAnisotropy)
			: !info.anisotropyEnable);
	Check(anisotropic, "filter 3 at quality 2: anisotropic, 4x (D3D11 0x55)");
	DescribeSampler(device, 0, 0x05, &info);
	Check(SamplerFilter(0, 0x05) == 0x95 && info.compareEnable && info.compareOp == VK_COMPARE_OP_GREATER && info.magFilter == VK_FILTER_LINEAR,
		"filter 5: the shadow comparison, GREATER (D3D11 0x95)");
	DescribeSampler(device, 1, 0xA0, &info);
	Check(info.addressModeU == VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE && info.addressModeV == VK_SAMPLER_ADDRESS_MODE_REPEAT
		&& info.addressModeW == VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, "bits 5-7: clamp or wrap per axis");
	Check(GetSampler(table, 0, 0x00) == GetSampler(table, 2, 0x00) && GetSampler(table, 0, 0x20) != GetSampler(table, 0, 0x00),
		"the same description is one sampler, a different one another");
	Check(GetSampler(table, 7, 0x10) == GetSampler(table, 2, 0x10), "a quality above 2 is 2");
	DestroySamplers(table);
	delete table;
}

// -- command contexts (vk_context.cpp)

static bool SubmitAndWait(Device *device, VkCommandBuffer commands)
{
	VkFenceCreateInfo fenceInfo = {};
	fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	VkFence fence;
	if (device->vk.CreateFence(device->handle, &fenceInfo, nullptr, &fence) != VK_SUCCESS)
		return false;
	VkSubmitInfo submit = {};
	submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &commands;
	const bool ok = device->vk.QueueSubmit(device->queue, 1, &submit, fence) == VK_SUCCESS
		&& device->vk.WaitForFences(device->handle, 1, &fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS;
	device->vk.DestroyFence(device->handle, fence, nullptr);
	return ok;
}

static void RunContexts(Device *device)
{
	std::printf("-- command contexts\n");
	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	const uint32_t allocationsAtStart = allocator->stats.allocations;
	enum { WORKERS = 4 };
	CommandContext immediate;
	CommandContext workers[WORKERS];
	bool made = CreateContext(&immediate, device, resources, CONTEXT_IMMEDIATE, 0);
	for (CommandContext &worker : workers)
		made &= CreateContext(&worker, device, resources, CONTEXT_DEFERRED, 4096);
	Check(made, "an immediate context and four deferred ones");

	// outside a pass: each worker, on its own thread, writes constants and copies them into its quarter of a buffer
	const VkDeviceSize QUARTER = 2048;
	BufferDesc readDesc = {QUARTER * WORKERS, 0, BUFFER_READBACK};
	Buffer readback = {};
	CreateBuffer(resources, &readDesc, &readback);
	bool recorded[WORKERS] = {};
	std::vector<std::thread> threads;
	for (uint32_t w = 0; w < WORKERS; ++w)
	{
		threads.emplace_back([&, w] {
			CommandContext *context = &workers[w];
			VkCommandBuffer commands = BeginContext(context, 0, nullptr);
			bool ok = commands != VK_NULL_HANDLE;
			for (uint32_t piece = 0; ok && piece < 4; ++piece)
			{
				Constants constants;
				ok = AllocateConstants(context, QUARTER / 4, &constants) && constants.offset % context->alignment == 0;
				if (!ok)
					break;
				std::memset(constants.data, static_cast<int>(0x10 * w + piece), QUARTER / 4);
				VkBufferCopy region = {constants.offset, QUARTER * w + piece * (QUARTER / 4), QUARTER / 4};
				device->vk.CmdCopyBuffer(commands, constants.buffer, readback.handle, 1, &region);
			}
			recorded[w] = ok && EndContext(context);
		});
	}
	for (std::thread &thread : threads)
		thread.join();
	threads.clear();
	VkCommandBuffer primary = BeginContext(&immediate, 0, nullptr);
	VkCommandBuffer secondaries[WORKERS];
	for (uint32_t w = 0; w < WORKERS; ++w)
		secondaries[w] = workers[w].commands[0];
	device->vk.CmdExecuteCommands(primary, WORKERS, secondaries);
	bool ok = recorded[0] && recorded[1] && recorded[2] && recorded[3] && EndContext(&immediate) && SubmitAndWait(device, primary);
	for (uint32_t w = 0; ok && w < WORKERS; ++w)
		for (uint32_t piece = 0; piece < 4; ++piece)
			for (VkDeviceSize i = 0; i < QUARTER / 4; ++i)
				ok &= static_cast<unsigned char *>(readback.memory.mapped)[QUARTER * w + piece * (QUARTER / 4) + i] == 0x10 * w + piece;
	Check(ok, "four threads record at once; their constants arrive where each copied them");
	DestroyBuffer(resources, &readback);

	// inside a pass: four workers clear narrowing columns of one colour target; executed in order, each covers the
	// last, so the columns read 3, 2, 1, 0 from the left only if the engine's order was kept
	ImageDesc targetDesc = {IMAGE_2D, 64, 32, 1, 1, 28, 1, IMAGE_COLOR_TARGET};
	Image target;
	ok = CreateImage(resources, &targetDesc, &target);
	PassFormats pass = {};
	pass.colorCount = 1;
	pass.colors[0] = target.format;
	pass.samples = VK_SAMPLE_COUNT_1_BIT;
	for (uint32_t w = 0; w < WORKERS; ++w)
	{
		threads.emplace_back([&, w] {
			VkCommandBuffer commands = BeginContext(&workers[w], 1, &pass);
			if (commands == VK_NULL_HANDLE)
			{
				recorded[w] = false;
				return;
			}
			VkClearAttachment clear = {};
			clear.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			clear.colorAttachment = 0;
			clear.clearValue.color.float32[0] = w / 3.0f;
			clear.clearValue.color.float32[3] = 1.0f;
			VkClearRect rect = {};
			rect.rect.extent.width = (WORKERS - w) * 16;
			rect.rect.extent.height = 32;
			rect.layerCount = 1;
			device->vk.CmdClearAttachments(commands, 1, &clear, 1, &rect);
			recorded[w] = EndContext(&workers[w]);
		});
	}
	for (std::thread &thread : threads)
		thread.join();
	primary = BeginContext(&immediate, 1, nullptr);
	ok &= primary != VK_NULL_HANDLE;
	if (ok)
	{
		TransitionImage(device, primary, target.handle, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		VkRenderingAttachmentInfo color = {};
		color.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
		color.imageView = target.targetView;
		color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		VkRenderingInfo rendering = {};
		rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
		rendering.flags = VK_RENDERING_CONTENTS_SECONDARY_COMMAND_BUFFERS_BIT;
		rendering.renderArea.extent = {64, 32};
		rendering.layerCount = 1;
		rendering.colorAttachmentCount = 1;
		rendering.pColorAttachments = &color;
		device->vk.CmdBeginRendering(primary, &rendering);
		for (uint32_t w = 0; w < WORKERS; ++w)
			secondaries[w] = workers[w].commands[1];
		device->vk.CmdExecuteCommands(primary, WORKERS, secondaries);
		device->vk.CmdEndRendering(primary);
		TransitionImage(device, primary, target.handle, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
		ok = recorded[0] && recorded[1] && recorded[2] && recorded[3] && EndContext(&immediate) && SubmitAndWait(device, primary);
	}
	target.layout = VK_IMAGE_LAYOUT_GENERAL;
	std::vector<unsigned char> pixels(64 * 32 * 4);
	ok = ok && ReadImage(resources, &target, 0, 0, pixels.data());
	for (uint32_t y = 0; ok && y < 32; ++y)
		for (uint32_t x = 0; x < 64; ++x)
		{
			const uint32_t expected = 3 - x / 16;
			const unsigned char red = pixels[(y * 64 + x) * 4];
			ok &= red == static_cast<unsigned char>(expected / 3.0f * 255.0f + 0.5f) && pixels[(y * 64 + x) * 4 + 3] == 255;
		}
	Check(ok, "four secondaries drawn inside one pass, executed in the engine's order");
	DestroyImage(resources, &target);

	// a ring that fills moves on to a larger buffer, and the slot's next frame reuses what it has
	CommandContext small;
	ok = CreateContext(&small, device, resources, CONTEXT_IMMEDIATE, 256);
	std::vector<std::pair<unsigned char *, uint32_t>> blocks;
	ok = ok && BeginContext(&small, 0, nullptr) != VK_NULL_HANDLE;
	for (uint32_t i = 0; ok && i < 12; ++i)
	{
		Constants constants;
		ok = AllocateConstants(&small, 200 + i * 40, &constants) && constants.offset % small.alignment == 0;
		if (ok)
		{
			std::memset(constants.data, static_cast<int>(i + 1), 200 + i * 40);
			blocks.push_back({static_cast<unsigned char *>(constants.data), 200 + i * 40});
		}
	}
	for (uint32_t i = 0; ok && i < blocks.size(); ++i)
		for (uint32_t b = 0; b < blocks[i].second; ++b)
			ok &= blocks[i].first[b] == i + 1;
	const uint32_t grown = small.rings[0].count;
	ok = ok && EndContext(&small) && grown > 1;
	Check(ok, "a full ring grows (every allocation aligned and its own)");
	ok = BeginContext(&small, 0, nullptr) != VK_NULL_HANDLE;
	for (uint32_t i = 0; ok && i < 12; ++i)
	{
		Constants constants;
		ok = AllocateConstants(&small, 200 + i * 40, &constants);
	}
	ok = ok && EndContext(&small) && small.rings[0].count == grown;
	Check(ok, "the slot's next frame reuses the grown ring");
	Constants none;
	Check(!AllocateConstants(&small, 16, &none), "no constants outside recording");
	DestroyContext(&small);

	DestroyContext(&immediate);
	for (CommandContext &worker : workers)
		DestroyContext(&worker);
	Check(allocator->stats.allocations == allocationsAtStart, "every ring buffer gave its memory back");
	DestroyResources(resources);
	delete resources;
	DestroyAllocator(allocator);
	delete allocator;
}

// -- pipelines (vk_pipeline.cpp)

static std::vector<uint32_t> ReadSpirv(const std::string &path)
{
	std::ifstream file(path, std::ios::binary);
	std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	std::vector<uint32_t> words(bytes.size() / 4);
	if (!words.empty())
		std::memcpy(words.data(), bytes.data(), words.size() * 4);
	return words;
}

// State bits as the engine's materials carry them (GfxStateBits.loadBits)
enum : uint32_t
{
	WRITE_RGBA = 0x18000000u,
	CULL_NONE = 0u << 14,
	CULL_BACK = 2u << 14,   // CULL_TABLE[2] = D3D11_CULL_BACK
	CULL_FRONT = 3u << 14,  // CULL_TABLE[3] = D3D11_CULL_FRONT
	// SRC_ALPHA, INV_SRC_ALPHA, ADD for colour; ONE, ZERO, ADD for alpha
	ALPHA_BLEND = 5u | (6u << 4) | (1u << 8) | (2u << 16) | (1u << 20) | (1u << 24),
	NO_DEPTH = 2u,                      // bits1 bit 1: depth off
	DEPTH_GREATER_WRITE = 1u | (1u << 2),  // write, DEPTH_TEST_TABLE[1] = GREATER
};

struct DrawTest
{
	Device *device;
	Resources *resources;
	CommandContext *context;
	PipelineLayout *layout;
	PipelineCache *cache;
	SamplerTable *samplers;
	VkShaderModule vertex, pixel;
	VertexLayout vertexLayout;
	Buffer quad;
	Image texture;
	Image color;
	Image depth;
};

static void DepthBarrier(Device *device, VkCommandBuffer commands, VkImage image, VkImageLayout from, VkImageLayout to)
{
	VkImageMemoryBarrier2 barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
	barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	barrier.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
	barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
	barrier.oldLayout = from;
	barrier.newLayout = to;
	barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image;
	barrier.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
	VkDependencyInfo dependency = {};
	dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	dependency.imageMemoryBarrierCount = 1;
	dependency.pImageMemoryBarriers = &barrier;
	device->vk.CmdPipelineBarrier2(commands, &dependency);
}

struct Quad
{
	uint32_t bits0, bits1;
	float offset[4];  // x, y, depth
	float tint[4];
};

// Clears the target to `clear`, draws the quads in order with their own pipelines, and reads the target back.
static bool Draw(DrawTest *test, const float clear[4], const Quad *quads, uint32_t count, std::vector<unsigned char> *pixels, bool withDepth)
{
	Device *device = test->device;
	PassFormats pass = {};
	pass.colorCount = 1;
	pass.colors[0] = test->color.format;
	pass.depth = withDepth ? test->depth.format : VK_FORMAT_UNDEFINED;
	pass.samples = VK_SAMPLE_COUNT_1_BIT;
	std::vector<VkPipeline> pipelines(count, VK_NULL_HANDLE);
	for (uint32_t i = 0; i < count; ++i)
	{
		PipelineDesc desc = {};
		desc.vertex = test->vertex;
		desc.pixel = test->pixel;
		desc.vertexLayout = &test->vertexLayout;
		desc.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		desc.stateBits0 = quads[i].bits0;
		desc.stateBits1 = quads[i].bits1;
		desc.pass = pass;
		if (!CreatePipeline(test->cache, test->layout, &desc, &pipelines[i]))
			return false;
	}
	VkCommandBuffer commands = BeginContext(test->context, 0, nullptr);
	bool ok = commands != VK_NULL_HANDLE;
	if (ok)
	{
		const uint32_t width = test->color.desc.width, height = test->color.desc.height;
		TransitionImage(device, commands, test->color.handle, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		if (withDepth)
			DepthBarrier(device, commands, test->depth.handle, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
		VkRenderingAttachmentInfo color = {};
		color.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
		color.imageView = test->color.targetView;
		color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		std::memcpy(color.clearValue.color.float32, clear, 16);
		VkRenderingAttachmentInfo depth = color;
		depth.imageView = test->depth.targetView;
		depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
		depth.clearValue.depthStencil = {0.0f, 0};  // reversed depth: far is 0
		depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		VkRenderingInfo rendering = {};
		rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
		rendering.renderArea.extent = {width, height};
		rendering.layerCount = 1;
		rendering.colorAttachmentCount = 1;
		rendering.pColorAttachments = &color;
		rendering.pDepthAttachment = withDepth ? &depth : nullptr;
		device->vk.CmdBeginRendering(commands, &rendering);
		// Direct3D's viewport: y down from the top, as a flipped Vulkan viewport
		VkViewport viewport = {0.0f, static_cast<float>(height), static_cast<float>(width), -static_cast<float>(height), 0.0f, 1.0f};
		VkRect2D scissor = {{0, 0}, {width, height}};
		VkSampler bound[PIPELINE_SAMPLERS] = {};
		bound[0] = GetSampler(test->samplers, 0, 0x00);  // point, wrapping
		const VkDescriptorSet samplerSet = SamplerSet(test->layout, bound);
		ok = samplerSet != VK_NULL_HANDLE;
		for (uint32_t i = 0; ok && i < count; ++i)
		{
			device->vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[i]);
			device->vk.CmdSetViewport(commands, 0, 1, &viewport);
			device->vk.CmdSetScissor(commands, 0, 1, &scissor);
			device->vk.CmdSetDepthBias(commands, 0.0f, 0.0f, 0.0f);
			device->vk.CmdSetStencilReference(commands, VK_STENCIL_FACE_FRONT_AND_BACK, 0);
			device->vk.CmdSetStencilWriteMask(commands, VK_STENCIL_FACE_FRONT_AND_BACK, 0xFF);
			Constants placement, tint;
			ok = AllocateConstants(test->context, 16, &placement) && AllocateConstants(test->context, 16, &tint);
			if (!ok)
				break;
			std::memcpy(placement.data, quads[i].offset, 16);
			std::memcpy(tint.data, quads[i].tint, 16);
			PushConstantBuffer(test->layout, commands, 0, placement.buffer, placement.offset, 16);
			PushConstantBuffer(test->layout, commands, 1, tint.buffer, tint.offset, 16);
			PushTexture(test->layout, commands, 0, test->texture.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
			BindSamplerSet(test->layout, commands, samplerSet);
			const VkDeviceSize zero = 0, stride = 16;
			device->vk.CmdBindVertexBuffers2(commands, 0, 1, &test->quad.handle, &zero, nullptr, &stride);
			device->vk.CmdDraw(commands, 6, 1, 0, 0);
		}
		device->vk.CmdEndRendering(commands);
		TransitionImage(device, commands, test->color.handle, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
		ok = EndContext(test->context) && ok && SubmitAndWait(device, commands);
	}
	for (VkPipeline pipeline : pipelines)
		device->vk.DestroyPipeline(device->handle, pipeline, nullptr);
	test->color.layout = VK_IMAGE_LAYOUT_GENERAL;
	pixels->assign(test->color.desc.width * test->color.desc.height * 4, 0);
	return ok && ReadImage(test->resources, &test->color, 0, 0, pixels->data());
}

static bool Near(unsigned char got, float want)
{
	return std::fabs(got - want * 255.0f) <= 1.5f;
}

// Every pixel of the quadrant (0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right) is the colour.
static bool QuadrantIs(const std::vector<unsigned char> &pixels, uint32_t size, uint32_t quadrant, const float rgba[4])
{
	const uint32_t half = size / 2, x0 = (quadrant & 1) * half, y0 = (quadrant >> 1) * half;
	for (uint32_t y = y0; y < y0 + half; ++y)
		for (uint32_t x = x0; x < x0 + half; ++x)
			for (uint32_t c = 0; c < 4; ++c)
				if (!Near(pixels[(y * size + x) * 4 + c], rgba[c]))
					return false;
	return true;
}

static void RunPipelines(Device *device, const char *shaderDir)
{
	std::printf("-- pipelines\n");
	// the state bits, decoded as the engine's own decoders build their D3D11 descriptions
	StateDescription state;
	DescribeState(WRITE_RGBA | CULL_BACK, 0, &state);
	Check(state.cullMode == VK_CULL_MODE_BACK_BIT && state.polygonMode == VK_POLYGON_MODE_FILL && !state.blend.blendEnable
		&& state.blend.colorWriteMask == 0xF && state.depthTest && !state.depthWrite && state.depthCompare == VK_COMPARE_OP_ALWAYS,
		"opaque bits: back culling, no blending, RGBA written, depth tested (ALWAYS) without writing");
	DescribeState(0x08000000u | CULL_FRONT | 0x80000000u, NO_DEPTH, &state);
	Check(state.cullMode == VK_CULL_MODE_FRONT_BIT && state.polygonMode == VK_POLYGON_MODE_LINE && state.blend.colorWriteMask == 7 && !state.depthTest,
		"bit 31 wireframe, cull 3 front, bit 27 alone writes RGB, bits1 bit 1 turns depth off");
	DescribeState(ALPHA_BLEND | WRITE_RGBA, 0, &state);
	Check(state.blendCreated && state.blend.blendEnable && state.blend.srcColorBlendFactor == VK_BLEND_FACTOR_SRC_ALPHA
		&& state.blend.dstColorBlendFactor == VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA && state.blend.colorBlendOp == VK_BLEND_OP_ADD
		&& state.blend.srcAlphaBlendFactor == VK_BLEND_FACTOR_ONE && state.blend.dstAlphaBlendFactor == VK_BLEND_FACTOR_ZERO, "alpha blending decoded");
	DescribeState(5u | (6u << 4) | (6u << 8) | WRITE_RGBA, 0, &state);
	Check(!state.blendCreated && !state.blend.blendEnable && state.blend.colorWriteMask == 0xF, "blend op 6 (no D3D11 value): the default state, as when CreateBlendState fails");
	DescribeState(ALPHA_BLEND | (3u << 16) | WRITE_RGBA, 0, &state);
	Check(!state.blendCreated, "a colour factor for alpha refused, as D3D11 does");
	DescribeState(0, (2u << 4), &state);
	Check(state.polygonOffset == 2 && state.depthBiasConstant == 512.0f && state.depthBiasSlope == 2.0f, "polygon offset 2: bias 512, slope 2");
	DescribeState(0, (3u << 4), &state);
	Check(state.polygonOffset == 3 && state.depthBiasConstant == 0.0f, "polygon offset 3: the shadow maps', set per draw");
	// one-sided stencil: front pass REPLACE (op 2 -> table 3), fail KEEP, depth fail INCR_SAT, func EQUAL (2 -> table 3)
	const uint32_t stencil = 0x40u | (2u << 8) | (0u << 11) | (3u << 14) | (2u << 17);
	DescribeState(0, stencil, &state);
	Check(state.stencilTest && state.front.passOp == VK_STENCIL_OP_REPLACE && state.front.failOp == VK_STENCIL_OP_KEEP
		&& state.front.depthFailOp == VK_STENCIL_OP_INCREMENT_AND_CLAMP && state.front.compareOp == VK_COMPARE_OP_EQUAL
		&& state.back.passOp == state.front.passOp && state.back.compareOp == state.front.compareOp, "one-sided stencil: the back face copies the front");
	DescribeState(0, 0x80u | (1u << 20), &state);
	Check(!state.stencilTest, "a back-face-only stencil leaves stencil off, as the engine's decoder does");

	SamplerTable *samplers = new SamplerTable;
	CreateSamplers(samplers, device);
	PipelineLayout *layout = new PipelineLayout;
	TestLatch latch(device);
	Check(CreatePipelineLayout(layout, device, samplers, latch.latch), "pipeline layout: a pushed set of 21, a cached sampler set of 16");
	const ShaderBindings bindings = PipelineShaderBindings();
	Check(bindings.constantSet == 0 && bindings.textureSet == 0 && bindings.textureBinding == 4 && bindings.samplerSet == 1 && bindings.samplerBinding == 0 && bindings.cameraBinding == 20,
		"the shader compiler is given the same layout");
	VkSampler a[PIPELINE_SAMPLERS] = {}, b[PIPELINE_SAMPLERS] = {};
	a[0] = GetSampler(samplers, 1, 0x02);
	a[3] = GetSampler(samplers, 1, 0x60);
	b[0] = a[0];
	const VkDescriptorSet setA = SamplerSet(layout, a), setAgain = SamplerSet(layout, a), setB = SamplerSet(layout, b);
	Check(setA != VK_NULL_HANDLE && setA == setAgain && setB != setA && layout->entryCount == 2, "sampler sets: made once per combination, then found");

	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	CommandContext *context = new CommandContext;
	CreateContext(context, device, resources, CONTEXT_IMMEDIATE, 0);
	PipelineCache cache;
	CreatePipelineCache(&cache, device, nullptr, 0);

	DrawTest test = {};
	test.device = device;
	test.resources = resources;
	test.context = context;
	test.layout = layout;
	test.cache = &cache;
	test.samplers = samplers;
	const std::vector<uint32_t> vs = ReadSpirv(std::string(shaderDir) + "/pipeline_test.vert.spv");
	const std::vector<uint32_t> ps = ReadSpirv(std::string(shaderDir) + "/pipeline_test.frag.spv");
	bool ok = !vs.empty() && !ps.empty() && CreateShaderModule(device, vs.data(), static_cast<uint32_t>(vs.size()), &test.vertex)
		&& CreateShaderModule(device, ps.data(), static_cast<uint32_t>(ps.size()), &test.pixel);
	Check(ok, "the test shaders loaded");
	test.vertexLayout.bindingCount = 1;
	test.vertexLayout.bindings[0] = {0, 16, VK_VERTEX_INPUT_RATE_VERTEX};
	test.vertexLayout.attributeCount = 2;
	test.vertexLayout.attributes[0] = {0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
	test.vertexLayout.attributes[1] = {1, 0, VK_FORMAT_R32G32_SFLOAT, 8};
	// a screen-covering quad in Direct3D's terms: y up in clip space, v down in the texture, clockwise triangles
	const float quad[6][4] = {{-1, 1, 0, 0}, {1, 1, 1, 0}, {-1, -1, 0, 1}, {1, 1, 1, 0}, {1, -1, 1, 1}, {-1, -1, 0, 1}};
	BufferDesc quadDesc = {sizeof(quad), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, BUFFER_STATIC};
	ok = ok && CreateBuffer(resources, &quadDesc, &test.quad) && UploadBuffer(resources, &test.quad, 0, quad, sizeof(quad));
	// a 2x2 texture: red, green / blue, white
	const unsigned char texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
	ImageDesc textureDesc = {IMAGE_2D, 2, 2, 1, 1, 28, 1, IMAGE_SAMPLED};
	ImageDesc colorDesc = {IMAGE_2D, 32, 32, 1, 1, 28, 1, IMAGE_COLOR_TARGET};
	ImageDesc depthDesc = {IMAGE_2D, 32, 32, 1, 1, 39, 1, IMAGE_DEPTH_TARGET};
	ok = ok && CreateImage(resources, &textureDesc, &test.texture) && UploadImage(resources, &test.texture, 0, 0, texels, 8, 0)
		&& CreateImage(resources, &colorDesc, &test.color) && CreateImage(resources, &depthDesc, &test.depth) && FlushUploads(resources);
	Check(ok, "a vertex buffer, a texture and the targets made");

	const float black[4] = {0, 0, 0, 1}, white[4] = {1, 1, 1, 1};
	const float red[4] = {1, 0, 0, 1}, green[4] = {0, 1, 0, 1}, blue[4] = {0, 0, 1, 1};

	std::vector<unsigned char> pixels;
	if (ok)
	{
		Quad textured = {WRITE_RGBA | CULL_BACK, NO_DEPTH, {0, 0, 0.5f, 0}, {1, 1, 1, 1}};
		ok = Draw(&test, black, &textured, 1, &pixels, false);
		Check(ok && QuadrantIs(pixels, 32, 0, red) && QuadrantIs(pixels, 32, 1, green) && QuadrantIs(pixels, 32, 2, blue) && QuadrantIs(pixels, 32, 3, white),
			"a textured quad: Direct3D's orientation kept (the texture's top-left at the target's), back faces culled");
		Quad culled = {WRITE_RGBA | CULL_FRONT, NO_DEPTH, {0, 0, 0.5f, 0}, {1, 1, 1, 1}};
		ok = Draw(&test, black, &culled, 1, &pixels, false);
		Check(ok && QuadrantIs(pixels, 32, 0, black) && QuadrantIs(pixels, 32, 3, black), "culling the front: the clockwise quad is not drawn");
		const Quad blended[2] = {{WRITE_RGBA | CULL_NONE, NO_DEPTH, {0, 0, 0.5f, 0}, {1, 1, 1, 1}},
			{ALPHA_BLEND | WRITE_RGBA | CULL_NONE, NO_DEPTH, {0, 0, 0.5f, 0}, {0.0f, 0.0f, 0.0f, 0.25f}}};
		ok = Draw(&test, black, blended, 2, &pixels, false);
		const float redBlended[4] = {0.75f, 0, 0, 0.25f}, whiteBlended[4] = {0.75f, 0.75f, 0.75f, 0.25f};
		Check(ok && QuadrantIs(pixels, 32, 0, redBlended) && QuadrantIs(pixels, 32, 3, whiteBlended), "alpha blending: 25% black over the texture");
		// reversed depth: cleared to 0, GREATER passes nearer (larger) depths. The textured quad at 0.5; a green one
		// behind it (0.25) over the whole target, which would turn the left half black (green times red or blue) if
		// drawn; then the textured quad moved right by half the target, nearer (0.75), which puts the texture's left
		// column (red over blue) in the right half
		const Quad layered[3] = {{WRITE_RGBA, DEPTH_GREATER_WRITE, {0, 0, 0.5f, 0}, {1, 1, 1, 1}},
			{WRITE_RGBA, DEPTH_GREATER_WRITE, {0, 0, 0.25f, 0}, {0, 1, 0, 1}},
			{WRITE_RGBA, DEPTH_GREATER_WRITE, {1.0f, 0, 0.75f, 0}, {1, 1, 1, 1}}};
		ok = Draw(&test, black, layered, 3, &pixels, true);
		Check(ok && QuadrantIs(pixels, 32, 0, red) && QuadrantIs(pixels, 32, 1, red) && QuadrantIs(pixels, 32, 2, blue) && QuadrantIs(pixels, 32, 3, blue),
			"depth: GREATER with reversed depth keeps the nearer quad (a farther one is hidden, a nearer one drawn)");
	}

	// the pipeline cache: saved, and taken back by a new cache; garbage is not trusted
	size_t size = 0;
	ok = GetPipelineCacheData(&cache, nullptr, &size) && size > 0;
	std::vector<unsigned char> saved(size);
	ok = ok && GetPipelineCacheData(&cache, saved.data(), &size);
	PipelineCache reloaded, junk;
	std::vector<unsigned char> garbage(4096, 0x5A);
	ok = ok && CreatePipelineCache(&reloaded, device, saved.data(), size) && CreatePipelineCache(&junk, device, garbage.data(), garbage.size());
	if (ok)
	{
		test.cache = &reloaded;
		const Quad again = {WRITE_RGBA | CULL_BACK, NO_DEPTH, {0, 0, 0.5f, 0}, {1, 1, 1, 1}};
		ok = Draw(&test, black, &again, 1, &pixels, false) && QuadrantIs(pixels, 32, 1, green);
		test.cache = &junk;
		ok = ok && Draw(&test, black, &again, 1, &pixels, false) && QuadrantIs(pixels, 32, 2, blue);
	}
	char line[160];
	std::snprintf(line, sizeof(line), "pipeline cache saved (%zu bytes), reloaded, and garbage ignored", size);
	Check(ok, line);
	DestroyPipelineCache(&junk);
	DestroyPipelineCache(&reloaded);
	DestroyPipelineCache(&cache);
	DestroyImage(resources, &test.depth);
	DestroyImage(resources, &test.color);
	DestroyImage(resources, &test.texture);
	DestroyBuffer(resources, &test.quad);
	if (test.vertex != VK_NULL_HANDLE)
		device->vk.DestroyShaderModule(device->handle, test.vertex, nullptr);
	if (test.pixel != VK_NULL_HANDLE)
		device->vk.DestroyShaderModule(device->handle, test.pixel, nullptr);
	DestroyContext(context);
	delete context;
	DestroyResources(resources);
	delete resources;
	DestroyAllocator(allocator);
	delete allocator;
	DestroyPipelineLayout(layout);
	delete layout;
	DestroySamplers(samplers);
	delete samplers;
}

// -- the engine's textures (vk_texture.cpp)

static std::vector<unsigned char> RandomBytes(std::mt19937 &random, size_t size)
{
	std::vector<unsigned char> bytes(size);
	for (unsigned char &b : bytes)
		b = static_cast<unsigned char>(random());
	return bytes;
}

static void RunTextures(Device *device)
{
	std::printf("-- the engine's textures\n");
	ImageDesc desc;
	EngineTextureDesc plain = {ENGINE_MAP_2D, 100, 30, 1, 0, 0, 71};
	Check(DescribeEngineTexture(&plain, 4, &desc) && desc.type == IMAGE_2D && desc.mips == 7 && desc.usage == IMAGE_SAMPLED && desc.samples == 1,
		"a 2D texture with 0 mips: the full chain, sampled only");
	EngineTextureDesc colorTarget = {ENGINE_MAP_2D, 64, 64, 1, 1, ENGINE_IMAGE_TARGET, 28};
	EngineTextureDesc depthTarget = {ENGINE_MAP_2D, 64, 64, 1, 1, ENGINE_IMAGE_TARGET, 45};
	ImageDesc depthDesc;
	Check(DescribeEngineTexture(&colorTarget, 4, &desc) && desc.usage == (IMAGE_SAMPLED | IMAGE_COLOR_TARGET)
		&& DescribeEngineTexture(&depthTarget, 4, &depthDesc) && depthDesc.usage == (IMAGE_SAMPLED | IMAGE_DEPTH_TARGET),
		"flag 0x20000: a render target, or a depth target for format 45");
	EngineTextureDesc msaa = {ENGINE_MAP_2D, 64, 64, 1, 1, ENGINE_IMAGE_TARGET | ENGINE_IMAGE_MULTISAMPLE, 28};
	ImageDesc single;
	Check(DescribeEngineTexture(&msaa, 4, &desc) && desc.samples == 4 && DescribeEngineTexture(&msaa, 1, &single) && single.samples == 1
		&& DescribeEngineTexture(&colorTarget, 4, &desc) && desc.samples == 1, "flag 0x40000 multisamples at r_aaSamples, only with more than one");
	EngineTextureDesc cube = {ENGINE_MAP_CUBE, 32, 999, 1, 0, 0, 28};
	EngineTextureDesc volume = {ENGINE_MAP_3D, 8, 8, 4, 1, 0, 28};
	EngineTextureDesc wide = {ENGINE_MAP_2D, 0x10040, 0x20008, 1, 1, 0, 28};
	ImageDesc volumeDesc, wideDesc;
	Check(DescribeEngineTexture(&cube, 1, &desc) && desc.type == IMAGE_CUBE && desc.height == 32 && desc.mips == 6
		&& DescribeEngineTexture(&volume, 1, &volumeDesc) && volumeDesc.depth == 4 && DescribeEngineTexture(&wide, 1, &wideDesc)
		&& wideDesc.width == 0x40 && wideDesc.height == 8, "a cube takes one size, a volume its depth; sizes truncated to 16 bits");
	EngineTextureDesc bad = {7, 4, 4, 1, 1, 0, 28};
	Check(!DescribeEngineTexture(&bad, 1, &desc), "an unknown map type refused");

	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	TextureStore *store = new TextureStore;
	InitTextureStore(store, resources, 4);
	std::mt19937 random(31);

	// initial data as D3D11_SUBRESOURCE_DATA: every mip of a face, then the next face's
	{
		EngineTextureDesc desc2D = {ENGINE_MAP_2D, 16, 8, 1, 0, 0, 28};
		std::vector<std::vector<unsigned char>> mips;
		std::vector<SubresourceData> initial;
		for (uint32_t mip = 0; mip < 5; ++mip)
		{
			const uint32_t w = std::max(16u >> mip, 1u), h = std::max(8u >> mip, 1u);
			mips.push_back(RandomBytes(random, (w * 4 + 12) * h));
			initial.push_back({mips.back().data(), w * 4 + 12, 0});
		}
		Image *image = CreateEngineTexture(store, &desc2D, initial.data());
		bool ok = image != nullptr && image->desc.mips == 5;
		for (uint32_t mip = 0; ok && mip < 5; ++mip)
		{
			const uint32_t w = std::max(16u >> mip, 1u), h = std::max(8u >> mip, 1u);
			std::vector<unsigned char> got(w * 4 * h);
			ok = ReadImage(resources, image, mip, 0, got.data());
			for (uint32_t y = 0; ok && y < h; ++y)
				ok = std::memcmp(got.data() + y * w * 4, mips[mip].data() + y * (w * 4 + 12), w * 4) == 0;
		}
		Check(ok, "a texture made with initial data for every mip (padded rows)");
		ReleaseEngineTexture(store, image, 0);
	}
	{
		EngineTextureDesc cubeDesc = {ENGINE_MAP_CUBE, 4, 4, 1, 2, 0, 28};
		std::vector<std::vector<unsigned char>> faces;
		std::vector<SubresourceData> initial;
		for (uint32_t face = 0; face < 6; ++face)
			for (uint32_t mip = 0; mip < 2; ++mip)
			{
				const uint32_t w = 4 >> mip;
				faces.push_back(RandomBytes(random, w * w * 4));
				initial.push_back({faces.back().data(), w * 4, 0});
			}
		Image *image = CreateEngineTexture(store, &cubeDesc, initial.data());
		bool ok = image != nullptr && image->layers == 6;
		for (uint32_t face = 0; ok && face < 6; ++face)
			for (uint32_t mip = 0; ok && mip < 2; ++mip)
			{
				std::vector<unsigned char> got(faces[face * 2 + mip].size());
				ok = ReadImage(resources, image, mip, face, got.data()) && got == faces[face * 2 + mip];
			}
		Check(ok, "a cube with initial data: faces outer, mips inner, as D3D11 numbers subresources");
		// Store_ImageUploadData into one face's mip
		const std::vector<unsigned char> replacement = RandomBytes(random, 2 * 2 * 4);
		std::vector<unsigned char> got(replacement.size());
		ok = UploadEngineTexture(store, image, 28, 3, 1, replacement.data()) && ReadImage(resources, image, 1, 3, got.data()) && got == replacement;
		Check(ok, "Store_ImageUploadData: face 3's mip 1 replaced");
		ReleaseEngineTexture(store, image, 0);
	}
	{
		// the 8-byte format 10, at its real row size (the engine's table says 4 bytes a texel: B0118)
		EngineTextureDesc floatDesc = {ENGINE_MAP_2D, 4, 4, 1, 1, 0, 10};
		Image *image = CreateEngineTexture(store, &floatDesc, nullptr);
		const std::vector<unsigned char> texels = RandomBytes(random, 4 * 4 * 8);
		std::vector<unsigned char> got(texels.size());
		bool ok = image != nullptr && UploadEngineTexture(store, image, 10, 0, 0, texels.data()) && ReadImage(resources, image, 0, 0, got.data()) && got == texels;
		Check(ok, "format 10 (R16G16B16A16_FLOAT) uploaded at 8 bytes a texel");
		Check(!UploadEngineTexture(store, image, 61, 0, 0, texels.data()), "a format the engine's upload skips (61) is skipped");
		ReleaseEngineTexture(store, image, 0);
	}
	{
		EngineTextureDesc volumeDesc2 = {ENGINE_MAP_3D, 4, 4, 3, 1, 0, 28};
		Image *image = CreateEngineTexture(store, &volumeDesc2, nullptr);
		const std::vector<unsigned char> texels = RandomBytes(random, 4 * 4 * 4 * 3);
		std::vector<unsigned char> got(texels.size());
		bool ok = image != nullptr && UploadEngineTexture(store, image, 28, 0, 0, texels.data()) && ReadImage(resources, image, 0, 0, got.data()) && got == texels;
		Check(ok, "a volume's mip uploaded with every slice in place");
		ReleaseEngineTexture(store, image, 0);
	}
	CollectReleasedTextures(store, 0);
	Check(LiveTextureCount(store) == 0, "released textures destroyed once their frame has finished");
	EngineTextureDesc small = {ENGINE_MAP_2D, 4, 4, 1, 1, 0, 28};
	Image *late = CreateEngineTexture(store, &small, nullptr);
	ReleaseEngineTexture(store, late, 10);
	CollectReleasedTextures(store, 9);
	const bool kept = LiveTextureCount(store) == 1;
	CollectReleasedTextures(store, 10);
	Check(kept && LiveTextureCount(store) == 0, "a texture released in frame 10 lives through frame 9's collection, not 10's");
	Image *wrapped = CreateEngineTexture(store, &small, nullptr);
	ReleaseEngineTexture(store, wrapped, 0xFFFFFFFFu);
	CollectReleasedTextures(store, 1);
	Check(LiveTextureCount(store) == 0, "frame numbers compared across their wrap");
	const uint32_t allocations = allocator->stats.allocations;
	DestroyTextureStore(store);
	delete store;
	DestroyResources(resources);
	delete resources;
	Check(allocations == 1 && allocator->stats.allocations == 0, "every texture's memory given back");
	DestroyAllocator(allocator);
	delete allocator;
}

// -- the engine's shaders and vertex declarations (vk_shader.cpp)

// A DXBC container holding shader model 4 code and, optionally, an input signature: the test writes its own tiny
// shaders, since the game's are not part of the repository.
struct TestSignature { const char *name; uint32_t index; uint32_t reg; uint8_t mask; };

static void Put32(std::vector<uint8_t> &out, uint32_t v)
{
	for (int i = 0; i < 4; ++i)
		out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

static std::vector<uint8_t> BuildDxbc(const std::vector<uint32_t> &code, const std::vector<TestSignature> &inputs)
{
	std::vector<std::vector<uint8_t>> chunks;
	std::vector<uint32_t> tags;
	if (!inputs.empty())
	{
		std::vector<uint8_t> isgn;
		Put32(isgn, static_cast<uint32_t>(inputs.size()));
		Put32(isgn, 8);
		std::vector<uint8_t> names;
		const uint32_t namesAt = 8 + 24 * static_cast<uint32_t>(inputs.size());
		for (const TestSignature &input : inputs)
		{
			Put32(isgn, namesAt + static_cast<uint32_t>(names.size()));
			Put32(isgn, input.index);
			Put32(isgn, 0);  // not a system value
			Put32(isgn, 3);  // float
			Put32(isgn, input.reg);
			isgn.push_back(input.mask);
			isgn.push_back(input.mask);
			isgn.push_back(0);
			isgn.push_back(0);
			for (const char *c = input.name; *c; ++c)
				names.push_back(static_cast<uint8_t>(*c));
			names.push_back(0);
		}
		isgn.insert(isgn.end(), names.begin(), names.end());
		while (isgn.size() % 4)
			isgn.push_back(0);
		chunks.push_back(isgn);
		tags.push_back(0x4E475349u);  // ISGN
	}
	std::vector<uint8_t> shdr;
	for (uint32_t token : code)
		Put32(shdr, token);
	chunks.push_back(shdr);
	tags.push_back(0x52444853u);  // SHDR
	std::vector<uint8_t> out;
	Put32(out, 0x43425844u);  // DXBC
	for (int i = 0; i < 4; ++i)
		Put32(out, 0);  // checksum (not checked)
	Put32(out, 1);
	const size_t sizeAt = out.size();
	Put32(out, 0);
	Put32(out, static_cast<uint32_t>(chunks.size()));
	uint32_t offset = 32 + 4 * static_cast<uint32_t>(chunks.size());
	for (const std::vector<uint8_t> &chunk : chunks)
	{
		Put32(out, offset);
		offset += 8 + static_cast<uint32_t>(chunk.size());
	}
	for (size_t i = 0; i < chunks.size(); ++i)
	{
		Put32(out, tags[i]);
		Put32(out, static_cast<uint32_t>(chunks[i].size()));
		out.insert(out.end(), chunks[i].begin(), chunks[i].end());
	}
	const uint32_t total = static_cast<uint32_t>(out.size());
	std::memcpy(out.data() + sizeAt, &total, 4);
	return out;
}

// Shader model 4 tokens: an operand's register file, component count, mask or swizzle and 1D immediate index.
static uint32_t Operand(uint32_t type, uint32_t mask) { return 2u | (mask << 4) | (type << 12) | (1u << 20); }
static uint32_t Swizzled(uint32_t type, uint32_t swizzle) { return 2u | (1u << 2) | (swizzle << 4) | (type << 12) | (1u << 20); }
static uint32_t Opcode(uint32_t op, uint32_t length, uint32_t extra = 0) { return op | extra | (length << 24); }
enum : uint32_t { REG_INPUT = 1, REG_OUTPUT = 2, OP_MOV = 0x36, OP_RET = 0x3E, OP_DCL_INPUT = 0x5F, OP_DCL_INPUT_PS = 0x62,
	OP_DCL_OUTPUT = 0x65, OP_DCL_OUTPUT_SIV = 0x67, XYZW = 0xE4, XYXX = 0x04 };

static std::vector<uint32_t> Program(uint32_t versionToken, std::vector<uint32_t> body)
{
	body.insert(body.begin(), {versionToken, 0});
	body[1] = static_cast<uint32_t>(body.size());
	return body;
}

// vs_4_0: o0 (position) = v0, o1.xy = v1.xy
static std::vector<uint32_t> TestVertexProgram()
{
	return Program(0x00010040u, {
		Opcode(OP_DCL_INPUT, 3), Operand(REG_INPUT, 0xF), 0,
		Opcode(OP_DCL_INPUT, 3), Operand(REG_INPUT, 0x3), 1,
		Opcode(OP_DCL_OUTPUT_SIV, 4), Operand(REG_OUTPUT, 0xF), 0, 1,
		Opcode(OP_DCL_OUTPUT, 3), Operand(REG_OUTPUT, 0x3), 1,
		Opcode(OP_MOV, 5), Operand(REG_OUTPUT, 0xF), 0, Swizzled(REG_INPUT, XYZW), 0,
		Opcode(OP_MOV, 5), Operand(REG_OUTPUT, 0x3), 1, Swizzled(REG_INPUT, XYXX), 1,
		Opcode(OP_RET, 1)});
}

// ps_4_0: o0 = (v1.x, v1.y, 0, 1)
static std::vector<uint32_t> TestPixelProgram()
{
	return Program(0x00000040u, {
		Opcode(OP_DCL_INPUT_PS, 3, 2u << 11), Operand(REG_INPUT, 0x3), 1,
		Opcode(OP_DCL_OUTPUT, 3), Operand(REG_OUTPUT, 0xF), 0,
		Opcode(OP_MOV, 5), Operand(REG_OUTPUT, 0x3), 0, Swizzled(REG_INPUT, XYXX), 1,
		Opcode(OP_MOV, 8), Operand(REG_OUTPUT, 0xC), 0, 2u | (4u << 12), 0, 0, 0, 0x3F800000u,
		Opcode(OP_RET, 1)});
}

static void RunModelGroups()
{
	struct Model
	{
		float axis[3][3], origin[3], scale;
		unsigned reflectionProbeIndex;
		struct { const int *lmapVertexColorsVB; } lmapVertexInfo[4];
	};
	Model objects[4]{};
	unsigned short indices[65] = {2, 0, 1, 3};
	const unsigned char lod[] = {0, 1, 2, 3};
	int vb[2] = {};
	for (unsigned i = 0; i < 4; ++i)
		objects[i].lmapVertexInfo[i].lmapVertexColorsVB = &vb[i == 1];
	objects[3].reflectionProbeIndex = 1;
	Check(ModelRun(objects, indices, 65, false, nullptr) == 64 && !ModelRun(objects, indices, 0, true, lod)
	      && ModelRun(objects, indices, 1, true, lod) == 1, "model run limits and empty lists");
	Check(ModelRun(objects, indices, 4, true, nullptr) == 3 && ModelRun(objects, indices, 4, true, lod) == 2 &&
	      ModelRun(objects, indices + 2, 2, false, lod) == 1, "model runs split at the first changed probe or LOD colour buffer");
	std::mt19937 random(19);
	std::uniform_real_distribution<float> input(-100, 100);
	bool same = true;
	for (unsigned trial = 0; trial < 4096; ++trial)
	{
		Model &object = objects[0];
		float ref[3], expected[4][4] = {};
		object.scale = input(random);
		for (unsigned i = 0; i < 3; ++i)
		{
			for (unsigned j = 0; j < 3; ++j)
			{
				object.axis[i][j] = input(random);
				expected[j][i] = object.axis[i][j] * object.scale;
			}
			object.origin[i] = input(random);
			ref[i] = input(random);
			expected[i][3] = object.origin[i] - ref[i];
		}
		expected[3][3] = 1;
		unsigned char actual[66] = {};
		ModelPlacement(actual + 1, object, ref);
		same &= !memcmp(actual + 1, expected, 64) && !actual[0] && !actual[65];
	}
	Check(same, "4096 model placements match scalar transforms including unaligned writes");
}

// The pipeline table's sweep against a plain list, in a small table that is often nearly full: whoever stays is still
// found by a lookup, and nobody else is there.
static void RunSweep()
{
	struct Entry
	{
		uint32_t desc;
		const void *pipeline;
		bool failed;
	};
	enum : uint32_t { SIZE = 64 };
	std::mt19937 random(410);
	bool same = true;
	for (uint32_t round = 0; same && round < 20000; ++round)
	{
		Entry table[SIZE] = {};
		uint32_t count = 0, destroyed = 0;
		const uint32_t spread = 1u + random() % SIZE, keep = random() % 101;  // few homes: long runs, over the end too
		const uint32_t shift = random() % SIZE;
		const auto hash = [&](uint32_t desc) { return desc * 2654435761u % spread + shift; };
		std::vector<uint32_t> all;
		for (uint32_t wanted = random() % SIZE; count < wanted; ++count)
		{
			const uint32_t desc = round * 1000 + count;
			uint32_t at = hash(desc) % SIZE;
			while (table[at].pipeline || table[at].failed)
				at = (at + 1) % SIZE;
			const bool failed = random() % 8 == 0;
			table[at] = {desc, failed ? nullptr : &random, failed};
			all.push_back(desc);
		}
		std::vector<bool> stays(SIZE);
		uint32_t staying = 0;
		for (uint32_t i = 0; i < count; ++i)
			staying += stays[i] = random() % 100 < keep;
		const uint32_t total = count;
		const uint32_t removed = SweepTable(table, SIZE, &count, [&](uint32_t desc) { return bool(stays[desc - round * 1000]); }, hash,
			[&](Entry &entry) { destroyed += !stays[entry.desc - round * 1000]; });
		same = count == staying && removed == total - staying && destroyed == removed;
		uint32_t used = 0;
		for (const Entry &entry : table)
			used += entry.pipeline || entry.failed;
		same = same && used == staying;
		for (uint32_t i = 0; same && i < total; ++i)
		{
			uint32_t at = hash(all[i]) % SIZE;
			while ((table[at].pipeline || table[at].failed) && table[at].desc != all[i])
				at = (at + 1) % SIZE;
			same = (table[at].pipeline || table[at].failed) == stays[i];
		}
	}
	Check(same, "20000 sweeps of a crowded table: what stays is found, what goes is gone");
}

static void RunShaders(Device *device)
{
	RunSweep();
	RunModelGroups();
	std::printf("-- the engine's shaders and vertex declarations\n");
	const std::vector<uint8_t> vsBytes = BuildDxbc(TestVertexProgram(), {{"POSITION", 0, 0, 0xF}, {"TEXCOORD", 0, 1, 0x3}});
	const std::vector<uint8_t> psBytes = BuildDxbc(TestPixelProgram(), {});
	SignatureElement signature[8];
	uint32_t count = 0;
	Check(ReadInputSignature(vsBytes.data(), vsBytes.size(), signature, 8, &count) && count == 2 && std::strcmp(signature[1].name, "TEXCOORD") == 0
		&& signature[1].reg == 1 && signature[0].reg == 0, "an input signature read: POSITION in v0, TEXCOORD0 in v1");

	std::vector<uint8_t> arena(16u << 20);
	ShaderStore *store = new ShaderStore;
	InitShaderStore(store, device, arena.data(), arena.size());
	Shader *vs = CreateEngineShader(store, vsBytes.data(), vsBytes.size(), SHADER_STAGE_VERTEX);
	Shader *ps = CreateEngineShader(store, psBytes.data(), psBytes.size(), SHADER_STAGE_PIXEL);
	Check(vs != nullptr && ps != nullptr && vs->inputCount == 2 && vs->module != VK_NULL_HANDLE, "a vertex and a pixel shader compiled from DXBC into modules");
	Check(CreateEngineShader(store, psBytes.data(), psBytes.size(), SHADER_STAGE_VERTEX) == nullptr && store->failures == 1,
		"a pixel shader loaded as a vertex shader refused");
	const uint8_t junk[40] = {'D', 'X', 'B', 'C'};
	Check(CreateEngineShader(store, junk, sizeof(junk), SHADER_STAGE_VERTEX) == nullptr && store->failures == 2, "malformed bytecode refused, not guessed at");

	// the engine's elements: out of the shader's order, over two buffers, with one the shader doesn't read
	const VertexElement elements[3] = {{"NORMAL", 0, 6, 0, 24}, {"texcoord", 0, 16, 1, 0}, {"POSITION", 0, 2, 0, 0}};
	VertexLayout layout;
	const bool built = vs != nullptr && BuildVertexLayout(elements, 3, vs, &layout);
	bool routed = built && layout.attributeCount == 2 && layout.bindingCount == 2;
	for (uint32_t a = 0; routed && a < layout.attributeCount; ++a)
	{
		const VkVertexInputAttributeDescription &attribute = layout.attributes[a];
		routed = attribute.location == 0 ? attribute.binding == 0 && attribute.format == VK_FORMAT_R32G32B32A32_SFLOAT && attribute.offset == 0
			: attribute.location == 1 && attribute.binding == 1 && attribute.format == VK_FORMAT_R32G32_SFLOAT && attribute.offset == 0;
	}
	Check(routed, "a declaration matched by semantic (without case): each element at its register's location, the unread one left out");
	const VertexElement missing[2] = {{"NORMAL", 0, 6, 0, 24}, {"POSITION", 0, 2, 0, 0}};
	const VertexElement wrongIndex[2] = {{"TEXCOORD", 1, 16, 1, 0}, {"POSITION", 0, 2, 0, 0}};
	Check(vs != nullptr && !BuildVertexLayout(missing, 2, vs, &layout) && !BuildVertexLayout(wrongIndex, 2, vs, &layout),
		"a shader input no element supplies fails the declaration, as CreateInputLayout does");

	// drawn: the quad's texture coordinates come out of the pixel shader as colour
	if (vs != nullptr && ps != nullptr && built)
	{
		Allocator *allocator = new Allocator;
		InitAllocator(allocator, device, 0);
		Resources *resources = new Resources;
		InitResources(resources, device, allocator, 0);
		SamplerTable *samplers = new SamplerTable;
		CreateSamplers(samplers, device);
		PipelineLayout *pipelineLayout = new PipelineLayout;
		TestLatch latch(device);
		CreatePipelineLayout(pipelineLayout, device, samplers, latch.latch);
		CommandContext *context = new CommandContext;
		CreateContext(context, device, resources, CONTEXT_IMMEDIATE, 0);
		VertexLayout *pooled = CreateEngineVertexLayout(store, elements, 3, vs);
		// slot 0: position at 0 and a normal at 24 (36 bytes a vertex); slot 1: the texture coordinates (8)
		const float corners[6][2] = {{-1, 1}, {1, 1}, {-1, -1}, {1, 1}, {1, -1}, {-1, -1}};
		std::vector<float> slot0(6 * 9, 7.0f), slot1(6 * 2);
		for (int v = 0; v < 6; ++v)
		{
			slot0[v * 9 + 0] = corners[v][0];
			slot0[v * 9 + 1] = corners[v][1];
			slot0[v * 9 + 2] = 0.5f;
			slot0[v * 9 + 3] = 1.0f;
			slot1[v * 2 + 0] = (corners[v][0] + 1) / 2;
			slot1[v * 2 + 1] = (1 - corners[v][1]) / 2;
		}
		Buffer buffers[2] = {};
		BufferDesc d0 = {slot0.size() * 4, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, BUFFER_STATIC};
		BufferDesc d1 = {slot1.size() * 4, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, BUFFER_STATIC};
		ImageDesc targetDesc = {IMAGE_2D, 16, 16, 1, 1, 28, 1, IMAGE_COLOR_TARGET};
		Image target;
		bool ok = pooled != nullptr && CreateBuffer(resources, &d0, &buffers[0]) && CreateBuffer(resources, &d1, &buffers[1])
			&& UploadBuffer(resources, &buffers[0], 0, slot0.data(), d0.size) && UploadBuffer(resources, &buffers[1], 0, slot1.data(), d1.size)
			&& CreateImage(resources, &targetDesc, &target) && FlushUploads(resources);
		PipelineDesc desc = {};
		desc.vertex = vs->module;
		desc.pixel = ps->module;
		desc.vertexLayout = pooled;
		desc.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		desc.stateBits0 = WRITE_RGBA;
		desc.stateBits1 = NO_DEPTH;
		desc.pass.colorCount = 1;
		desc.pass.colors[0] = target.format;
		desc.pass.samples = VK_SAMPLE_COUNT_1_BIT;
		VkPipeline pipeline = VK_NULL_HANDLE;
		ok = ok && CreatePipeline(nullptr, pipelineLayout, &desc, &pipeline);
		VkCommandBuffer commands = ok ? BeginContext(context, 0, nullptr) : VK_NULL_HANDLE;
		if (commands != VK_NULL_HANDLE)
		{
			TransitionImage(device, commands, target.handle, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			VkRenderingAttachmentInfo color = {};
			color.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
			color.imageView = target.targetView;
			color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
			color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			VkRenderingInfo rendering = {};
			rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
			rendering.renderArea.extent = {16, 16};
			rendering.layerCount = 1;
			rendering.colorAttachmentCount = 1;
			rendering.pColorAttachments = &color;
			device->vk.CmdBeginRendering(commands, &rendering);
			device->vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
			VkViewport viewport = {0, 16, 16, -16, 0, 1};
			VkRect2D scissor = {{0, 0}, {16, 16}};
			device->vk.CmdSetViewport(commands, 0, 1, &viewport);
			device->vk.CmdSetScissor(commands, 0, 1, &scissor);
			device->vk.CmdSetDepthBias(commands, 0, 0, 0);
			device->vk.CmdSetStencilReference(commands, VK_STENCIL_FACE_FRONT_AND_BACK, 0);
			device->vk.CmdSetStencilWriteMask(commands, VK_STENCIL_FACE_FRONT_AND_BACK, 0xFF);
			const VkBuffer handles[2] = {buffers[0].handle, buffers[1].handle};
			const VkDeviceSize offsets[2] = {0, 0}, strides[2] = {36, 8};
			device->vk.CmdBindVertexBuffers2(commands, 0, 2, handles, offsets, nullptr, strides);
			device->vk.CmdDraw(commands, 6, 1, 0, 0);
			device->vk.CmdEndRendering(commands);
			TransitionImage(device, commands, target.handle, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
			ok = EndContext(context) && SubmitAndWait(device, commands);
		}
		target.layout = VK_IMAGE_LAYOUT_GENERAL;
		std::vector<unsigned char> pixels(16 * 16 * 4);
		ok = ok && ReadImage(resources, &target, 0, 0, pixels.data());
		for (uint32_t y = 0; ok && y < 16; ++y)
			for (uint32_t x = 0; x < 16; ++x)
			{
				const unsigned char *p = &pixels[(y * 16 + x) * 4];
				ok &= Near(p[0], (x + 0.5f) / 16) && Near(p[1], (y + 0.5f) / 16) && p[2] == 0 && p[3] == 255;
			}
		Check(ok, "drawn with that declaration from two buffers and their strides: every pixel's colour is its texture coordinate");
		if (pipeline != VK_NULL_HANDLE)
			device->vk.DestroyPipeline(device->handle, pipeline, nullptr);
		ReleaseEngineVertexLayout(store, pooled);
		DestroyImage(resources, &target);
		DestroyBuffer(resources, &buffers[0]);
		DestroyBuffer(resources, &buffers[1]);
		DestroyContext(context);
		delete context;
		DestroyPipelineLayout(pipelineLayout);
		delete pipelineLayout;
		DestroySamplers(samplers);
		delete samplers;
		DestroyResources(resources);
		delete resources;
		DestroyAllocator(allocator);
		delete allocator;
	}
	ReleaseEngineShader(store, vs);
	ReleaseEngineShader(store, ps);
	Check(store->freeShaderCount == SHADER_POOL_SIZE && store->freeLayoutCount == LAYOUT_POOL_SIZE, "every shader and layout given back");
	DestroyShaderStore(store);
	delete store;
}

// -- the views the engine draws into (vk_target.cpp) and views of images (vk_texture.cpp)

// Clears `view` (one mip of an image) to `value` with a render pass, as the engine's targets are drawn into.
static bool ClearTarget(Device *device, CommandContext *context, const TargetView *view, float value)
{
	VkCommandBuffer commands = BeginContext(context, 0, nullptr);
	if (commands == VK_NULL_HANDLE)
		return false;
	VkRenderingAttachmentInfo color = {};
	color.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
	color.imageView = view->view;
	color.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
	color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	color.clearValue.color.float32[0] = value;
	color.clearValue.color.float32[1] = value;
	color.clearValue.color.float32[2] = value;
	color.clearValue.color.float32[3] = value;
	VkRenderingInfo rendering = {};
	rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
	rendering.renderArea.extent = {view->width, view->height};
	rendering.layerCount = 1;
	rendering.colorAttachmentCount = 1;
	rendering.pColorAttachments = &color;
	device->vk.CmdBeginRendering(commands, &rendering);
	device->vk.CmdEndRendering(commands);
	return EndContext(context) && SubmitAndWait(device, commands);
}

static void RunTargets(Device *device)
{
	std::printf("-- render targets and views\n");
	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	TextureStore *textures = new TextureStore;
	InitTextureStore(textures, resources, 4);
	TargetStore *targets = new TargetStore;
	InitTargetStore(targets, textures);
	CommandContext *context = new CommandContext;
	bool ok = CreateContext(context, device, resources, CONTEXT_IMMEDIATE, 0);
	const uint32_t baseline = LiveTextureCount(textures);

	// $ssao_csz's shape: R32_FLOAT with every mip, each mip a target of its own (R_ShareRenderTargetMip)
	const EngineTextureDesc chainDesc = {ENGINE_MAP_2D, 16, 16, 1, 0, ENGINE_IMAGE_TARGET, 41};
	Image *chain = CreateEngineTexture(textures, &chainDesc, nullptr);
	TargetView *mip0 = CreateTargetView(targets, chain, 41, 0);
	TargetView *mip2 = CreateTargetView(targets, chain, 41, 2);
	Image *mip2Texture = CreateEngineTextureView(textures, chain, 41, 2, 1);
	Check(chain != nullptr && chain->desc.mips == 5 && mip0 != nullptr && mip2 != nullptr && mip2->width == 4 && mip2->height == 4
		&& mip2->kind == TARGET_COLOR && mip2Texture != nullptr && mip2Texture->owner == chain && mip2Texture->desc.mips == 1
		&& chain->refs == 4, "a mip as a target and as a texture, each holding the image");
	Check(CreateTargetView(targets, chain, 41, 5) == nullptr && CreateEngineTextureView(textures, chain, 41, 5, 1) == nullptr,
		"a mip past the last refused");
	if (ok && chain != nullptr && mip0 != nullptr && mip2 != nullptr)
	{
		VkCommandBuffer commands = BeginContext(context, 0, nullptr);
		ok = commands != VK_NULL_HANDLE;
		if (ok)
		{
			TransitionImage(device, commands, chain->handle, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
			ok = EndContext(context) && SubmitAndWait(device, commands);
		}
		chain->layout = VK_IMAGE_LAYOUT_GENERAL;
		ok = ok && ClearTarget(device, context, mip0, 1.0f) && ClearTarget(device, context, mip2, 0.25f);
		std::vector<float> top(16 * 16), third(4 * 4);
		ok = ok && ReadImage(resources, chain, 0, 0, top.data()) && ReadImage(resources, chain, 2, 0, third.data());
		for (float v : top)
			ok &= v == 1.0f;
		for (float v : third)
			ok &= v == 0.25f;
		Check(ok, "drawing into mip 2's view writes mip 2 and leaves mip 0 as its own view left it");
	}

	// the scene's shape: R8G8B8A8_TYPELESS drawn as UNORM, read as sRGB (R_InitRenderTargets' program image 24)
	const EngineTextureDesc sceneDesc = {ENGINE_MAP_2D, 8, 8, 1, 1, ENGINE_IMAGE_TARGET, 27};
	Image *scene = CreateEngineTexture(textures, &sceneDesc, nullptr);
	TargetView *sceneView = CreateTargetView(targets, scene, 28, 0);
	Image *sceneSrgb = CreateEngineTextureView(textures, sceneView != nullptr ? sceneView->image : nullptr, 29, 0, 0);
	Check(sceneView != nullptr && sceneView->format == VK_FORMAT_R8G8B8A8_UNORM && sceneView->dxgiFormat == 28
		&& sceneSrgb != nullptr && sceneSrgb->format == VK_FORMAT_R8G8B8A8_SRGB, "a typeless target drawn as UNORM and sampled as sRGB");
	const EngineTextureDesc plainDesc = {ENGINE_MAP_2D, 8, 8, 1, 1, ENGINE_IMAGE_TARGET, 28};
	Image *plain = CreateEngineTexture(textures, &plainDesc, nullptr);
	const EngineTextureDesc sampledDesc = {ENGINE_MAP_2D, 8, 8, 1, 1, 0, 28};
	Image *sampled = CreateEngineTexture(textures, &sampledDesc, nullptr);
	Check(plain != nullptr && CreateEngineTextureView(textures, plain, 29, 0, 0) == nullptr && CreateTargetView(targets, plain, 20, 0) == nullptr
		&& sampled != nullptr && CreateTargetView(targets, sampled, 28, 0) == nullptr,
		"refused as Direct3D refuses: another format of a non-typeless image, a depth view of colour, a target of a texture");

	// a depth buffer as R_InitSizedRenderTargetImage makes it: the typeless family, drawn as D32_FLOAT_S8X24_UINT and
	// read as R32_FLOAT_X8X24_TYPELESS (R_CreateDepthReadImage)
	ImageDesc depthDesc = {IMAGE_2D, 8, 8, 1, 1, 0x13, 1, IMAGE_DEPTH_TARGET | IMAGE_SAMPLED};
	Image *depth = CreateStoreImage(textures, &depthDesc);
	TargetView *depthView = CreateTargetView(targets, depth, 0x14, 0);
	ReleaseEngineTexture(textures, depth, 1);  // the faithful function releases the texture once its view exists
	Image *depthRead = CreateEngineTextureView(textures, depthView != nullptr ? depthView->image : nullptr, 0x15, 0, 0);
	Check(depthView != nullptr && depthView->kind == TARGET_DEPTH && (depthView->aspect & VK_IMAGE_ASPECT_STENCIL_BIT)
		&& depthRead != nullptr && depthRead->view != VK_NULL_HANDLE && depthRead->owner == depth && depth->refs == 2,
		"a depth buffer kept alive by its view, and read through a view of its depth");

	// the back buffer as the engine shares it: referenced more than once
	TargetView *back = CreateBackBufferView(targets, 640, 360, VK_FORMAT_B8G8R8A8_UNORM);
	RetainTargetView(targets, back);
	RetainTargetView(targets, back);
	for (int i = 0; i < 3; ++i)
		ReleaseTargetView(targets, back, 2);
	ReleaseTargetView(targets, back, 2);  // once more than it was referenced: counted, not freed twice
	Check(back != nullptr && back->kind == TARGET_BACK_BUFFER && targets->overReleases == 1 && targets->releasedCount == 1,
		"the back buffer's view: three references, three releases, and a fourth refused");

	// everything released, in the frames the engine would release it in
	ReleaseEngineTexture(textures, chain, 3);
	const bool chainHeld = chain->refs == 3 && textures->releasedCount == 0;
	ReleaseTargetView(targets, mip0, 3);
	ReleaseTargetView(targets, mip2, 3);
	ReleaseEngineTexture(textures, mip2Texture, 3);
	ReleaseTargetView(targets, sceneView, 3);
	ReleaseEngineTexture(textures, sceneSrgb, 3);
	ReleaseEngineTexture(textures, scene, 3);
	ReleaseEngineTexture(textures, plain, 3);
	ReleaseEngineTexture(textures, sampled, 3);
	ReleaseTargetView(targets, depthView, 3);
	ReleaseEngineTexture(textures, depthRead, 3);
	device->vk.DeviceWaitIdle(device->handle);
	CollectReleasedTargets(targets, 2);
	const bool waited = LiveTargetCount(targets) == 4 && LiveTextureCount(textures) > baseline;
	CollectReleasedTargets(targets, 3);
	CollectReleasedTextures(textures, 3);
	Check(chainHeld && waited && LiveTargetCount(targets) == 0 && LiveTextureCount(textures) == baseline && textures->overReleases == 0,
		"an image outlives its engine reference while views hold it; all of it goes once its frames finish");

	// the model lighting's staging volumes: D3D11's tight pitches, CPU-writable, eight at most
	StagingTexture *staging[STAGING_TEXTURE_POOL_SIZE + 1] = {};
	for (uint32_t i = 0; i <= STAGING_TEXTURE_POOL_SIZE; ++i)
		staging[i] = CreateStagingTexture(textures, 0x200, 8, 4, 0x1c);
	Check(staging[0] != nullptr && staging[0]->rowPitch == 0x800 && staging[0]->depthPitch == 0x4000 && staging[0]->buffer.memory.mapped != nullptr
		&& staging[STAGING_TEXTURE_POOL_SIZE - 1] != nullptr && staging[STAGING_TEXTURE_POOL_SIZE] == nullptr
		&& CreateStagingTexture(textures, 4, 4, 1, 71) == nullptr, "staging volumes: tight pitches, mapped, a full pool and a compressed format refused");
	for (StagingTexture *texture : staging)
		ReleaseStagingTexture(textures, texture, 5);
	const bool kept = CreateStagingTexture(textures, 0x200, 8, 4, 0x1c) == nullptr;
	CollectReleasedTextures(textures, 4);
	const bool stillKept = CreateStagingTexture(textures, 0x200, 8, 4, 0x1c) == nullptr;
	CollectReleasedTextures(textures, 5);
	Check(kept && stillKept && CreateStagingTexture(textures, 0x200, 8, 4, 0x1c) != nullptr,
		"a released staging volume's place is taken again once its frame has finished, not before");

	DestroyContext(context);
	delete context;
	DestroyTargetStore(targets);
	delete targets;
	DestroyTextureStore(textures);
	delete textures;
	DestroyResources(resources);
	delete resources;
	DestroyAllocator(allocator);
	delete allocator;
}

// -- queries (vk_query.cpp): event queries as fences, occlusion queries in a ring of slots
static void RunQueries(Device *device)
{
	std::printf("-- queries\n");
	QueryStore *store = new QueryStore;
	Check(CreateQueryStore(store, device), "query pool created");
	Query *event = CreateQuery(store, QUERY_EVENT);
	Query *occlusion = CreateQuery(store, QUERY_OCCLUSION);
	Check(event != nullptr && occlusion != nullptr && CreateQuery(store, 2) == nullptr, "event and occlusion queries; other kinds refused");
	uint64_t data = 99;
	Check(GetQueryData(store, event, &data) == QUERY_DATA_NOT_READY && GetQueryData(store, occlusion, &data) == QUERY_DATA_NOT_READY,
		"never ended: not ready");

	// one frame: both ended in it, not ready while it is recorded, ready once it has finished
	VkCommandBuffer commands = VK_NULL_HANDLE;
	bool ok = BeginFrame(device, &commands) == FRAME_OK;
	const uint32_t first = device->frameNumber;
	if (ok)
	{
		BeginQuery(store, occlusion, commands);
		EndQuery(store, occlusion, commands, first);
		EndQuery(store, event, commands, first);
		ok = GetQueryData(store, event, &data) == QUERY_DATA_NOT_READY && GetQueryData(store, occlusion, &data) == QUERY_DATA_NOT_READY;
		ok = EndFrame(device) == FRAME_OK && ok;
	}
	device->vk.DeviceWaitIdle(device->handle);
	uint64_t done = 0, samples = 99;
	Check(ok && FrameFinished(device, first) && !FrameFinished(device, device->frameNumber)
		&& GetQueryData(store, event, &done) == QUERY_DATA_READY && done == 1
		&& GetQueryData(store, occlusion, &samples) == QUERY_DATA_READY && samples == 0,
		"not ready while its frame is recorded; done, with its count (nothing drawn: 0), once the frame has finished");

	// begun four times in one frame: three slots, the third reusing the finished frame's; the fourth finds every
	// slot on its way and is dropped, leaving the last counted one as the result
	ok = BeginFrame(device, &commands) == FRAME_OK;
	const uint32_t second = device->frameNumber;
	for (int i = 0; ok && i < 4; ++i)
	{
		BeginQuery(store, occlusion, commands);
		EndQuery(store, occlusion, commands, second);
	}
	const uint32_t current = occlusion->current;
	ok = ok && EndFrame(device) == FRAME_OK;
	device->vk.DeviceWaitIdle(device->handle);
	Check(ok && store->droppedBegins == 1 && current == 0 && occlusion->state == QUERY_ENDED
		&& GetQueryData(store, occlusion, &samples) == QUERY_DATA_READY, "a begin with no free slot dropped and counted; the last result stands");

	RetainQuery(store, event);
	ReleaseQuery(store, event, device->frameNumber);
	ReleaseQuery(store, event, device->frameNumber);
	ReleaseQuery(store, event, device->frameNumber);  // once too often: counted, not freed twice
	ReleaseQuery(store, occlusion, device->frameNumber);
	const bool waiting = LiveQueryCount(store) == 2;
	CollectReleasedQueries(store, device->frameNumber);
	Check(waiting && LiveQueryCount(store) == 0 && store->overReleases == 1, "released queries go once their frame has finished");
	DestroyQueryStore(store);
	delete store;
}

// -- bound state and render passes (vk_pass.cpp), in real frames
static bool AllPixels(const std::vector<unsigned char> &pixels, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	for (size_t i = 0; i < pixels.size(); i += 4)
		if (pixels[i] != r || pixels[i + 1] != g || pixels[i + 2] != b || pixels[i + 3] != a)
			return false;
	return true;
}

// CPU-writable textures (vk_texture.h CreateDynamicTexture, MapDynamicTexture; vk_pass.h RecordDynamicUploads).
static void RunDynamicTextures(Device *device)
{
	std::printf("-- textures the CPU writes\n");
	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	TextureStore *textures = new TextureStore;
	InitTextureStore(textures, resources, 1);
	CommandContext *context = new CommandContext;
	bool ok = CreateContext(context, device, resources, CONTEXT_IMMEDIATE, 0);
	PassState *state = new PassState;
	InitPassState(state, context);

	std::vector<unsigned char> initial(4 * 4, 7);
	Image *video = CreateDynamicTexture(textures, 4, 4, 65, initial.data(), 4);  // A8_UNORM, as WebM's
	Check(ok && video != nullptr && IsDynamicTexture(video, 4, 4, 65) && !IsDynamicTexture(video, 4, 2, 65) &&
		textures->dynamicPending == 1, "a dynamic texture made with its first contents waiting to be copied");
	void *data = nullptr;
	uint32_t pitch = 0;
	// written again before the render thread got to it: the new contents replace the waiting ones
	ok = ok && video != nullptr && MapDynamicTexture(textures, video, &data, &pitch) && pitch == 4 && textures->dynamicPending == 0;
	Check(ok && !MapDynamicTexture(textures, video, &data, &pitch), "a mapped texture can't be mapped twice");
	if (ok)
	{
		memset(data, 0x42, 16);
		UnmapDynamicTexture(textures, video);
	}
	std::vector<unsigned char> pixels(16);
	for (int frameIndex = 0; ok && frameIndex < 4; ++frameIndex)
	{
		VkCommandBuffer frame = VK_NULL_HANDLE;
		ok = BeginFrame(device, &frame) == FRAME_OK;
		VkCommandBuffer commands = ok ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
		ok = ok && commands != VK_NULL_HANDLE;
		if (!ok)
			break;
		RecordDynamicUploads(state, textures);
		// the next frame's contents, written while this one is recorded
		ok = MapDynamicTexture(textures, video, &data, &pitch);
		if (ok)
		{
			memset(data, 0x50 + frameIndex, 16);
			UnmapDynamicTexture(textures, video);
		}
		EndPass(state);
		ok = ok && EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK;
		if (frameIndex == 0)
		{
			device->vk.DeviceWaitIdle(device->handle);
			Check(ok && ReadImage(resources, video, 0, 0, pixels.data()) && pixels[0] == 0x42 && pixels[15] == 0x42,
				"the contents unmapped before a frame are in the image the frame samples");
		}
	}
	device->vk.DeviceWaitIdle(device->handle);
	const DynamicTexture &dynamic = textures->dynamic[video != nullptr ? video->dynamic - 1 : 0];
	uint32_t copies = 0;
	for (StagingTexture *copy : dynamic.copies)
		copies += copy != nullptr;
	Check(ok && ReadImage(resources, video, 0, 0, pixels.data()) && pixels[0] == 0x52 && copies <= FRAME_SLOTS + 2,
		"each frame copies the contents written before it; copies on the GPU are not written over, and are used again");
	ReleaseEngineTexture(textures, video, device->frameNumber);
	CollectReleasedTextures(textures, device->frameNumber);
	Check(textures->dynamicPending == 0 && !dynamic.live, "a released dynamic texture takes its waiting contents and copies with it");

	delete state;
	DestroyContext(context);
	delete context;
	DestroyTextureStore(textures);
	delete textures;
	DestroyResources(resources);
	delete resources;
	DestroyAllocator(allocator);
	delete allocator;
}

static void RunPasses(Device *device)
{
	std::printf("-- bound targets and passes\n");
	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	TextureStore *textures = new TextureStore;
	InitTextureStore(textures, resources, 1);
	TargetStore *targets = new TargetStore;
	InitTargetStore(targets, textures);
	CommandContext *context = new CommandContext;
	bool ok = CreateContext(context, device, resources, CONTEXT_IMMEDIATE, 0);
	PassState *state = new PassState;
	InitPassState(state, context);

	const EngineTextureDesc colorDesc = {ENGINE_MAP_2D, 8, 8, 1, 1, ENGINE_IMAGE_TARGET, 28};
	Image *a = CreateEngineTexture(textures, &colorDesc, nullptr);
	Image *b = CreateEngineTexture(textures, &colorDesc, nullptr);
	const ImageDesc depthDesc = {IMAGE_2D, 8, 8, 1, 1, 0x2C, 1, IMAGE_DEPTH_TARGET};
	Image *depth = CreateStoreImage(textures, &depthDesc);
	TargetView *aView = CreateTargetView(targets, a, 28, 0);
	TargetView *bView = CreateTargetView(targets, b, 28, 0);
	TargetView *depthView = CreateTargetView(targets, depth, 0x2D, 0);
	TargetView *back = CreateBackBufferView(targets, device->swapchain.extent.width, device->swapchain.extent.height, device->swapchain.format);
	ok = ok && a && b && depth && aView && bView && depthView && back;
	StagingTexture *staging = nullptr;
	Image *plane = nullptr;
	Check(ok, "targets made");

	VkCommandBuffer frame = VK_NULL_HANDLE;
	ok = ok && BeginFrame(device, &frame) == FRAME_OK;
	VkCommandBuffer commands = ok ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
	ok = ok && commands != VK_NULL_HANDLE;
	if (ok)
	{
		const float red[4] = {1, 0, 0, 1}, green[4] = {0, 1, 0, 1}, blue[4] = {0, 0, 1, 1};
		// a target and a depth buffer, cleared before anything is drawn: the clears become the pass's load operations
		SetTargets(state, &aView, 1, depthView);
		ClearColor(state, aView, red);
		ClearDepthStencil(state, depthView, CLEAR_DEPTH | CLEAR_STENCIL, 0.0f, 0);
		Check(state->passes == 0 && state->clearColor[0] && state->clearDepthFlags == 3, "clears of bound views wait for the pass");
		PassFormats formats;
		Check(PrepareDraw(state, &formats) == commands && state->open && state->passes == 1 && formats.colorCount == 1
			&& formats.colors[0] == VK_FORMAT_R8G8B8A8_UNORM && formats.depth != VK_FORMAT_UNDEFINED && formats.stencil == formats.depth,
			"a draw opens one pass, with the attachments' formats");
		// the target bound as a texture while it is drawn into: Direct3D unbinds it, and so does the pass
		SetShaderResource(state, 0, a);
		PrepareDraw(state, nullptr);
		Check(state->conflicts == 1 && state->textures[0] == nullptr && state->passes == 1, "a texture that is a bound target is unbound");
		// the back buffer as target, the first target as texture: it moves to shader-read outside the pass
		SetTargets(state, &back, 1, nullptr);
		Check(!state->open, "changing targets ends the pass");
		SetShaderResource(state, 0, a);
		PrepareDraw(state, nullptr);
		Check(state->open && state->passes == 2 && a->mipLayouts[0] == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, "a target read as a texture: shader-read, then the pass");
		ClearColor(state, back, green);  // inside the open pass
		// a view that isn't bound is cleared in a pass of its own; the bound targets' pass opens again for the next draw
		ClearColor(state, bView, blue);
		Check(!state->open && state->passes == 3 && b->mipLayouts[0] == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, "an unbound view's clear is a pass of its own");
		PrepareDraw(state, nullptr);
		Check(state->open && state->passes == 4, "the next draw reopens the bound targets' pass");
		// a texture that was drawn into earlier in the pass: the pass ends, the layout changes, the pass reopens
		SetShaderResource(state, 1, b);
		PrepareDraw(state, nullptr);
		Check(state->open && state->passes == 5 && b->mipLayouts[0] == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, "a layout change ends and reopens the pass");
		// a Bink plane: written by the CPU into a staging texture, copied into the image the material samples
		staging = CreateStagingTexture(textures, 8, 8, 1, 0x3D);
		const ImageDesc planeDesc = {IMAGE_2D, 8, 8, 1, 1, 0x3D, 1, IMAGE_SAMPLED};
		plane = CreateStoreImage(textures, &planeDesc);
		if (staging != nullptr && plane != nullptr)
		{
			for (uint32_t i = 0; i < 64; ++i)
				static_cast<unsigned char *>(staging->buffer.memory.mapped)[i] = static_cast<unsigned char>(i * 3);
			CopyStagingToImage(state, staging, plane);
		}
		Check(!state->open && plane != nullptr && plane->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, "a staging copy ends the pass and leaves the image readable");
		EndPass(state);
		ok = EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK;
	}
	device->vk.DeviceWaitIdle(device->handle);
	std::vector<unsigned char> pixels(8 * 8 * 4);
	if (ok)
	{
		a->layout = a->mipLayouts[0];
		b->layout = b->mipLayouts[0];
		ok = ReadImage(resources, a, 0, 0, pixels.data()) && AllPixels(pixels, 255, 0, 0, 255);
		ok = ok && ReadImage(resources, b, 0, 0, pixels.data()) && AllPixels(pixels, 0, 0, 255, 255);
	}
	Check(ok, "the frame submitted with the context's commands: each target holds its clear");
	bool copied = ok && plane != nullptr && ReadImage(resources, plane, 0, 0, pixels.data());
	for (uint32_t i = 0; copied && i < 64; ++i)
		copied = pixels[i] == static_cast<unsigned char>(i * 3);
	Check(copied, "the staging texture's bytes in the image");
	ReleaseStagingTexture(textures, staging, 0);
	ReleaseEngineTexture(textures, plane, 0);

	ReleaseTargetView(targets, aView, 0);
	ReleaseTargetView(targets, bView, 0);
	ReleaseTargetView(targets, depthView, 0);
	ReleaseTargetView(targets, back, 0);
	ReleaseEngineTexture(textures, a, 0);
	ReleaseEngineTexture(textures, b, 0);
	ReleaseEngineTexture(textures, depth, 0);
	delete state;
	DestroyContext(context);
	delete context;
	DestroyTargetStore(targets);
	delete targets;
	DestroyTextureStore(textures);
	delete textures;
	DestroyResources(resources);
	delete resources;
	DestroyAllocator(allocator);
	delete allocator;
}

// Copies, resolves and mips outside passes (vk_pass.h: CopyImage, CopyFirstMip, ResolveImage, GenerateMips,
// CopyStagingToImage into a volume, CopyBackBuffer), each read back.
static void RunCopies(Device *device)
{
	std::printf("-- copies, resolves and mips\n");
	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	TextureStore *textures = new TextureStore;
	InitTextureStore(textures, resources, 4);
	TargetStore *targets = new TargetStore;
	InitTargetStore(targets, textures);
	CommandContext *context = new CommandContext;
	bool ok = CreateContext(context, device, resources, CONTEXT_IMMEDIATE, 0);
	PassState *state = new PassState;
	InitPassState(state, context);

	// an 8 x 8 target with its 4 mips, a multisampled one, and sampled images to copy into
	const EngineTextureDesc mipsDesc = {ENGINE_MAP_2D, 8, 8, 1, 0, ENGINE_IMAGE_TARGET, 28};
	Image *target = CreateEngineTexture(textures, &mipsDesc, nullptr);
	const EngineTextureDesc msDesc = {ENGINE_MAP_2D, 8, 8, 1, 1, ENGINE_IMAGE_TARGET | ENGINE_IMAGE_MULTISAMPLE, 28};
	Image *multisampled = CreateEngineTexture(textures, &msDesc, nullptr);
	const ImageDesc sampledMips = {IMAGE_2D, 8, 8, 1, 4, 28, 1, IMAGE_SAMPLED};
	Image *copy = CreateStoreImage(textures, &sampledMips);
	const ImageDesc sampledOne = {IMAGE_2D, 8, 8, 1, 1, 28, 1, IMAGE_SAMPLED};
	Image *resolved = CreateStoreImage(textures, &sampledOne);
	Image *backCopy = nullptr;
	const ImageDesc small = {IMAGE_2D, 4, 4, 1, 1, 28, 1, IMAGE_SAMPLED};
	Image *corner = CreateStoreImage(textures, &small);
	const ImageDesc volumeDesc = {IMAGE_3D, 4, 4, 2, 1, 28, 1, IMAGE_SAMPLED};
	Image *volume = CreateStoreImage(textures, &volumeDesc);
	StagingTexture *staging = CreateStagingTexture(textures, 4, 4, 2, 28);
	TargetView *targetView = target != nullptr ? CreateTargetView(targets, target, 28, 0) : nullptr;
	TargetView *msView = multisampled != nullptr ? CreateTargetView(targets, multisampled, 28, 0) : nullptr;
	TargetView *back = CreateBackBufferView(targets, device->swapchain.extent.width, device->swapchain.extent.height, device->swapchain.format);
	const bool readBack = (device->swapchain.usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
	if (readBack)
	{
		const ImageDesc backDesc = {IMAGE_2D, device->swapchain.extent.width, device->swapchain.extent.height, 1, 1, 28, 1, IMAGE_SAMPLED};
		backCopy = CreateStoreImage(textures, &backDesc);
	}
	ok = ok && target && multisampled && multisampled->desc.samples == 4 && copy && resolved && corner && volume && staging &&
		targetView && msView && back && (!readBack || backCopy);
	Check(ok, "images made (one with 4 samples)");

	VkCommandBuffer frame = VK_NULL_HANDLE;
	ok = ok && BeginFrame(device, &frame) == FRAME_OK;
	VkCommandBuffer commands = ok ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
	ok = ok && commands != VK_NULL_HANDLE;
	if (ok)
	{
		const float green[4] = {0, 1, 0, 1}, blue[4] = {0, 0, 1, 1}, red[4] = {1, 0, 0, 1};
		ClearColor(state, targetView, green);
		ClearColor(state, msView, blue);
		SetTargets(state, &back, 1, nullptr);
		ClearColor(state, back, red);
		PrepareDraw(state, nullptr);  // the back buffer's pass open, as in a frame
		GenerateMips(state, target);
		Check(!state->open && target->mipLayouts[0] == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL &&
			target->mipLayouts[3] == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, "mips made outside the pass; a target's mips stay in transfer layouts");
		CopyImage(state, copy, target);
		Check(copy->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL && target->mipLayouts[1] == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
			"CopyResource of every mip; the sampled image back to shader-read");
		ResolveImage(state, resolved, multisampled);
		CopyFirstMip(state, corner, target);
		for (uint32_t i = 0; i < 4 * 4 * 2 * 4; ++i)
			static_cast<unsigned char *>(staging->buffer.memory.mapped)[i] = static_cast<unsigned char>(i);
		CopyStagingToImage(state, staging, volume);
		if (readBack)
			CopyBackBuffer(state, backCopy);
		// the bound back buffer is drawn to again afterwards: its pass reopens
		PrepareDraw(state, nullptr);
		Check(state->open, "the back buffer's pass reopens after the copies");
		EndPass(state);
		ok = EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK;
	}
	device->vk.DeviceWaitIdle(device->handle);
	Check(ok, "the frame with the copies submitted");
	std::vector<unsigned char> pixels(8 * 8 * 4);
	Check(ok && ReadImage(resources, copy, 3, 0, pixels.data()) && pixels[0] == 0 && pixels[1] == 255 && pixels[2] == 0 && pixels[3] == 255,
		"the target's green filtered down to its last mip and copied with the rest");
	Check(ok && ReadImage(resources, resolved, 0, 0, pixels.data()) && AllPixels(pixels, 0, 0, 255, 255), "the multisampled blue resolved");
	pixels.assign(4 * 4 * 4, 0);
	Check(ok && ReadImage(resources, corner, 0, 0, pixels.data()) && AllPixels(pixels, 0, 255, 0, 255), "the first mip's corner copied into a smaller image");
	pixels.assign(4 * 4 * 2 * 4, 0);
	bool volumeOk = ok && ReadImage(resources, volume, 0, 0, pixels.data());
	for (uint32_t i = 0; volumeOk && i < pixels.size(); ++i)
		volumeOk = pixels[i] == static_cast<unsigned char>(i);
	Check(volumeOk, "a staging volume's two slices in the volume");
	if (readBack)
	{
		pixels.assign(size_t(device->swapchain.extent.width) * device->swapchain.extent.height * 4, 0);
		Check(ok && ReadImage(resources, backCopy, 0, 0, pixels.data()) && AllPixels(pixels, 255, 0, 0, 255),
			"the back buffer's red copied, in the image's channel order");
	}

	// a frame that is not presented (a high-resolution screenshot's tile): its copy read back once it is waited for,
	// and the next frame drawing on into the same, kept swapchain image
	StagingTexture *readback = readBack ? CreateReadbackTexture(textures, device->swapchain.extent.width, device->swapchain.extent.height, 28) : nullptr;
	StagingTexture *again = readBack ? CreateReadbackTexture(textures, device->swapchain.extent.width, device->swapchain.extent.height, 28) : nullptr;
	if (readBack)
	{
		const float yellow[4] = {1, 1, 0, 1};
		bool unpresented = ok && BeginFrame(device, &frame) == FRAME_OK;
		commands = unpresented ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
		unpresented = unpresented && commands != VK_NULL_HANDLE && readback != nullptr && again != nullptr;
		const uint32_t image = device->imageIndex;
		uint32_t unpresentedFrame = 0;
		if (unpresented)
		{
			SetTargets(state, &back, 1, nullptr);
			ClearColor(state, back, yellow);
			PrepareDraw(state, nullptr);
			CopyBackBuffer(state, backCopy);
			CopyImageToStaging(state, readback, backCopy);
			EndPass(state);
			unpresentedFrame = device->frameNumber;
			unpresented = EndContext(context) && EndFrame(device, &commands, 1, false) == FRAME_OK && device->imageHeld;
		}
		unpresented = unpresented && WaitFrame(device, unpresentedFrame) && FrameFinished(device, unpresentedFrame);
		const unsigned char *bytes = readback != nullptr ? static_cast<const unsigned char *>(readback->buffer.memory.mapped) : nullptr;
		Check(unpresented && bytes != nullptr && bytes[0] == 255 && bytes[1] == 255 && bytes[2] == 0 && bytes[3] == 255,
			"a frame submitted without presenting, waited for: its back buffer copy readable by the CPU");
		bool drawnOn = unpresented && BeginFrame(device, &frame) == FRAME_OK && device->imageIndex == image && !device->imageHeld;
		commands = drawnOn ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
		if (drawnOn && commands != VK_NULL_HANDLE)
		{
			SetTargets(state, &back, 1, nullptr);
			PrepareDraw(state, nullptr);  // nothing cleared: what the last frame drew is kept
			CopyBackBuffer(state, backCopy);
			CopyImageToStaging(state, again, backCopy);
			EndPass(state);
			const uint32_t presentedFrame = device->frameNumber;
			drawnOn = EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK && WaitFrame(device, presentedFrame);
		}
		else
			drawnOn = false;
		bytes = again != nullptr ? static_cast<const unsigned char *>(again->buffer.memory.mapped) : nullptr;
		Check(drawnOn && bytes != nullptr && bytes[0] == 255 && bytes[1] == 255 && bytes[2] == 0,
			"the next frame keeps the swapchain image and what it held, and presents it");
		device->vk.DeviceWaitIdle(device->handle);
	}

	ReleaseTargetView(targets, targetView, 0);
	ReleaseTargetView(targets, msView, 0);
	ReleaseTargetView(targets, back, 0);
	ReleaseStagingTexture(textures, staging, 0);
	ReleaseStagingTexture(textures, readback, 0);
	ReleaseStagingTexture(textures, again, 0);
	for (Image *image : {target, multisampled, copy, resolved, corner, volume, backCopy})
		if (image != nullptr)
			ReleaseEngineTexture(textures, image, 0);
	delete state;
	DestroyContext(context);
	delete context;
	DestroyTargetStore(targets);
	delete targets;
	DestroyTextureStore(textures);
	delete textures;
	DestroyResources(resources);
	delete resources;
	DestroyAllocator(allocator);
	delete allocator;
}


// -- the late latch (vk_latch.cpp): the compute shader against the CPU's arithmetic, a mouse report that arrives after
// the frame was submitted, and draws through the camera block

static int g_mouseX, g_mouseY;
static void MouseNow(int *x, int *y)
{
	*x = g_mouseX;
	*y = g_mouseY;
}

static bool MatricesAgree(const CameraLatchMatrices &a, const CameraLatchMatrices &b, float tolerance)
{
	const float *p = &a.clip[0][0], *q = &b.clip[0][0];
	for (int i = 0; i < 32; ++i)
		if (!(std::fabs(p[i] - q[i]) <= tolerance))
			return false;
	return true;
}

// Holds the queue until Release: what is submitted behind it waits.
struct QueueGate
{
	Device *device;
	VkSemaphore semaphore = VK_NULL_HANDLE;
	PFN_vkSignalSemaphore signal;

	explicit QueueGate(Device *d) : device(d)
	{
		signal = reinterpret_cast<PFN_vkSignalSemaphore>(device->vki.GetDeviceProcAddr(device->handle, "vkSignalSemaphore"));
		VkSemaphoreTypeCreateInfo type = {VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, nullptr, VK_SEMAPHORE_TYPE_TIMELINE, 0};
		VkSemaphoreCreateInfo info = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, &type, 0};
		device->vk.CreateSemaphore(device->handle, &info, nullptr, &semaphore);
		const uint64_t value = 1;
		const VkPipelineStageFlags stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
		VkTimelineSemaphoreSubmitInfo timeline = {VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO, nullptr, 1, &value, 0, nullptr};
		VkSubmitInfo submit = {VK_STRUCTURE_TYPE_SUBMIT_INFO, &timeline, 1, &semaphore, &stage, 0, nullptr, 0, nullptr};
		SubmitToQueue(device, 1, &submit, VK_NULL_HANDLE);
	}
	void Release()
	{
		const VkSemaphoreSignalInfo info = {VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO, nullptr, semaphore, 1};
		signal(device->handle, &info);
	}
	~QueueGate()
	{
		device->vk.DeviceWaitIdle(device->handle);
		device->vk.DestroySemaphore(device->handle, semaphore, nullptr);
	}
};

static CameraLatchParams LatchParams(std::mt19937 &random)
{
	std::uniform_real_distribution<float> unit(-1, 1);
	CameraLatchParams p = {};
	p.baseX = static_cast<int>(random());
	p.baseY = static_cast<int>(random());
	p.yawPerCount = -0.0002f * (1.5f + unit(random));
	p.pitchPerCount = 0.0002f * (1.5f + unit(random));
	const float pitch = 1.4f * unit(random);
	p.up[0] = 0;
	p.up[1] = std::cos(pitch);
	p.up[2] = -std::sin(pitch);
	p.maxTurn = 0.05f + 0.15f * std::fabs(unit(random));
	p.minPitch = -1.48f - pitch;
	p.maxPitch = 1.48f - pitch;
	p.scaleX = 0.7f + 0.5f * std::fabs(unit(random));
	p.scaleY = p.scaleX * 16.0f / 9.0f;
	return p;
}

static void SetLive(CameraLatch *latch, int x, int y, uint32_t sequence)
{
	const CameraLatchLive record = {x, y, sequence, CameraLatch_Check(x, y, sequence)};
	std::memcpy(LatchLive(latch), &record, sizeof(record));
}

static void RunLatch(Device *device, const char *shaderDir)
{
	std::printf("-- the late latch\n");
	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	CameraLatch *latch = new CameraLatch;
	bool ok = CreateLatch(latch, resources);
	Check(ok && LatchOnGpu(latch), "the latch's buffers and compute pipeline");
	latch->mouseNow = MouseNow;
	CommandContext *context = new CommandContext;
	ok = ok && LatchOnGpu(latch) && CreateContext(context, device, resources, CONTEXT_IMMEDIATE, 0);
	Buffer copy = {};
	const BufferDesc copyDesc = {sizeof(CameraLatchMatrices), VK_BUFFER_USAGE_TRANSFER_DST_BIT, BUFFER_READBACK};
	ok = ok && CreateBuffer(resources, &copyDesc, &copy);

	// one frame with the latch, held in the queue while `late` runs; the matrices its slot then has
	const auto frameOf = [&](uint32_t mode, const CameraLatchParams &params, auto late, CameraLatchMatrices *out) {
		VkCommandBuffer frame;
		if (BeginFrame(device, &frame) != FRAME_OK)
			return false;
		const uint32_t slot = device->frameNumber % FRAME_SLOTS;
		const VkCommandBuffer commands = BeginContext(context, slot, nullptr);
		BeginLatch(latch, commands, slot, mode, params);
		if (!EndContext(context))
			return false;
		bool done;
		{
			QueueGate gate(device);
			FinishLatch(latch, slot);
			done = EndFrame(device, &commands, 1, false) == FRAME_OK;
			late();
			gate.Release();
		}
		if (mode != CAMERA_LATCH_GPU)
		{
			const VkDescriptorBufferInfo at = LatchBinding(latch, slot, mode);
			std::memcpy(out, static_cast<const char *>(latch->shared.memory.mapped) + at.offset, sizeof(*out));
			return done;
		}
		done = done && CopyBuffer(resources, &latch->turned, LatchBinding(latch, slot, mode).offset, &copy, 0, sizeof(*out)) && FlushUploads(resources);
		std::memcpy(out, copy.memory.mapped, sizeof(*out));
		return done;
	};

	std::mt19937 random(2);
	bool cpu = ok, gpu = ok, torn = ok, lateReport = ok;
	for (int i = 0; ok && i < 60; ++i)
	{
		const CameraLatchParams params = LatchParams(random);
		const int dx = static_cast<int>(random() % 2001) - 1000, dy = static_cast<int>(random() % 2001) - 1000;
		const int x = static_cast<int>(static_cast<uint32_t>(params.baseX) + static_cast<uint32_t>(dx));
		const int y = static_cast<int>(static_cast<uint32_t>(params.baseY) + static_cast<uint32_t>(dy));
		CameraLatchMatrices want, got;
		CameraLatch_Matrices(params, x, y, &want);
		g_mouseX = x;
		g_mouseY = y;
		cpu = cpu && frameOf(CAMERA_LATCH_CPU, params, [] {}, &got) && std::memcmp(&got, &want, sizeof(got)) == 0;
		// the report comes when the frame is already in the queue
		SetLive(latch, params.baseX, params.baseY, i);
		g_mouseX = params.baseX;
		g_mouseY = params.baseY;
		gpu = gpu && frameOf(CAMERA_LATCH_GPU, params, [&] { SetLive(latch, x, y, i + 1); }, &got) && MatricesAgree(got, want, 2e-6f);
		CameraLatchMatrices still;
		CameraLatch_Matrices(params, params.baseX, params.baseY, &still);
		lateReport = lateReport && (dx * dx + dy * dy < 100 || !MatricesAgree(got, still, 1e-4f));
		// half a record: the counts the CPU had at the submission
		g_mouseX = x;
		g_mouseY = y;
		torn = torn && frameOf(CAMERA_LATCH_GPU, params, [&] { LatchLive(latch)->x ^= 0x5555; }, &got) && MatricesAgree(got, want, 2e-6f);
	}
	Check(cpu, "CPU latch: the matrices are the submission's mouse counts'");
	Check(gpu, "GPU latch: the compute shader's matrices are the CPU arithmetic's, to 2e-6");
	Check(gpu && lateReport, "GPU latch: a mouse report made after the frame was submitted is in the frame");
	Check(torn, "GPU latch: a torn record falls back to the counts at the submission");

	// draws through the camera block
	TextureStore *textures = new TextureStore;
	InitTextureStore(textures, resources, 1);
	TargetStore *targets = new TargetStore;
	InitTargetStore(targets, textures);
	BufferStore *buffers = new BufferStore;
	InitBufferStore(buffers, resources);
	SamplerTable *samplers = new SamplerTable;
	CreateSamplers(samplers, device);
	PipelineLayout *layout = new PipelineLayout;
	CreatePipelineLayout(layout, device, samplers, latch);
	PipelineCache cache;
	CreatePipelineCache(&cache, device, nullptr, 0);
	PipelineTable *pipelines = new PipelineTable;
	InitPipelineTable(pipelines, &cache, layout);
	PassState *state = new PassState;
	InitPassState(state, context);
	Shader vs = {}, ps = {};
	const std::vector<uint32_t> vsWords = ReadSpirv(std::string(shaderDir) + "/latch_test.vert.spv");
	const std::vector<uint32_t> psWords = ReadSpirv(std::string(shaderDir) + "/latch_test.frag.spv");
	ok = ok && !vsWords.empty() && !psWords.empty() && CreateShaderModule(device, vsWords.data(), static_cast<uint32_t>(vsWords.size()), &vs.module)
		&& CreateShaderModule(device, psWords.data(), static_cast<uint32_t>(psWords.size()), &ps.module);
	VertexLayout vertexLayout = {};
	vertexLayout.bindingCount = 1;
	vertexLayout.bindings[0] = {0, 8, VK_VERTEX_INPUT_RATE_VERTEX};
	vertexLayout.attributeCount = 1;
	vertexLayout.attributes[0] = {0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
	// everything right of the middle, and far enough out to stay covered when it is turned
	const float corners[4][2] = {{0, 4}, {4, 4}, {0, -4}, {4, -4}};
	EngineBuffer *vertices = CreateEngineBuffer(buffers, sizeof(corners), ENGINE_VERTEX_BUFFER, false, corners);
	const EngineTextureDesc targetDesc = {ENGINE_MAP_2D, 200, 8, 1, 1, ENGINE_IMAGE_TARGET, 28};
	Image *target = CreateEngineTexture(textures, &targetDesc, nullptr);
	TargetView *view = CreateTargetView(targets, target, 28, 0);
	ok = ok && vertices && view && FlushEngineTextures(textures) && FlushUploads(resources);
	CameraLatchParams params = {};
	params.yawPerCount = -0.001f;
	params.pitchPerCount = 0.001f;
	params.up[1] = 1;
	params.maxTurn = 0.2f;
	params.minPitch = -1;
	params.maxPitch = 1;
	params.scaleX = params.scaleY = 1;
	for (uint32_t mode = CAMERA_LATCH_OFF; mode <= CAMERA_LATCH_GPU; ++mode)
	{
		g_mouseX = 100;  // a tenth of a radian to the right: the edge goes left by its tangent
		g_mouseY = 0;
		SetLive(latch, 100, 0, 1000 + mode);
		VkCommandBuffer frame;
		bool drawn = ok && BeginFrame(device, &frame) == FRAME_OK;
		if (drawn)
		{
			const uint32_t slot = device->frameNumber % FRAME_SLOTS;
			const VkCommandBuffer commands = BeginContext(context, slot, nullptr);
			if (mode != CAMERA_LATCH_OFF)
				BeginLatch(latch, commands, slot, mode, params);
			const float black[4] = {0, 0, 0, 1};
			SetShaders(state, &vs, &ps);
			SetVertexLayout(state, &vertexLayout);
			SetStateBits(state, 0x18000000u, 2u);
			SetVertexStream(state, 0, vertices, 0, 8);
			SetTargets(state, &view, 1, nullptr);
			SetViewport(state, 0, 0, 200, 8, 0, 1);
			SetScissor(state, 0, 0, 200, 8);
			ClearColor(state, view, black);
			state->cameraMode = mode;
			Draw(state, pipelines, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, 4, 0);
			EndPass(state);
			drawn = state->skippedDraws == 0 && EndContext(context);
			FinishLatch(latch, slot);
			drawn = EndFrame(device, &commands, 1) == FRAME_OK && drawn;
		}
		device->vk.DeviceWaitIdle(device->handle);
		std::vector<unsigned char> pixels(200 * 8 * 4);
		target->layout = target->mipLayouts[0];
		drawn = drawn && ReadImage(resources, target, 0, 0, pixels.data());
		int edge = 0;
		while (edge < 200 && pixels[4 * (200 * 4 + edge)] == 0)
			++edge;
		const int want = mode == CAMERA_LATCH_OFF ? 100 : static_cast<int>(100.0f - 100.0f * std::tan(0.1f) + 0.5f);
		const char *const names[] = {"off", "CPU", "GPU"};
		char what[160];
		std::snprintf(what, sizeof(what), "a draw with the latch %s: the edge at the middle is drawn at %d of 200 (%d)", names[mode], edge, want);
		Check(drawn && edge == want, what);
	}
	if (vs.module)
		device->vk.DestroyShaderModule(device->handle, vs.module, nullptr);
	if (ps.module)
		device->vk.DestroyShaderModule(device->handle, ps.module, nullptr);
	DestroyPipelineTable(pipelines);
	DestroyPipelineCache(&cache);
	DestroyPipelineLayout(layout);
	DestroySamplers(samplers);
	DestroyBufferStore(buffers);
	DestroyTargetStore(targets);
	DestroyTextureStore(textures);
	DestroyBuffer(resources, &copy);
	DestroyContext(context);
	DestroyLatch(latch);
	DestroyResources(resources);
	DestroyAllocator(allocator);
	delete state;
	delete pipelines;
	delete layout;
	delete samplers;
	delete buffers;
	delete targets;
	delete textures;
	delete context;
	delete latch;
	delete resources;
	delete allocator;
}

// -- the low latency modes (vk_latency.cpp) with a driver that has both vendors' extensions: the real one behind a few
// functions that take the extensions out of what it is asked and write down what the renderer said

namespace fake {

struct Event
{
	char kind;  // S sleep, M marker, m sleep mode, A anti-lag input, P anti-lag present, a anti-lag off, Q submit, F present
	uint64_t frame;
	uint32_t value;
	VkSwapchainKHR swapchain;
};
std::vector<Event> events;
bool nvidia, amd, silent;
VkSemaphore signalled;
PFN_vkGetInstanceProcAddr next;
PFN_vkGetDeviceProcAddr nextDevice;
PFN_vkEnumerateDeviceExtensionProperties enumerate;
PFN_vkGetPhysicalDeviceFeatures2 features2;
PFN_vkCreateDevice createDevice;
PFN_vkCreateSwapchainKHR createSwapchain;
PFN_vkQueueSubmit submit;
PFN_vkQueuePresentKHR present;
bool latencySwapchain;

VkResult VKAPI_CALL Enumerate(VkPhysicalDevice physical, const char *layer, uint32_t *count, VkExtensionProperties *out)
{
	const uint32_t room = *count;
	const VkResult result = enumerate(physical, layer, count, out);
	if (out != nullptr)
	{
		const auto add = [&](const char *name) {
			if (*count < room)
			{
				out[*count] = {};
				std::strcpy(out[(*count)++].extensionName, name);
			}
		};
		if (nvidia)
			add(VK_NV_LOW_LATENCY_2_EXTENSION_NAME);
		if (nvidia)
			add(VK_KHR_PRESENT_ID_EXTENSION_NAME);
		if (amd)
			add("VK_AMD_anti_lag");
	}
	return result;
}

// takes the structures only the fake driver knows out of a chain; `see` looks at each
template <class See> const void *Strip(const void *chain, See see)
{
	VkBaseInStructure head = {};
	head.pNext = static_cast<const VkBaseInStructure *>(chain);
	for (VkBaseInStructure *at = &head; at->pNext != nullptr;)
	{
		if (see(at->pNext))
			at->pNext = at->pNext->pNext;
		else
			at = const_cast<VkBaseInStructure *>(at->pNext);
	}
	return head.pNext;
}

void VKAPI_CALL Features2(VkPhysicalDevice physical, VkPhysicalDeviceFeatures2 *features)
{
	const void *chain = features->pNext;
	for (VkBaseOutStructure *at = static_cast<VkBaseOutStructure *>(features->pNext); at != nullptr; at = at->pNext)
	{
		if (at->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR)
			reinterpret_cast<VkPhysicalDevicePresentIdFeaturesKHR *>(at)->presentId = nvidia;
		if (at->sType == static_cast<VkStructureType>(AMD_STRUCTURE_ANTI_LAG_FEATURES))
			reinterpret_cast<AmdAntiLagFeatures *>(at)->antiLag = amd;
	}
	bool only = chain != nullptr;  // the latency query asks for nothing else
	for (const VkBaseInStructure *at = static_cast<const VkBaseInStructure *>(chain); at != nullptr; at = at->pNext)
		only = only && (at->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR || at->sType == static_cast<VkStructureType>(AMD_STRUCTURE_ANTI_LAG_FEATURES));
	if (!only)
		features2(physical, features);
}

int asked;  // the extensions enabled: 1 low latency, 2 present id, 4 anti-lag; features 8 and 16
VkResult VKAPI_CALL CreateDevice(VkPhysicalDevice physical, const VkDeviceCreateInfo *info, const VkAllocationCallbacks *callbacks, VkDevice *device)
{
	VkDeviceCreateInfo real = *info;
	std::vector<const char *> names;
	for (uint32_t i = 0; i < info->enabledExtensionCount; ++i)
	{
		const char *name = info->ppEnabledExtensionNames[i];
		if (std::strcmp(name, VK_NV_LOW_LATENCY_2_EXTENSION_NAME) == 0)
			asked |= 1;
		else if (std::strcmp(name, VK_KHR_PRESENT_ID_EXTENSION_NAME) == 0)
			asked |= 2;
		else if (std::strcmp(name, "VK_AMD_anti_lag") == 0)
			asked |= 4;
		else
			names.push_back(name);
	}
	real.enabledExtensionCount = static_cast<uint32_t>(names.size());
	real.ppEnabledExtensionNames = names.data();
	real.pNext = Strip(info->pNext, [](const VkBaseInStructure *s) {
		if (s->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR)
			return asked |= reinterpret_cast<const VkPhysicalDevicePresentIdFeaturesKHR *>(s)->presentId ? 8 : 0, true;
		if (s->sType == static_cast<VkStructureType>(AMD_STRUCTURE_ANTI_LAG_FEATURES))
			return asked |= reinterpret_cast<const AmdAntiLagFeatures *>(s)->antiLag ? 16 : 0, true;
		return false;
	});
	return createDevice(physical, &real, callbacks, device);
}

VkResult VKAPI_CALL CreateSwapchain(VkDevice device, const VkSwapchainCreateInfoKHR *info, const VkAllocationCallbacks *callbacks, VkSwapchainKHR *swapchain)
{
	VkSwapchainCreateInfoKHR real = *info;
	latencySwapchain = false;
	real.pNext = Strip(info->pNext, [](const VkBaseInStructure *s) {
		if (s->sType != VK_STRUCTURE_TYPE_SWAPCHAIN_LATENCY_CREATE_INFO_NV)
			return false;
		latencySwapchain = reinterpret_cast<const VkSwapchainLatencyCreateInfoNV *>(s)->latencyModeEnable;
		return true;
	});
	return createSwapchain(device, &real, callbacks, swapchain);
}

VkResult VKAPI_CALL Submit(VkQueue queue, uint32_t count, const VkSubmitInfo *info, VkFence fence)
{
	if (count != 1)
		return submit(queue, count, info, fence);
	VkSubmitInfo real = *info;
	uint64_t frame = 0;
	real.pNext = Strip(info->pNext, [&](const VkBaseInStructure *s) {
		if (s->sType != VK_STRUCTURE_TYPE_LATENCY_SUBMISSION_PRESENT_ID_NV)
			return false;
		frame = reinterpret_cast<const VkLatencySubmissionPresentIdNV *>(s)->presentID;
		return true;
	});
	events.push_back({'Q', frame, 0, VK_NULL_HANDLE});
	return submit(queue, count, &real, fence);
}

VkResult VKAPI_CALL Present(VkQueue queue, const VkPresentInfoKHR *info)
{
	VkPresentInfoKHR real = *info;
	uint64_t frame = 0;
	real.pNext = Strip(info->pNext, [&](const VkBaseInStructure *s) {
		if (s->sType != VK_STRUCTURE_TYPE_PRESENT_ID_KHR)
			return false;
		frame = reinterpret_cast<const VkPresentIdKHR *>(s)->pPresentIds[0];
		return true;
	});
	events.push_back({'F', frame, 0, info->pSwapchains[0]});
	return present(queue, &real);
}

VkResult VKAPI_CALL SetLatencySleepMode(VkDevice, VkSwapchainKHR swapchain, const VkLatencySleepModeInfoNV *info)
{
	events.push_back({'m', 0, (info->lowLatencyMode ? 1u : 0u) | (info->lowLatencyBoost ? 2u : 0u), swapchain});
	return VK_SUCCESS;
}

VkResult VKAPI_CALL LatencySleep(VkDevice device, VkSwapchainKHR swapchain, const VkLatencySleepInfoNV *info)
{
	events.push_back({'S', 0, static_cast<uint32_t>(info->value), swapchain});
	if (!silent)
	{
		const VkSemaphoreSignalInfo signal = {VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO, nullptr, info->signalSemaphore, info->value};
		reinterpret_cast<PFN_vkSignalSemaphore>(nextDevice(device, "vkSignalSemaphore"))(device, &signal);
	}
	return VK_SUCCESS;
}

void VKAPI_CALL SetLatencyMarker(VkDevice, VkSwapchainKHR swapchain, const VkSetLatencyMarkerInfoNV *info)
{
	events.push_back({'M', info->presentID, static_cast<uint32_t>(info->marker), swapchain});
}

void VKAPI_CALL AntiLagUpdate(VkDevice, const AmdAntiLagData *data)
{
	const AmdAntiLagPresentationInfo *info = data->pPresentationInfo;
	const bool typed = data->sType == static_cast<VkStructureType>(AMD_STRUCTURE_ANTI_LAG_DATA) &&
		(info == nullptr || info->sType == static_cast<VkStructureType>(AMD_STRUCTURE_ANTI_LAG_PRESENTATION_INFO));
	const char kind = !typed ? '?' : data->mode == AMD_ANTI_LAG_OFF ? 'a' : info != nullptr && info->stage == AMD_ANTI_LAG_STAGE_INPUT ? 'A' : 'P';
	events.push_back({kind, info != nullptr ? info->frameIndex : 0, 0, VK_NULL_HANDLE});
}

PFN_vkVoidFunction VKAPI_CALL GetDevice(VkDevice device, const char *name)
{
	const PFN_vkVoidFunction real = nextDevice(device, name);
#define FAKE(function, keep, type) if (std::strcmp(name, function) == 0) return keep = reinterpret_cast<type>(real), reinterpret_cast<PFN_vkVoidFunction>
	FAKE("vkCreateSwapchainKHR", createSwapchain, PFN_vkCreateSwapchainKHR)(CreateSwapchain);
	FAKE("vkQueueSubmit", submit, PFN_vkQueueSubmit)(Submit);
	FAKE("vkQueuePresentKHR", present, PFN_vkQueuePresentKHR)(Present);
	if (nvidia && std::strcmp(name, "vkSetLatencySleepModeNV") == 0)
		return reinterpret_cast<PFN_vkVoidFunction>(SetLatencySleepMode);
	if (nvidia && std::strcmp(name, "vkLatencySleepNV") == 0)
		return reinterpret_cast<PFN_vkVoidFunction>(LatencySleep);
	if (nvidia && std::strcmp(name, "vkSetLatencyMarkerNV") == 0)
		return reinterpret_cast<PFN_vkVoidFunction>(SetLatencyMarker);
	if (amd && std::strcmp(name, "vkAntiLagUpdateAMD") == 0)
		return reinterpret_cast<PFN_vkVoidFunction>(AntiLagUpdate);
	return real;
}

PFN_vkVoidFunction VKAPI_CALL GetInstance(VkInstance instance, const char *name)
{
	const PFN_vkVoidFunction real = next(instance, name);
	FAKE("vkEnumerateDeviceExtensionProperties", enumerate, PFN_vkEnumerateDeviceExtensionProperties)(Enumerate);
	FAKE("vkGetPhysicalDeviceFeatures2", features2, PFN_vkGetPhysicalDeviceFeatures2)(Features2);
	FAKE("vkCreateDevice", createDevice, PFN_vkCreateDevice)(CreateDevice);
	FAKE("vkGetDeviceProcAddr", nextDevice, PFN_vkGetDeviceProcAddr)(GetDevice);
#undef FAKE
	return real;
}

std::string Take()
{
	std::string text;
	char item[40];
	for (const Event &e : events)
	{
		if (e.kind == 'M')
			std::snprintf(item, sizeof(item), "M%u:%llu ", e.value, static_cast<unsigned long long>(e.frame));
		else if (e.kind == 'S')
			std::snprintf(item, sizeof(item), "S ");
		else if (e.kind == 'm')
			std::snprintf(item, sizeof(item), "m%u ", e.value);
		else
			std::snprintf(item, sizeof(item), "%c%llu ", e.kind, static_cast<unsigned long long>(e.frame));
		text += item;
	}
	events.clear();
	return text;
}

}  // namespace fake

static int g_submitted;

static void CheckCalls(const char *what, const std::string &want)
{
	const std::string got = fake::Take();
	Check(got == want, what);
	if (got != want)
		std::printf("     called %s\n     wanted %s\n", got.c_str(), want.c_str());
}

static void RunLatency(const Host *realHost)
{
	std::printf("-- the low latency modes, with a driver that says it has the vendors' extensions\n");
	Host host = *realHost;
	fake::next = host.getInstanceProcAddr;
	host.getInstanceProcAddr = fake::GetInstance;
	for (int vendor = 0; vendor < 3; ++vendor)
	{
		fake::nvidia = vendor == 1;
		fake::amd = vendor == 2;
		fake::silent = false;
		fake::asked = 0;
		fake::events.clear();
		Device device;
		if (!CreateDevice(&device, &host))
		{
			Check(false, "the device with the fake driver");
			return;
		}
		SwapchainDesc desc = {};
		desc.width = 64;
		desc.height = 64;
		const float color[4] = {0, 0, 0, 1};
		uint64_t frame = 0;
		// one of the game's frames, as r_latency.cpp calls (the render thread's half in DrawFrame)
		const auto gameFrame = [&] {
			LatencySleep(&device, ++frame);
			LatencyMark(&device, frame, LATENCY_SIMULATION_START);
			LatencyMark(&device, frame, LATENCY_INPUT_SAMPLE);
			LatencyMark(&device, frame, LATENCY_SIMULATION_END);
			device.latency.drawn = frame;
			return DrawFrame(&device, color, nullptr) == FRAME_OK;
		};
		bool ok = CreateSwapchain(&device, &desc);
		if (vendor == 0)
		{
			Check(ok && fake::asked == 0 && !fake::latencySwapchain && LatencyHas(&device, LATENCY_BUILT_IN) && !LatencyHas(&device, LATENCY_REFLEX) &&
				!LatencyHas(&device, LATENCY_REFLEX_BOOST) && !LatencyHas(&device, LATENCY_ANTI_LAG), "neither extension: only the built-in mode is offered");
			LatencySetMode(&device, LATENCY_REFLEX);
			Check(device.latency.mode == LATENCY_OFF, "  and a mode the device lacks isn't set");
			LatencySetMode(&device, LATENCY_BUILT_IN);
			g_submitted = 0;
			device.latency.onSubmit = [] { ++g_submitted; };
			ok = gameFrame() && gameFrame() && gameFrame();
			CheckCalls("  built-in: no driver call around the frames", "Q0 F0 Q0 F0 Q0 F0 ");
			Check(ok && g_submitted == 3 && device.latency.submitted == 3 && LatencyWaitFinished(&device, 3, 5000000000ull) &&
				!LatencyWaitFinished(&device, 4, 1000000), "  each submission is told and counted, and its finish seen on the timeline");
		}
		else if (vendor == 1)
		{
			Check(ok && fake::asked == (1 | 2 | 8) && fake::latencySwapchain && LatencyHas(&device, LATENCY_REFLEX) && !LatencyHas(&device, LATENCY_ANTI_LAG),
				"Reflex: the extensions and the present id feature enabled, the swapchain made for it");
			ok = gameFrame();
			CheckCalls("  off: the frames keep their numbers, nothing else is called", "Q1 F1 ");
			LatencySetMode(&device, LATENCY_REFLEX);
			ok = ok && gameFrame() && gameFrame();
			CheckCalls("  on: sleep, then every marker in order under one number, on the submission and the present too",
				"m1 S M0:2 M6:2 M1:2 M2:2 Q2 M3:2 M4:2 F2 M5:2 S M0:3 M6:3 M1:3 M2:3 Q3 M3:3 M4:3 F3 M5:3 ");
			LatencySetMode(&device, LATENCY_REFLEX_BOOST);
			CheckCalls("  boost asks for the clocks too", "m3 ");
			desc.vsync = true;
			const VkSwapchainKHR before = device.swapchain.handle;
			ok = ok && CreateSwapchain(&device, &desc);
			Check(ok && device.swapchain.handle != before && fake::events.size() == 1 && fake::events[0].swapchain == device.swapchain.handle,
				"  a new swapchain is put in the mode at once");
			fake::events.clear();
			device.latency.drawn = 3;  // the same frame drawn again
			ok = ok && DrawFrame(&device, color, nullptr) == FRAME_OK;
			CheckCalls("  a frame presented twice goes without a number the second time", "Q0 F0 ");
			LatencySetMode(&device, LATENCY_OFF);
			CheckCalls("  off again tells the driver", "m0 ");
			LatencySetMode(&device, LATENCY_REFLEX);
			fake::silent = true;
			const auto start = std::chrono::steady_clock::now();
			LatencySleep(&device, ++frame);
			const double waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
			Check(waited > 0.05 && waited < 1.0, "  a driver that never answers holds a frame a tenth of a second, no longer");
			DestroySwapchain(&device);
			fake::events.clear();
			LatencySleep(&device, ++frame);
			LatencyMark(&device, frame, LATENCY_SIMULATION_START);
			CheckCalls("  without a swapchain nothing is called", "");
		}
		else
		{
			Check(ok && fake::asked == (4 | 16) && !fake::latencySwapchain && LatencyHas(&device, LATENCY_ANTI_LAG) && !LatencyHas(&device, LATENCY_REFLEX),
				"Anti-Lag 2: the extension and its feature enabled");
			ok = gameFrame();
			CheckCalls("  off: nothing called", "Q0 F0 ");
			LatencySetMode(&device, LATENCY_ANTI_LAG);
			ok = ok && gameFrame() && gameFrame();
			CheckCalls("  on: told before the input and before the present, with the same frame number", "A2 Q0 P2 F0 A3 Q0 P3 F0 ");
			LatencySetMode(&device, LATENCY_BUILT_IN);
			ok = ok && gameFrame();
			CheckCalls("  another mode turns it off once", "a0 Q0 F0 ");
		}
		Check(ok, "  every frame drawn and presented");
		DestroyDevice(&device);
	}
}

// -- drawing from the bound state (vk_draw.cpp): what R_DrawIndexedPrimitive and the functions before it do
static void RunDraws(Device *device, const char *shaderDir)
{
	std::printf("-- draws from the bound state\n");
	SamplerTable *samplers = new SamplerTable;
	CreateSamplers(samplers, device);
	PipelineLayout *layout = new PipelineLayout;
	TestLatch latch(device);
	CreatePipelineLayout(layout, device, samplers, latch.latch);
	PipelineCache cache;
	CreatePipelineCache(&cache, device, nullptr, 0);
	PipelineTable *pipelines = new PipelineTable;
	InitPipelineTable(pipelines, &cache, layout);
	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	TextureStore *textures = new TextureStore;
	InitTextureStore(textures, resources, 1);
	TargetStore *targets = new TargetStore;
	InitTargetStore(targets, textures);
	BufferStore *buffers = new BufferStore;
	InitBufferStore(buffers, resources);
	CommandContext *context = new CommandContext;
	bool ok = CreateContext(context, device, resources, CONTEXT_IMMEDIATE, 0);
	PassState *state = new PassState;
	InitPassState(state, context);

	Shader vs = {}, ps = {};
	const std::vector<uint32_t> vsWords = ReadSpirv(std::string(shaderDir) + "/pipeline_test.vert.spv");
	const std::vector<uint32_t> psWords = ReadSpirv(std::string(shaderDir) + "/pipeline_test.frag.spv");
	ok = ok && !vsWords.empty() && !psWords.empty() && CreateShaderModule(device, vsWords.data(), static_cast<uint32_t>(vsWords.size()), &vs.module)
		&& CreateShaderModule(device, psWords.data(), static_cast<uint32_t>(psWords.size()), &ps.module);
	VertexLayout vertexLayout = {};
	vertexLayout.bindingCount = 1;
	vertexLayout.bindings[0] = {1, 16, VK_VERTEX_INPUT_RATE_VERTEX};  // the engine's stream 1, to check streams map by number
	vertexLayout.attributeCount = 2;
	vertexLayout.attributes[0] = {0, 1, VK_FORMAT_R32G32_SFLOAT, 0};
	vertexLayout.attributes[1] = {1, 1, VK_FORMAT_R32G32_SFLOAT, 8};
	// four corners and two clockwise triangles (Direct3D's front faces), drawn from index 3 with base vertex 2
	const float corners[6][4] = {{9, 9, 9, 9}, {9, 9, 9, 9}, {-1, 1, 0, 0}, {1, 1, 1, 0}, {-1, -1, 0, 1}, {1, -1, 1, 1}};
	const uint16_t indices[9] = {7, 7, 7, 0, 1, 2, 1, 3, 2};
	EngineBuffer *vertexBuffer = CreateEngineBuffer(buffers, sizeof(corners), ENGINE_VERTEX_BUFFER, false, corners);
	EngineBuffer *indexBuffer = CreateEngineBuffer(buffers, sizeof(indices), ENGINE_INDEX_BUFFER, false, indices);
	const unsigned char texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
	const SubresourceData texelData = {texels, 8, 0};
	const EngineTextureDesc textureDesc = {ENGINE_MAP_2D, 2, 2, 1, 1, 0, 28};
	Image *texture = CreateEngineTexture(textures, &textureDesc, &texelData);
	const EngineTextureDesc targetDesc = {ENGINE_MAP_2D, 32, 32, 1, 1, ENGINE_IMAGE_TARGET, 28};
	Image *first = CreateEngineTexture(textures, &targetDesc, nullptr);
	Image *second = CreateEngineTexture(textures, &targetDesc, nullptr);
	TargetView *firstView = CreateTargetView(targets, first, 28, 0);
	TargetView *secondView = CreateTargetView(targets, second, 28, 0);
	ok = ok && vertexBuffer && indexBuffer && texture && firstView && secondView && FlushEngineTextures(textures) && FlushUploads(resources);
	Check(ok, "shaders, engine buffers, a texture and two targets made");

	const uint32_t WRITE = 0x18000000u, NODEPTH = 2u;
	const float offset[4] = {0, 0, 0.5f, 0}, tint[4] = {1, 1, 1, 1}, halfTint[4] = {0.5f, 1, 1, 1};
	VkCommandBuffer frame = VK_NULL_HANDLE;
	ok = ok && BeginFrame(device, &frame) == FRAME_OK;
	VkCommandBuffer commands = ok ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
	ok = ok && commands != VK_NULL_HANDLE;
	if (ok)
	{
		const float black[4] = {0, 0, 0, 1};
		SetShaders(state, &vs, &ps);
		SetVertexLayout(state, &vertexLayout);
		SetStateBits(state, WRITE, NODEPTH);
		SetVertexStream(state, 1, vertexBuffer, 0, 16);
		SetIndexBuffer(state, indexBuffer, 0);
		SetSampler(state, 0, GetSamplerIndex(samplers, 0, 0x00));  // point, wrapping
		SetConstants(state, 0, offset, sizeof(offset));
		SetConstants(state, 1, tint, sizeof(tint));
		// into the first target: the texture
		SetTargets(state, &firstView, 1, nullptr);
		SetViewport(state, 0, 0, 32, 32, 0, 1);
		ClearColor(state, firstView, black);
		SetShaderResource(state, 0, texture);
		DrawIndexed(state, pipelines, 6, 3, 2);
		// into the second: the first target read back through the texture register, with red halved
		SetTargets(state, &secondView, 1, nullptr);
		SetShaderResource(state, 0, first);
		SetConstants(state, 1, halfTint, sizeof(halfTint));
		DrawIndexed(state, pipelines, 6, 3, 2);
		Check(state->draws == 2 && state->skippedDraws == 0 && pipelines->count == 1, "two draws, one pipeline made and found again");
		Check(state->stats.attempts == 2 && state->stats.pipelineLookups == 1 && state->stats.samplerLookups == 1 &&
			state->stats.dynamicWrites == 5 && state->stats.vertexBinds == 1 && state->stats.indexBinds == 1,
			"only constants and textures change for the second draw");
		Check(state->stats.descriptorPushes == 2 && state->stats.descriptorsWritten == 23,
			"full set followed by cb1 and t0 only");
		// a draw with an unbound texture register reads zeros, as Direct3D's unbound view does
		SetShaderResource(state, 0, nullptr);
		SetScissor(state, 0, 0, 16, 32);  // only the left half
		DrawIndexed(state, pipelines, 6, 3, 2);
		Check(state->stats.dynamicWrites == 6, "scissor change sends one command");
		Check(state->stats.descriptorPushes == 3 && state->stats.descriptorsWritten == 24,
			"unbinding t0 updates only that descriptor");
		DrawIndexed(state, pipelines, 6, 3, 2);
		Check(state->stats.descriptorPushes == 3, "unchanged set needs no descriptor push");
		SetVertexStream(state, 1, nullptr, 0, 0);
		DrawIndexed(state, pipelines, 6, 3, 2);
		Check(state->draws == 4 && state->skippedDraws == 1, "a draw from a stream with no buffer is skipped, not recorded");
		EndPass(state);
		ok = EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK;
	}
	device->vk.DeviceWaitIdle(device->handle);
	std::vector<unsigned char> pixels(32 * 32 * 4);
	const float red[4] = {1, 0, 0, 1}, green[4] = {0, 1, 0, 1}, blue[4] = {0, 0, 1, 1}, white[4] = {1, 1, 1, 1};
	const float halfRed[4] = {0.5f, 0, 0, 1}, halfWhite[4] = {0.5f, 1, 1, 1}, zero[4] = {0, 0, 0, 0};
	bool drawn = false, chained = false;
	if (ok)
	{
		first->layout = first->mipLayouts[0];
		second->layout = second->mipLayouts[0];
		drawn = ReadImage(resources, first, 0, 0, pixels.data()) && QuadrantIs(pixels, 32, 0, red) && QuadrantIs(pixels, 32, 1, green)
			&& QuadrantIs(pixels, 32, 2, blue) && QuadrantIs(pixels, 32, 3, white);
		chained = ReadImage(resources, second, 0, 0, pixels.data()) && QuadrantIs(pixels, 32, 0, zero) && QuadrantIs(pixels, 32, 2, zero)
			&& QuadrantIs(pixels, 32, 1, green) && QuadrantIs(pixels, 32, 3, halfWhite);
		(void)halfRed;
	}
	Check(drawn, "a textured quad from the bound streams, indices, constants, texture and sampler, in Direct3D's orientation");
	// two more frames with the constants left as they were: the second reuses the first frame's ring, where something
	// else is allocated first, so the draw is right only if the constants were uploaded again
	bool later = ok;
	for (int f = 0; later && f < 2; ++f)
	{
		later = BeginFrame(device, &frame) == FRAME_OK;
		commands = later ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
		later = later && commands != VK_NULL_HANDLE;
		if (!later)
			break;
		const float garbage[4] = {5, 5, 5, 5}, black[4] = {0, 0, 0, 1};
		SetConstants(state, 2, garbage, sizeof(garbage));
		SetTargets(state, &firstView, 1, nullptr);
		ClearColor(state, firstView, black);
		SetShaderResource(state, 0, texture);
		SetScissor(state, 0, 0, 32, 32);
		SetVertexStream(state, 1, vertexBuffer, 0, 16);
		DrawIndexed(state, pipelines, 6, 3, 2);
		EndPass(state);
		later = EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK;
	}
	device->vk.DeviceWaitIdle(device->handle);
	if (later)
	{
		first->layout = first->mipLayouts[0];
		later = ReadImage(resources, first, 0, 0, pixels.data()) && QuadrantIs(pixels, 32, 0, halfRed) && QuadrantIs(pixels, 32, 1, green)
			&& QuadrantIs(pixels, 32, 3, halfWhite);
	}
	Check(later, "constants bound in an earlier frame are uploaded again into the frame drawing with them");

	Check(state->stats.samplerLookups == 3 && state->stats.pipelineLookups == 3, "each new recording rebinds its state");
	// a non-indexed triangle strip (the WebM capture's quad), drawn with bindings read out first and set back after
	bool strip = later && BeginFrame(device, &frame) == FRAME_OK;
	commands = strip ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
	strip = strip && commands != VK_NULL_HANDLE;
	bool restored = false;
	if (strip)
	{
		const float black[4] = {0, 0, 0, 1};
		SetConstants(state, 1, tint, sizeof(tint));
		PassBindings saved;
		SaveBindings(state, &saved);
		SetSampler(state, 1, GetSamplerIndex(samplers, 0, 0x20));
		SetTargets(state, &secondView, 1, nullptr);
		ClearColor(state, secondView, black);
		SetShaderResource(state, 0, texture);
		SetScissor(state, 0, 0, 32, 32);
		const uint32_t before = state->draws;
		Draw(state, pipelines, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, 4, 2);
		strip = state->draws == before + 1 && pipelines->count == 2;
		SetShaders(state, nullptr, nullptr);
		SetVertexStream(state, 1, nullptr, 0, 0);
		RestoreBindings(state, &saved);
		restored = state->samplers[1] == saved.samplers[1] && state->colorCount == saved.colorCount && state->colors[0] == saved.colors[0] && state->vertexShader == &vs &&
			state->streams[1].buffer == vertexBuffer && state->textures[0] == saved.textures[0];
		EndPass(state);
		strip = EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK && strip;
	}
	device->vk.DeviceWaitIdle(device->handle);
	if (strip)
	{
		second->layout = second->mipLayouts[0];
		strip = ReadImage(resources, second, 0, 0, pixels.data()) && QuadrantIs(pixels, 32, 0, red) && QuadrantIs(pixels, 32, 1, green)
			&& QuadrantIs(pixels, 32, 2, blue) && QuadrantIs(pixels, 32, 3, white);
	}
	Check(strip, "a non-indexed triangle strip: its own pipeline, the same quad");
	Check(restored, "bindings read out and set back: targets, shaders, streams and textures as they were");

	// a worker: its own commands, drawing the first target (cleared on the render thread) into the second; the render
	// thread executes them, bringing each mip into the layout the worker's commands start from
	CommandContext *workerContext = new CommandContext;
	PassState *worker = new PassState;
	bool workerOk = later && CreateContext(workerContext, device, resources, CONTEXT_DEFERRED, 0);
	if (workerOk)
	{
		InitPassState(worker, workerContext);
		workerOk = BeginFrame(device, &frame) == FRAME_OK;
		commands = workerOk ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
		workerOk = workerOk && commands != VK_NULL_HANDLE && BeginContext(workerContext, device->frameNumber % FRAME_SLOTS, nullptr) != VK_NULL_HANDLE;
	}
	if (workerOk)
	{
		const float red[4] = {1, 0, 0, 1};
		SetTargets(state, &firstView, 1, nullptr);
		ClearColor(state, firstView, red);
		EndPass(state);
		SetShaders(worker, &vs, &ps);
		SetVertexLayout(worker, &vertexLayout);
		SetStateBits(worker, WRITE, NODEPTH);
		SetVertexStream(worker, 1, vertexBuffer, 0, 16);
		SetIndexBuffer(worker, indexBuffer, 0);
		SetSampler(worker, 0, GetSamplerIndex(samplers, 0, 0x00));
		SetConstants(worker, 0, offset, sizeof(offset));
		SetConstants(worker, 1, tint, sizeof(tint));
		SetTargets(worker, &secondView, 1, nullptr);
		SetViewport(worker, 0, 0, 32, 32, 0, 1);
		SetShaderResource(worker, 0, first);
		DrawIndexed(worker, pipelines, 6, 3, 2);
		const bool local = worker->localCount == 2 && first->mipLayouts[0] == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		Check(worker->draws == 1 && local && FinishCommandList(worker) && worker->finished && worker->draws == 0,
			"a worker records with layouts of its own, the images' untouched; finishing resets its bound state");
		ExecuteCommandList(state, worker);
		Check(!worker->finished && worker->localCount == 0 && first->mipLayouts[0] == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			&& second->mipLayouts[0] == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, "executed: each mip left where the worker's commands leave it");
		workerOk = EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK;
	}
	device->vk.DeviceWaitIdle(device->handle);
	if (workerOk)
	{
		second->layout = second->mipLayouts[0];
		workerOk = ReadImage(resources, second, 0, 0, pixels.data());
		for (size_t i = 0; workerOk && i < pixels.size(); i += 4)
			workerOk = pixels[i] == 255 && pixels[i + 1] == 0 && pixels[i + 2] == 0;
	}
	Check(workerOk, "the worker's draw of the render thread's clear, in the frame");
	DestroyContext(workerContext);
	delete workerContext;
	delete worker;

	// A vertex shader reading two placement rows and a colour from cb3. Its normal module must keep using
	// the original constants immediately after the instanced pipeline draws the same geometry twice.
	const uint32_t cb = Swizzled(8, XYZW) + (1u << 20); // 2D immediate constant-buffer operand
	const auto modelCode = Program(0x00010040u, {
		Opcode(89, 4), cb, 3, 8,
		Opcode(OP_DCL_INPUT, 3), Operand(REG_INPUT, 15), 0,
		Opcode(OP_DCL_OUTPUT_SIV, 4), Operand(REG_OUTPUT, 15), 0, 1,
		Opcode(OP_DCL_OUTPUT, 3), Operand(REG_OUTPUT, 3), 1,
		Opcode(50, 11), Operand(REG_OUTPUT, 15), 0, Swizzled(REG_INPUT, XYZW), 0, cb, 3, 0, cb, 3, 1,
		Opcode(OP_MOV, 6), Operand(REG_OUTPUT, 3), 1, cb, 3, 7,
		Opcode(OP_RET, 1)});
	const auto modelDxbc = BuildDxbc(modelCode, {{"POSITION", 0, 0, 15}});
	const auto colorDxbc = BuildDxbc(TestPixelProgram(), {});
	std::vector<uint8_t> arena(16u << 20);
	ShaderStore *modelStore = new ShaderStore;
	InitShaderStore(modelStore, device, arena.data(), arena.size());
	Shader *modelVS = CreateEngineShader(modelStore, modelDxbc.data(), modelDxbc.size(), SHADER_STAGE_VERTEX);
	Shader *modelPS = CreateEngineShader(modelStore, colorDxbc.data(), colorDxbc.size(), SHADER_STAGE_PIXEL);
	bool instanced = workerOk && modelVS && modelPS && modelVS->modelModule && modelVS->info.modelRowMask == 0x83;
	Check(instanced, "static model vertex variant and cb3 row mask");
	VertexLayout modelLayout = vertexLayout;
	modelLayout.attributeCount = 1;
	float modelData[3][MODEL_ROWS][4] = {};
	for (unsigned i = 0; i < 3; ++i)
	{
		modelData[i][0][0] = i == 2 ? 0.25f : 0.5f;
		modelData[i][0][1] = modelData[i][0][3] = 1;
		modelData[i][1][0] = i == 0 ? -0.5f : i == 1 ? 0.5f : 0;
		modelData[i][7][0] = i == 1 ? 0 : 1;
		modelData[i][7][1] = i == 0 ? 0 : 1;
	}
	if (instanced)
	{
		SetShaders(state, modelVS, modelPS);
		SetVertexLayout(state, &modelLayout);
		modelPS->info.modelRowMask = 0x10;
		Check(!CanInstanceModels(state, true) && CanInstanceModels(state, false), "per-model pixel lighting splits only lit runs");
		modelPS->info.modelRowMask = ~0u;
		Check(!CanInstanceModels(state, false), "relative pixel cb3 reads cannot be batched");
		modelPS->info.modelRowMask = 0;
		instanced = BeginFrame(device, &frame) == FRAME_OK;
		commands = instanced ? BeginContext(context, device->frameNumber % FRAME_SLOTS, nullptr) : VK_NULL_HANDLE;
		instanced = commands != VK_NULL_HANDLE;
	}
	if (instanced)
	{
		const float black[4] = {0, 0, 0, 1};
		SetTargets(state, &firstView, 1, nullptr);
		SetShaderResource(state, 0, nullptr);
		SetScissor(state, 0, 0, 32, 32);
		ClearColor(state, firstView, black);
		Constants records{};
		const auto before = state->draws;
		instanced = SetConstants(state, 3, modelData[2], MODEL_BYTES) && AllocateConstants(context, MODEL_BYTES * 2, &records);
		if (instanced)
		{
			memcpy(records.data, modelData, MODEL_BYTES * 2);
			Check(!DrawModelBatch(state, pipelines, 6, 3, 2, records, 1, true)
			      && !DrawModelBatch(state, pipelines, 6, 3, 2, records, MODEL_BATCH + 1, true), "invalid instance counts rejected");
			instanced = DrawModelBatch(state, pipelines, 6, 3, 2, records, 2, true);
			DrawIndexed(state, pipelines, 6, 3, 2);
			Check(state->draws == before + 2 && state->stats.modelBatches == 1 && state->stats.batchedModels == 2,
			      "one instanced draw and one ordinary draw");
		}
		EndPass(state);
		instanced = EndContext(context) && EndFrame(device, &commands, 1) == FRAME_OK && instanced;
	}
	device->vk.DeviceWaitIdle(device->handle);
	if (instanced)
	{
		first->layout = first->mipLayouts[0];
		instanced = ReadImage(resources, first, 0, 0, pixels.data());
		for (unsigned y = 0; instanced && y < 32; ++y)
			for (unsigned x = 0; instanced && x < 32; ++x)
			{
				const auto *p = pixels.data() + 4 * (32 * y + x);
				instanced = p[0] == (x < 20 ? 255 : 0) && p[1] == (x >= 12 ? 255 : 0) && p[2] == 0 && p[3] == 255;
			}
	}
	Check(instanced, "instance-indexed DXBC renders red and green halves, then the ordinary cb3 renders a yellow centre");
	// the pipelines of released shaders go with them, when the GPU has finished with them, and no others
	const uint32_t before = pipelines->count, idle = CollectReleasedPipelines(pipelines, modelStore, device->frameNumber);
	const uint64_t oldId = modelVS ? modelVS->id : 0;
	ReleaseEngineShader(modelStore, modelVS);
	const uint32_t early = CollectReleasedPipelines(pipelines, modelStore, device->frameNumber - 1);
	const uint32_t swept = CollectReleasedPipelines(pipelines, modelStore, device->frameNumber);
	Check(idle == 0 && early == 0 && swept == 2 && pipelines->count == before - 2 && before > 2 &&
		CollectReleasedPipelines(pipelines, modelStore, device->frameNumber) == 0,
		"a released shader's two pipelines (ordinary and instanced) destroyed once the frame is finished, the others kept");
	modelVS = CreateEngineShader(modelStore, modelDxbc.data(), modelDxbc.size(), SHADER_STAGE_VERTEX);
	Check(modelVS && modelVS->id != oldId, "a shader made in its place has an id of its own");
	ReleaseEngineShader(modelStore, modelVS);
	ReleaseEngineShader(modelStore, modelPS);
	DestroyShaderStore(modelStore);
	delete modelStore;

	// the engine's state objects: the same bits give the same object, and binding three puts the words together again
	StateStore *states = new StateStore;
	InitStateStore(states);
	const uint32_t bits0 = 0x18000000u | 0x00000412u | (2u << 14) | 0x80000000u, bits1 = 0x00000045u | (2u << 4) | (3u << 8);
	const StateObject *blend = BlendState(states, bits0), *raster = RasterState(states, bits0, bits1, 512, 2);
	const StateObject *depth = DepthStencilState(states, bits1, 0x0F);
	Check(blend == BlendState(states, bits0 ^ (1u << 14)) && raster == RasterState(states, bits0 ^ 0x412u, bits1, 512, 2)
		&& depth != DepthStencilState(states, bits1, 0xFF) && raster != RasterState(states, bits0, bits1, 256, 1),
		"state objects: one per description of their own part of the bits");
	PassState composed;
	InitPassState(&composed, nullptr);
	BindState(&composed, blend, 0);
	BindState(&composed, depth, 7);
	BindState(&composed, raster, 0);
	Check(composed.stateBits0 == bits0 && composed.stateBits1 == bits1 && composed.stencilRef == 7 && composed.stencilWriteMask == 0x0F
		&& composed.depthBiasConstant == 512 && composed.depthBiasSlope == 2, "bound together, the three give back the words, the stencil mask and the bias");
	delete states;
	Check(chained, "a target drawn, then read as a texture into another; the unbound register's zeros where the scissor let them through");

	ReleaseTargetView(targets, firstView, 0);
	ReleaseTargetView(targets, secondView, 0);
	ReleaseEngineTexture(textures, first, 0);
	ReleaseEngineTexture(textures, second, 0);
	ReleaseEngineTexture(textures, texture, 0);
	ReleaseEngineBuffer(buffers, vertexBuffer, 0);
	ReleaseEngineBuffer(buffers, indexBuffer, 0);
	device->vk.DestroyShaderModule(device->handle, vs.module, nullptr);
	device->vk.DestroyShaderModule(device->handle, ps.module, nullptr);
	delete state;
	DestroyContext(context);
	delete context;
	DestroyBufferStore(buffers);
	delete buffers;
	DestroyTargetStore(targets);
	delete targets;
	DestroyTextureStore(textures);
	delete textures;
	DestroyResources(resources);
	delete resources;
	DestroyAllocator(allocator);
	delete allocator;
	DestroyPipelineTable(pipelines);
	delete pipelines;
	DestroyPipelineCache(&cache);
	DestroyPipelineLayout(layout);
	delete layout;
	DestroySamplers(samplers);
	delete samplers;
}

// -- the engine's vertex and index buffers (vk_buffer.cpp)

static void RunBuffers(Device *device)
{
	std::printf("-- the engine's vertex and index buffers\n");
	Allocator *allocator = new Allocator;
	InitAllocator(allocator, device, 0);
	Resources *resources = new Resources;
	InitResources(resources, device, allocator, 0);
	BufferStore *store = new BufferStore;
	InitBufferStore(store, resources);
	std::mt19937 random(77);

	// a zone's vertex data: device-local, filled through staging, checked by copying it back
	const std::vector<unsigned char> vertices = RandomBytes(random, 4000);
	EngineBuffer *zone = CreateEngineBuffer(store, 4000, ENGINE_VERTEX_BUFFER, false, vertices.data());
	BufferDesc readDesc = {4000, 0, BUFFER_READBACK};
	Buffer readback = {};
	bool ok = zone != nullptr && zone->regions == 1 && CreateBuffer(resources, &readDesc, &readback)
		&& CopyBuffer(resources, &zone->buffer, 0, &readback, 0, 4000) && FlushUploads(resources)
		&& std::memcmp(readback.memory.mapped, vertices.data(), 4000) == 0;
	Check(ok, "a static vertex buffer holds the zone's bytes");
	DestroyBuffer(resources, &readback);
	Check(MapEngineBuffer(store, zone, true, 0) == nullptr, "a static buffer can't be mapped");
	Check(CreateEngineBuffer(store, 0, ENGINE_VERTEX_BUFFER, true, nullptr) == nullptr
		&& CreateEngineBuffer(store, 64, ENGINE_INDEX_BUFFER, false, nullptr) == nullptr, "an empty buffer, or a static one without data, refused");

	// a dynamic buffer: each discard a fresh copy, appends in the current one
	EngineBuffer *dynamic = CreateEngineBuffer(store, 256, ENGINE_INDEX_BUFFER, true, nullptr);
	unsigned char *first = static_cast<unsigned char *>(MapEngineBuffer(store, dynamic, true, 0));
	const VkDeviceSize firstOffset = dynamic != nullptr ? EngineBufferOffset(dynamic) : 0;
	unsigned char *append = static_cast<unsigned char *>(MapEngineBuffer(store, dynamic, false, 0));
	ok = first != nullptr && append == first && firstOffset == 256;
	if (ok)
	{
		std::memset(first, 0xAB, 256);
		unsigned char *second = static_cast<unsigned char *>(MapEngineBuffer(store, dynamic, true, 0));
		ok = second != nullptr && second != first && EngineBufferOffset(dynamic) == 512 && first[0] == 0xAB;
	}
	Check(ok, "WRITE_DISCARD moves to a fresh copy at a new offset, NO_OVERWRITE stays, the old copy is left alone");
	// frame 0 has taken copies 1 and 2; 0 and 3-7 are free: six more discards, then none
	uint32_t taken = 0;
	while (MapEngineBuffer(store, dynamic, true, 0) != nullptr && taken < 100)
		++taken;
	Check(taken == 6 && store->refusedDiscards == 1, "one frame takes each copy once, then is refused memory the GPU may be reading");
	Check(MapEngineBuffer(store, dynamic, true, 1) == nullptr && store->refusedDiscards == 2, "and so is the next frame, while frame 0 may still be on the GPU");
	Check(MapEngineBuffer(store, dynamic, true, 2) != nullptr, "two frames on, the copies are free again");
	EngineBuffer *wrapped = CreateEngineBuffer(store, 16, ENGINE_VERTEX_BUFFER, true, nullptr);
	ok = wrapped != nullptr && MapEngineBuffer(store, wrapped, true, 0xFFFFFFFFu) != nullptr;
	for (uint32_t i = 0; ok && i < 7; ++i)
		ok = MapEngineBuffer(store, wrapped, true, 0xFFFFFFFFu) != nullptr;
	ok = ok && MapEngineBuffer(store, wrapped, true, 0) == nullptr && MapEngineBuffer(store, wrapped, true, 1) != nullptr;
	Check(ok, "frame numbers compared across their wrap");

	ReleaseEngineBuffer(store, zone, 5);
	ReleaseEngineBuffer(store, dynamic, 5);
	ReleaseEngineBuffer(store, wrapped, 6);
	CollectReleasedBuffers(store, 5);
	const bool partly = LiveBufferCount(store) == 1;
	CollectReleasedBuffers(store, 6);
	Check(partly && LiveBufferCount(store) == 0, "released buffers freed once their frame has finished");
	DestroyBufferStore(store);
	delete store;
	DestroyResources(resources);
	delete resources;
	Check(allocator->stats.allocations == 0, "every buffer's memory given back");
	DestroyAllocator(allocator);
	delete allocator;
}

// The renderer as R_CreateDeviceInternal makes it (vk_renderer.cpp): everything from one description, the render
// thread's context and all of R_InitHardware's 4x33 worker contexts, torn down to nothing, made again (a device reset
// destroys and recreates it), and a machine that can't make the device refused without anything left behind.
static void RunRenderer(const Host *host, const VkDebugUtilsMessengerCreateInfoEXT *messenger)
{
	std::printf("renderer lifecycle\n");
	std::unique_ptr<Renderer> renderer(new Renderer);
	std::vector<unsigned char> arena(16u << 20);
	RendererDesc desc = {};
	desc.host = host;
	desc.swapchain.width = 1280;
	desc.swapchain.height = 720;
	desc.msaaSamples = 1;
	desc.shaderArena = arena.data();
	desc.shaderArenaSize = arena.size();
	desc.deferredContexts = RENDERER_DEFERRED_CONTEXTS + 10;  // more than there are slots for: clamped
	desc.deferredRingSize = 64u << 10;
	for (int round = 0; round < 2; ++round)
	{
		const bool created = CreateRenderer(renderer.get(), &desc);
		Check(created && renderer->created, "  renderer created");
		if (!created)
			return;
		// under validation, watched for its whole life (the messenger chained to the instance covers only its creation
		// and destruction)
		VkDebugUtilsMessengerEXT watching = VK_NULL_HANDLE;
		const VkInstance instance = renderer->device.instance;
		if (messenger != nullptr)
		{
			const PFN_vkCreateDebugUtilsMessengerEXT create = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
			Check(create != nullptr && create(instance, messenger, nullptr, &watching) == VK_SUCCESS, "  validation layers watching");
		}
		Check(renderer->device.swapchain.handle != VK_NULL_HANDLE && renderer->device.swapchain.imageCount > 0, "  with its swapchain");
		Check(renderer->layout.handle != VK_NULL_HANDLE, "  and its pipeline layout");
		bool contexts = renderer->immediate.kind == CONTEXT_IMMEDIATE && renderer->immediate.commands[0] != VK_NULL_HANDLE;
		for (uint32_t i = 0; i < renderer->deferredCount; ++i)
			contexts = contexts && renderer->deferred[i].kind == CONTEXT_DEFERRED && renderer->deferred[i].commands[0] != VK_NULL_HANDLE
				&& renderer->deferred[i].ringSize == desc.deferredRingSize;
		Check(contexts && renderer->deferredCount == RENDERER_DEFERRED_CONTEXTS, "  the render thread's context and 4x33 worker contexts");
		// frames as the engine makes them: begun by the first thing drawn, ended by the present
		{
			PassState *pass = RendererPass(renderer.get(), &renderer->immediate);
			TargetView *back = CreateBackBufferView(&renderer->targets, 1280, 720, renderer->device.swapchain.format);
			const float grey[4] = {0.5f, 0.5f, 0.5f, 1};
			if (pass != nullptr)
			{
				SetTargets(pass, &back, 1, nullptr);
				ClearColor(pass, back, grey);
			}
			const uint32_t before = renderer->device.frameNumber;
			const bool presented = pass != nullptr && RendererPresent(renderer.get(), false) == FRAME_OK
				&& renderer->device.frameNumber == before + 1 && RendererPass(renderer.get(), &renderer->deferred[0]) == nullptr;
			Check(presented, "  a frame begun by its first clear, ended by the present");
			// released in a frame, gone once that frame has finished (collected as a later frame begins)
			const EngineTextureDesc desc = {ENGINE_MAP_2D, 4, 4, 1, 1, 0, 28};
			Image *texture = CreateEngineTexture(&renderer->textures, &desc, nullptr);
			const uint32_t live = LiveTextureCount(&renderer->textures);
			RendererFrameContext(renderer.get());
			ReleaseEngineTexture(&renderer->textures, texture, renderer->device.frameNumber);
			bool ok = RendererPresent(renderer.get(), true) == FRAME_OK && renderer->swapchainStale;  // v-sync on: remade next frame
			for (int i = 0; ok && i < 2; ++i)
				ok = RendererPresent(renderer.get(), true) == FRAME_OK;
			Check(ok && LiveTextureCount(&renderer->textures) == live - 1 && renderer->device.swapchain.presentMode == VK_PRESENT_MODE_FIFO_KHR
				&& !renderer->swapchainStale && renderer->frameFailures == 0,
				"  a texture released in a frame goes once it has finished; v-sync remakes the swapchain FIFO");
			ReleaseTargetView(&renderer->targets, back, renderer->device.frameNumber);
		}
		// a worker records and submits through the immediate context, as a frame does
		const VkCommandBuffer worker = BeginContext(&renderer->deferred[RENDERER_DEFERRED_CONTEXTS - 1], 0, nullptr);
		Check(worker != VK_NULL_HANDLE && EndContext(&renderer->deferred[RENDERER_DEFERRED_CONTEXTS - 1]), "  the last worker context records");
		if (watching != VK_NULL_HANDLE)
		{
			// the renderer's work done before the messenger goes, so nothing it does unwatched remains
			renderer->device.vk.DeviceWaitIdle(renderer->device.handle);
			reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"))(instance, watching, nullptr);
		}
		DestroyRenderer(renderer.get());
		Check(!renderer->created && renderer->device.handle == VK_NULL_HANDLE && renderer->device.instance == VK_NULL_HANDLE
			&& renderer->deferredCount == 0, "  renderer destroyed");
		DestroyRenderer(renderer.get());  // twice is harmless (a failed creation already destroyed it)
	}
	// no surface for the window: refused, and nothing is left to destroy
	Host noSurface = *host;
	noSurface.createSurface = [](const Host *, VkInstance, VkSurfaceKHR *) { return VK_ERROR_INITIALIZATION_FAILED; };
	noSurface.message = [](const char *) {};
	desc.host = &noSurface;
	Check(!CreateRenderer(renderer.get(), &desc) && !renderer->created && renderer->device.instance == VK_NULL_HANDLE, "  a machine without a surface is refused");
}

int main(int argc, char **argv)
{
	const bool validate = argc > 1 && std::strcmp(argv[1], "--validate") == 0;
	std::vector<const char *> extensions = {VK_KHR_SURFACE_EXTENSION_NAME, VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME, VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME};
	std::vector<const char *> layers;
	VkDebugUtilsMessengerCreateInfoEXT messenger = {};
	messenger.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
	messenger.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
	messenger.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT;
	messenger.pfnUserCallback = OnDebugMessage;
	Host host = {};
	host.getInstanceProcAddr = vkGetInstanceProcAddr;
	if (validate)
	{
		extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
		layers.push_back("VK_LAYER_KHRONOS_validation");
		// chained to instance creation: messages from creating and destroying the instance are caught too
		host.instanceNext = &messenger;
	}
	host.instanceExtensions = extensions.data();
	host.instanceExtensionCount = static_cast<uint32_t>(extensions.size());
	host.layers = layers.data();
	host.layerCount = static_cast<uint32_t>(layers.size());
	host.createSurface = CreateHeadlessSurface;
	host.message = [](const char *text) { std::printf("renderer: %s\n", text); };

	Device device;
	const bool created = CreateDevice(&device, &host);
	Check(created, "device created");
	if (!created)
		return 1;
	std::printf("     %s, Vulkan %u.%u.%u\n", device.properties.deviceName, VK_API_VERSION_MAJOR(device.properties.apiVersion),
		VK_API_VERSION_MINOR(device.properties.apiVersion), VK_API_VERSION_PATCH(device.properties.apiVersion));
	// with validation on, a messenger for the instance's lifetime as well (the chained one only covers its creation)
	VkDebugUtilsMessengerEXT messengerHandle = VK_NULL_HANDLE;
	if (validate)
	{
		const PFN_vkCreateDebugUtilsMessengerEXT create = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(device.instance, "vkCreateDebugUtilsMessengerEXT"));
		Check(create != nullptr && create(device.instance, &messenger, nullptr, &messengerHandle) == VK_SUCCESS, "validation layers watching");
		// and awake: a deliberate mistake (a structure with the wrong type) has to be reported
		VkSemaphoreCreateInfo wrong = {};
		wrong.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
		VkSemaphore semaphore = VK_NULL_HANDLE;
		if (device.vk.CreateSemaphore(device.handle, &wrong, nullptr, &semaphore) == VK_SUCCESS)
			device.vk.DestroySemaphore(device.handle, semaphore, nullptr);
		Check(g_validationMessages > 0, "validation layers report a deliberate mistake");
		std::printf("     (the message above is that mistake)\n");
		g_validationMessages = 0;
	}

	RunSwapchain(&device, 640, 360, false, 7);
	// this device has no VK_EXT_full_screen_exclusive and the swapchain carries no request: the answer is no, not a
	// quiet success
	Check(!AcquireFullScreenExclusive(&device) && !device.exclusiveHeld, "  exclusive fullscreen refused where it can't be had");
	ReleaseFullScreenExclusive(&device);
	// replaced while the first still exists: a resize, and v-sync turned on
	RunSwapchain(&device, 1280, 720, true, 5);
	RunSwapchain(&device, 320, 200, false, 3);
	// destroyed and made again from nothing, as a device reset does
	DestroySwapchain(&device);
	Check(device.swapchain.handle == VK_NULL_HANDLE && device.swapchain.imageCount == 0, "swapchain destroyed");
	RunSwapchain(&device, 800, 600, false, 4);

	RunMemory(&device);
	RunResources(&device);
	RunSamplers(&device);
	RunContexts(&device);
	RunTextures(&device);
	RunTargets(&device);
	RunQueries(&device);
	RunPasses(&device);
	RunCopies(&device);
	RunDynamicTextures(&device);
	RunShaders(&device);
	RunBuffers(&device);
	RunPipelines(&device, std::getenv("GFXVK_TEST_SHADERS") != nullptr ? std::getenv("GFXVK_TEST_SHADERS") : ".");
	RunDraws(&device, std::getenv("GFXVK_TEST_SHADERS") != nullptr ? std::getenv("GFXVK_TEST_SHADERS") : ".");

	RunLatch(&device, std::getenv("GFXVK_TEST_SHADERS") != nullptr ? std::getenv("GFXVK_TEST_SHADERS") : ".");

	if (messengerHandle != VK_NULL_HANDLE)
	{
		const PFN_vkDestroyDebugUtilsMessengerEXT destroy = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(device.instance, "vkDestroyDebugUtilsMessengerEXT"));
		destroy(device.instance, messengerHandle, nullptr);
	}
	DestroyDevice(&device);
	Check(device.instance == VK_NULL_HANDLE && device.handle == VK_NULL_HANDLE, "device destroyed");
	RunLatency(&host);
	RunRenderer(&host, validate ? &messenger : nullptr);
	if (validate)
		Check(g_validationMessages == 0, "no validation warnings or errors");
	std::printf("%s\n", g_failures == 0 ? "PASS" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
