// tests/vulkan/device_runner.cpp: the Vulkan renderer's device layer (enhanced/gfx_vk/vk_device.cpp) on a real Vulkan
// device without a display: a headless surface, the swapchain, frames cleared to known colours and read back, the
// swapchain replaced with another size and present mode, and everything destroyed, with the validation layers
// watching when they are installed. Run by tests/vulkan/test_device.py.
//
//   device_runner [--validate]     prints one line per check; exit status 0 only if every check passed
#include "enhanced/gfx_vk/vk_device.h"

#include <cstdio>
#include <cstring>
#include <vector>

extern "C" VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char *name);

using namespace gfxvk;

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

	if (messengerHandle != VK_NULL_HANDLE)
	{
		const PFN_vkDestroyDebugUtilsMessengerEXT destroy = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(device.instance, "vkDestroyDebugUtilsMessengerEXT"));
		destroy(device.instance, messengerHandle, nullptr);
	}
	DestroyDevice(&device);
	Check(device.instance == VK_NULL_HANDLE && device.handle == VK_NULL_HANDLE, "device destroyed");
	if (validate)
		Check(g_validationMessages == 0, "no validation warnings or errors");
	std::printf("%s\n", g_failures == 0 ? "PASS" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
