// enhanced/gfx_vk/vk_device.cpp: the Vulkan renderer's device layer (enhanced/gfx_vk/vk_device.h,
// docs/vulkan-renderer.md).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_device.h"
#include "enhanced/gfx_vk/vk_memory.h"
#include "enhanced/gfx_vk/vk_lock.h"

#include <stdio.h>

namespace gfx {
namespace {

const uint32_t MAX_PHYSICAL_DEVICES = 16;
const uint32_t MAX_QUEUE_FAMILIES = 32;
const uint32_t MAX_EXTENSIONS = 512;
const uint32_t MAX_SURFACE_FORMATS = 128;
const uint32_t MAX_PRESENT_MODES = 16;
const uint32_t MAX_ENABLED_EXTENSIONS = 16;

// Device creation runs once, on one thread: the lists it reads are kept out of the stack.
VkExtensionProperties s_extensions[MAX_EXTENSIONS];
VkSurfaceFormatKHR s_surfaceFormats[MAX_SURFACE_FORMATS];

bool Same(const char *a, const char *b)
{
	while (*a != 0 && *a == *b)
	{
		++a;
		++b;
	}
	return *a == *b;
}

void Message(const Device *device, const char *text)
{
	if (device->host.message != nullptr)
		device->host.message(text);
}

bool LoadInstanceFunctions(Device *device)
{
	bool all = true;
#define X(name) \
	device->vki.name = reinterpret_cast<PFN_vk##name>(device->host.getInstanceProcAddr(device->instance, "vk" #name)); \
	all = all && device->vki.name != nullptr;
	GFXVK_INSTANCE_FUNCTIONS(X)
#undef X
	device->vki.GetPhysicalDeviceSurfaceCapabilities2KHR = reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceCapabilities2KHR>(
		device->host.getInstanceProcAddr(device->instance, "vkGetPhysicalDeviceSurfaceCapabilities2KHR"));
	device->vki.GetPhysicalDeviceSurfacePresentModes2EXT = reinterpret_cast<SurfacePresentModes2Function>(
		device->host.getInstanceProcAddr(device->instance, "vkGetPhysicalDeviceSurfacePresentModes2EXT"));
	return all;
}

bool LoadDeviceFunctions(Device *device)
{
	bool all = true;
#define X(name) \
	device->vk.name = reinterpret_cast<PFN_vk##name>(device->vki.GetDeviceProcAddr(device->handle, "vk" #name)); \
	all = all && device->vk.name != nullptr;
	GFXVK_DEVICE_FUNCTIONS(X)
#undef X
	if (device->fullScreenExclusive)
	{
		device->vk.AcquireFullScreenExclusiveModeEXT = reinterpret_cast<FullScreenExclusiveFunction>(
			device->vki.GetDeviceProcAddr(device->handle, "vkAcquireFullScreenExclusiveModeEXT"));
		device->vk.ReleaseFullScreenExclusiveModeEXT = reinterpret_cast<FullScreenExclusiveFunction>(
			device->vki.GetDeviceProcAddr(device->handle, "vkReleaseFullScreenExclusiveModeEXT"));
		device->fullScreenExclusive = device->vk.AcquireFullScreenExclusiveModeEXT != nullptr && device->vk.ReleaseFullScreenExclusiveModeEXT != nullptr &&
			device->vki.GetPhysicalDeviceSurfaceCapabilities2KHR != nullptr && device->vki.GetPhysicalDeviceSurfacePresentModes2EXT != nullptr;
	}
	device->vk.SetHdrMetadataEXT = reinterpret_cast<PFN_vkSetHdrMetadataEXT>(device->vki.GetDeviceProcAddr(device->handle, "vkSetHdrMetadataEXT"));  // null without it
	return all;
}

// The physical device's extensions, as many as the list holds, into s_extensions.
uint32_t ReadDeviceExtensions(const Device *device, VkPhysicalDevice physical)
{
	uint32_t count = MAX_EXTENSIONS;
	const VkResult result = device->vki.EnumerateDeviceExtensionProperties(physical, nullptr, &count, s_extensions);
	return result == VK_SUCCESS || result == VK_INCOMPLETE ? count : 0;
}

bool HasExtension(uint32_t count, const char *name)
{
	for (uint32_t i = 0; i < count; ++i)
	{
		if (Same(s_extensions[i].extensionName, name))
			return true;
	}
	return false;
}

// A queue family that can draw and can present to the surface, or UINT32_MAX.
uint32_t FindQueueFamily(const Device *device, VkPhysicalDevice physical)
{
	VkQueueFamilyProperties families[MAX_QUEUE_FAMILIES];
	uint32_t count = MAX_QUEUE_FAMILIES;
	device->vki.GetPhysicalDeviceQueueFamilyProperties(physical, &count, families);
	for (uint32_t i = 0; i < count; ++i)
	{
		VkBool32 presents = VK_FALSE;
		if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 &&
			device->vki.GetPhysicalDeviceSurfaceSupportKHR(physical, i, device->surface, &presents) == VK_SUCCESS && presents)
			return i;
	}
	return UINT32_MAX;
}

// How much a physical device is wanted, 0 when it can't run the renderer. A discrete GPU beats an integrated one,
// which beats anything else (a software rasteriser, a virtual GPU).
uint32_t RatePhysicalDevice(const Device *device, VkPhysicalDevice physical, uint32_t *queueFamily, bool *fullScreenExclusive)
{
	VkPhysicalDeviceProperties properties;
	device->vki.GetPhysicalDeviceProperties(physical, &properties);
	if (properties.apiVersion < VK_API_VERSION_1_3)
		return 0;
	const uint32_t extensionCount = ReadDeviceExtensions(device, physical);
	if (!HasExtension(extensionCount, VK_KHR_SWAPCHAIN_EXTENSION_NAME) || !HasExtension(extensionCount, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME)
		|| !HasExtension(extensionCount, VK_EXT_ROBUSTNESS_2_EXTENSION_NAME))
		return 0;
	VkPhysicalDeviceVulkan13Features features13 = {};
	features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
	VkPhysicalDeviceRobustness2FeaturesEXT robustness2 = {};
	robustness2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT;
	features13.pNext = &robustness2;
	VkPhysicalDeviceVulkan12Features features12 = {};
	features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
	features12.pNext = &features13;
	VkPhysicalDeviceFeatures2 features = {};
	features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	features.pNext = &features12;
	device->vki.GetPhysicalDeviceFeatures2(physical, &features);
	if (!features13.dynamicRendering || !features13.synchronization2 || !features13.shaderDemoteToHelperInvocation
		|| !features12.hostQueryReset || !robustness2.nullDescriptor || !features.features.textureCompressionBC)
		return 0;
	*queueFamily = FindQueueFamily(device, physical);
	if (*queueFamily == UINT32_MAX)
		return 0;
	*fullScreenExclusive = HasExtension(extensionCount, "VK_EXT_full_screen_exclusive");
	switch (properties.deviceType)
	{
	case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 4;
	case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 3;
	case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 2;
	default: return 1;
	}
}

bool HostHasInstanceExtension(const Host *host, const char *name)
{
	for (uint32_t i = 0; i < host->instanceExtensionCount; ++i)
	{
		if (Same(host->instanceExtensions[i], name))
			return true;
	}
	return false;
}

void DestroySwapchainImages(Device *device)
{
	Swapchain *const swapchain = &device->swapchain;
	for (uint32_t i = 0; i < swapchain->imageCount; ++i)
	{
		if (swapchain->views[i] != VK_NULL_HANDLE)
			device->vk.DestroyImageView(device->handle, swapchain->views[i], nullptr);
		if (swapchain->rendered[i] != VK_NULL_HANDLE)
			device->vk.DestroySemaphore(device->handle, swapchain->rendered[i], nullptr);
		swapchain->views[i] = VK_NULL_HANDLE;
		swapchain->rendered[i] = VK_NULL_HANDLE;
		swapchain->images[i] = VK_NULL_HANDLE;
	}
	swapchain->imageCount = 0;
	device->imageHeld = false;  // a kept image goes with its swapchain
}

bool CreateFrameSlots(Device *device)
{
	for (uint32_t i = 0; i < FRAME_SLOTS; ++i)
	{
		FrameSlot *const slot = &device->frames[i];
		VkCommandPoolCreateInfo poolInfo = {};
		poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
		poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
		poolInfo.queueFamilyIndex = device->queueFamily;
		if (device->vk.CreateCommandPool(device->handle, &poolInfo, nullptr, &slot->pool) != VK_SUCCESS)
			return false;
		VkCommandBufferAllocateInfo allocateInfo = {};
		allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
		allocateInfo.commandPool = slot->pool;
		allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		allocateInfo.commandBufferCount = 2;
		VkCommandBuffer buffers[2];
		const bool allocated = device->vk.AllocateCommandBuffers(device->handle, &allocateInfo, buffers) == VK_SUCCESS;
		slot->commands = allocated ? buffers[0] : VK_NULL_HANDLE;
		slot->present = allocated ? buffers[1] : VK_NULL_HANDLE;
		if (!allocated)
			return false;
		VkFenceCreateInfo fenceInfo = {};
		fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
		if (device->vk.CreateFence(device->handle, &fenceInfo, nullptr, &slot->finished) != VK_SUCCESS)
			return false;
		VkSemaphoreCreateInfo semaphoreInfo = {};
		semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
		if (device->vk.CreateSemaphore(device->handle, &semaphoreInfo, nullptr, &slot->acquired) != VK_SUCCESS)
			return false;
		slot->submitted = false;
	}
	return true;
}

// The stages and accesses that go with a layout the renderer puts a colour image in.
void LayoutAccess(VkImageLayout layout, VkPipelineStageFlags2 *stage, VkAccessFlags2 *access)
{
	switch (layout)
	{
	case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
		*access = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
		break;
	case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_COPY_BIT;
		*access = VK_ACCESS_2_TRANSFER_READ_BIT;
		break;
	case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_COPY_BIT;
		*access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
		break;
	case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
		*access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
		break;
	default:
		// undefined (nothing to wait for) and present (the semaphore orders it): the acquire semaphore is waited
		// on at the colour attachment stage, so a barrier there runs after the image is ours
		*stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
		*access = 0;
		break;
	}
}

}  // namespace

uint32_t FindMemoryType(const Device *device, uint32_t typeBits, VkMemoryPropertyFlags flags)
{
	for (uint32_t i = 0; i < device->memory.memoryTypeCount; ++i)
	{
		if ((typeBits & (1u << i)) != 0 && (device->memory.memoryTypes[i].propertyFlags & flags) == flags)
			return i;
	}
	return UINT32_MAX;
}

VkResult SubmitToQueue(const Device *device, uint32_t count, const VkSubmitInfo *submits, VkFence fence)
{
	Lock lock(&device->queueLock);
	return device->vk.QueueSubmit(device->queue, count, submits, fence);
}

VkResult PresentToQueue(const Device *device, const VkPresentInfoKHR *present)
{
	Lock lock(&device->queueLock);
	return device->vk.QueuePresentKHR(device->queue, present);
}

void WaitDeviceIdle(const Device *device)
{
	Lock lock(&device->queueLock);
	device->vk.DeviceWaitIdle(device->handle);
}

bool FrameFinished(const Device *device, uint32_t frame)
{
	const uint32_t age = device->frameNumber - frame;
	if (age == 0 || age > 0x80000000u)
		return false;  // the frame being recorded, or one not begun
	if (age > FRAME_SLOTS)
		return true;   // its slot has been waited for and used again since
	const FrameSlot *slot = &device->frames[frame % FRAME_SLOTS];
	// not submitted: BeginFrame has waited for it and reset the slot (or the frame never reached the GPU)
	return !slot->submitted || device->vk.GetFenceStatus(device->handle, slot->finished) == VK_SUCCESS;
}

bool WaitFrame(Device *device, uint32_t frame)
{
	const uint32_t age = device->frameNumber - frame;
	if (age == 0 || age > 0x80000000u)
		return false;
	if (age > FRAME_SLOTS)
		return true;
	const FrameSlot *slot = &device->frames[frame % FRAME_SLOTS];
	// the fence stays signalled: BeginFrame waits on it again and resets it
	return !slot->submitted || device->vk.WaitForFences(device->handle, 1, &slot->finished, VK_TRUE, UINT64_MAX) == VK_SUCCESS;
}

void TransitionImage(const Device *device, VkCommandBuffer commands, VkImage image, VkImageLayout from, VkImageLayout to)
{
	VkImageMemoryBarrier2 barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
	LayoutAccess(from, &barrier.srcStageMask, &barrier.srcAccessMask);
	LayoutAccess(to, &barrier.dstStageMask, &barrier.dstAccessMask);
	barrier.oldLayout = from;
	barrier.newLayout = to;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image;
	barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	barrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
	barrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;
	VkDependencyInfo dependency = {};
	dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	dependency.imageMemoryBarrierCount = 1;
	dependency.pImageMemoryBarriers = &barrier;
	device->vk.CmdPipelineBarrier2(commands, &dependency);
}

bool CreateDevice(Device *device, const Host *host)
{
	*device = {};
	device->host = *host;

	const PFN_vkCreateInstance createInstance = reinterpret_cast<PFN_vkCreateInstance>(host->getInstanceProcAddr(VK_NULL_HANDLE, "vkCreateInstance"));
	if (createInstance == nullptr)
	{
		Message(device, "Vulkan: the loader has no vkCreateInstance");
		return false;
	}
	VkApplicationInfo application = {};
	application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	application.pApplicationName = "Call of Duty: Black Ops II";
	application.pEngineName = "T6";
	application.apiVersion = VK_API_VERSION_1_3;
	VkInstanceCreateInfo instanceInfo = {};
	instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	instanceInfo.pNext = host->instanceNext;
	instanceInfo.pApplicationInfo = &application;
	instanceInfo.enabledLayerCount = host->layerCount;
	instanceInfo.ppEnabledLayerNames = host->layers;
	instanceInfo.enabledExtensionCount = host->instanceExtensionCount;
	instanceInfo.ppEnabledExtensionNames = host->instanceExtensions;
	if (createInstance(&instanceInfo, nullptr, &device->instance) != VK_SUCCESS)
	{
		Message(device, "Vulkan: the instance could not be created (Vulkan 1.3 and the window system's surface extensions are needed)");
		return false;
	}
	if (!LoadInstanceFunctions(device))
	{
		Message(device, "Vulkan: the instance lacks a function the renderer needs");
		DestroyDevice(device);
		return false;
	}
	if (host->createSurface(&device->host, device->instance, &device->surface) != VK_SUCCESS)
	{
		Message(device, "Vulkan: no surface could be made for the window");
		DestroyDevice(device);
		return false;
	}

	VkPhysicalDevice physicals[MAX_PHYSICAL_DEVICES];
	uint32_t physicalCount = MAX_PHYSICAL_DEVICES;
	const VkResult enumerated = device->vki.EnumeratePhysicalDevices(device->instance, &physicalCount, physicals);
	if (enumerated != VK_SUCCESS && enumerated != VK_INCOMPLETE)
		physicalCount = 0;
	uint32_t best = 0;
	for (uint32_t i = 0; i < physicalCount; ++i)
	{
		uint32_t queueFamily = UINT32_MAX;
		bool fullScreenExclusive = false;
		const uint32_t rating = RatePhysicalDevice(device, physicals[i], &queueFamily, &fullScreenExclusive);
		if (rating > best)
		{
			best = rating;
			device->physical = physicals[i];
			device->queueFamily = queueFamily;
			device->fullScreenExclusive = fullScreenExclusive;
		}
	}
	if (best == 0)
	{
		Message(device, "Vulkan: no graphics device here supports Vulkan 1.3 with dynamic rendering, synchronization2, "
						"host query reset, null descriptors (VK_EXT_robustness2), VK_KHR_swapchain and VK_KHR_push_descriptor and can "
						"present to the window");
		DestroyDevice(device);
		return false;
	}
	{
		VkQueueFamilyProperties families[MAX_QUEUE_FAMILIES];
		uint32_t count = MAX_QUEUE_FAMILIES;
		device->vki.GetPhysicalDeviceQueueFamilyProperties(device->physical, &count, families);
		device->compute = device->queueFamily < count && (families[device->queueFamily].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0;
	}
	device->vki.GetPhysicalDeviceProperties(device->physical, &device->properties);
	device->vki.GetPhysicalDeviceMemoryProperties(device->physical, &device->memory);
	{
		char text[400];
		sprintf(text, "Vulkan: %s (vendor %04X, device %04X, driver %08X, Vulkan %u.%u.%u), exclusive fullscreen extension %s",
		        device->properties.deviceName, device->properties.vendorID, device->properties.deviceID,
		        device->properties.driverVersion, VK_API_VERSION_MAJOR(device->properties.apiVersion),
		        VK_API_VERSION_MINOR(device->properties.apiVersion), VK_API_VERSION_PATCH(device->properties.apiVersion),
		        device->fullScreenExclusive ? "present" : "absent");
		Message(device, text);
	}
	// exclusive fullscreen needs the surface queries that take the fullscreen request
	device->fullScreenExclusive = device->fullScreenExclusive && HostHasInstanceExtension(host, VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);

	const char *extensions[MAX_ENABLED_EXTENSIONS];
	uint32_t extensionCount = 0;
	extensions[extensionCount++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
	extensions[extensionCount++] = VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME;
	extensions[extensionCount++] = VK_EXT_ROBUSTNESS_2_EXTENSION_NAME;
	if (device->fullScreenExclusive)
		extensions[extensionCount++] = "VK_EXT_full_screen_exclusive";
	const float priority = 1.0f;
	VkDeviceQueueCreateInfo queueInfo = {};
	queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queueInfo.queueFamilyIndex = device->queueFamily;
	queueInfo.queueCount = 1;
	queueInfo.pQueuePriorities = &priority;
	VkPhysicalDeviceVulkan13Features features13 = {};
	features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
	features13.dynamicRendering = VK_TRUE;
	features13.synchronization2 = VK_TRUE;
	// a pixel shader's discard keeps the invocation running for its neighbours' derivatives, as in D3D11 (dxbc_spirv.cpp)
	features13.shaderDemoteToHelperInvocation = VK_TRUE;
	VkPhysicalDeviceVulkan12Features features12 = {};
	features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
	features12.pNext = &features13;
	features12.hostQueryReset = VK_TRUE;  // a query's slot is reset by the CPU before it is begun again (vk_query.cpp)
	// an unbound texture register reads zeros, as an unbound shader resource view does in Direct3D 11
	VkPhysicalDeviceRobustness2FeaturesEXT robustness2 = {};
	robustness2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT;
	robustness2.nullDescriptor = VK_TRUE;
	features13.pNext = &robustness2;
	features12.timelineSemaphore = VK_TRUE;  // (every Vulkan 1.2 device has it) finished frames are counted with one
	// the low latency extensions this device has (vk_latency.h), and their features at the end of the chain
	LatencyFeatures latencyFeatures;
	const uint32_t offered = ReadDeviceExtensions(device, device->physical);
	robustness2.pNext = LatencyRequest(device, [](const void *context, const char *name) { return HasExtension(*static_cast<const uint32_t *>(context), name); },
	                                   &offered, &latencyFeatures, extensions, &extensionCount, nullptr);
	if (HasExtension(offered, VK_EXT_HDR_METADATA_EXTENSION_NAME))
		extensions[extensionCount++] = VK_EXT_HDR_METADATA_EXTENSION_NAME;
	VkPhysicalDeviceFeatures2 query = {};
	query.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	device->vki.GetPhysicalDeviceFeatures2(device->physical, &query);
	const VkPhysicalDeviceFeatures available = query.features;
	VkPhysicalDeviceFeatures2 enabled = {};
	enabled.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	enabled.pNext = &features12;
	enabled.features.textureCompressionBC = VK_TRUE;
	enabled.features.samplerAnisotropy = available.samplerAnisotropy;
	device->samplerAnisotropy = available.samplerAnisotropy == VK_TRUE;
	enabled.features.fillModeNonSolid = available.fillModeNonSolid;
	device->fillModeNonSolid = available.fillModeNonSolid == VK_TRUE;
	// D3D11's occlusion queries count samples exactly; the sun flare compares two counts
	enabled.features.occlusionQueryPrecise = available.occlusionQueryPrecise;
	device->occlusionQueryPrecise = available.occlusionQueryPrecise == VK_TRUE;
	VkDeviceCreateInfo deviceInfo = {};
	deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	deviceInfo.pNext = &enabled;
	deviceInfo.queueCreateInfoCount = 1;
	deviceInfo.pQueueCreateInfos = &queueInfo;
	deviceInfo.enabledExtensionCount = extensionCount;
	deviceInfo.ppEnabledExtensionNames = extensions;
	if (device->vki.CreateDevice(device->physical, &deviceInfo, nullptr, &device->handle) != VK_SUCCESS)
	{
		Message(device, "Vulkan: the device could not be created");
		DestroyDevice(device);
		return false;
	}
	if (!LoadDeviceFunctions(device))
	{
		Message(device, "Vulkan: the device lacks a function the renderer needs");
		DestroyDevice(device);
		return false;
	}
	device->vk.GetDeviceQueue(device->handle, device->queueFamily, 0, &device->queue);
	if (!CreateLatency(device))
	{
		Message(device, "Vulkan: the finished frames' semaphore could not be created");
		DestroyDevice(device);
		return false;
	}
	Message(device, device->latency.reflex && device->latency.antiLag ? "Vulkan: VK_NV_low_latency2 (NVIDIA Reflex) and VK_AMD_anti_lag (AMD Radeon Anti-Lag 2) present"
	                : device->latency.reflex ? "Vulkan: VK_NV_low_latency2 (NVIDIA Reflex) present"
	                : device->latency.antiLag ? "Vulkan: VK_AMD_anti_lag (AMD Radeon Anti-Lag 2) present"
	                : "Vulkan: no vendor low latency extension (VK_NV_low_latency2, VK_AMD_anti_lag)");
	if (!CreateFrameSlots(device))
	{
		Message(device, "Vulkan: the frame's command pools and fences could not be created");
		DestroyDevice(device);
		return false;
	}
	return true;
}

void DestroySwapchain(Device *device)
{
	if (device->handle == VK_NULL_HANDLE || device->vk.DeviceWaitIdle == nullptr)
		return;
	WaitDeviceIdle(device);
	LatencySwapchainGone(device);
	ReleaseFullScreenExclusive(device);
	DestroySwapchainImages(device);
	if (device->swapchain.handle != VK_NULL_HANDLE)
		device->vk.DestroySwapchainKHR(device->handle, device->swapchain.handle, nullptr);
	device->swapchain = {};
	device->exclusiveRequested = false;
}

bool AcquireFullScreenExclusive(Device *device)
{
	if (device->exclusiveHeld)
		return true;
	if (!device->fullScreenExclusive || !device->exclusiveRequested || device->swapchain.handle == VK_NULL_HANDLE)
		return false;
	device->exclusiveHeld = device->vk.AcquireFullScreenExclusiveModeEXT(device->handle, device->swapchain.handle) == VK_SUCCESS;
	return device->exclusiveHeld;
}

void ReleaseFullScreenExclusive(Device *device)
{
	if (!device->exclusiveHeld)
		return;
	device->exclusiveHeld = false;
	device->vk.ReleaseFullScreenExclusiveModeEXT(device->handle, device->swapchain.handle);
}

void DestroyDevice(Device *device)
{
	if (device->handle != VK_NULL_HANDLE && device->vk.DeviceWaitIdle != nullptr)
	{
		DestroySwapchain(device);
		DestroyLatency(device);
		for (uint32_t i = 0; i < FRAME_SLOTS; ++i)
		{
			FrameSlot *const slot = &device->frames[i];
			if (slot->acquired != VK_NULL_HANDLE)
				device->vk.DestroySemaphore(device->handle, slot->acquired, nullptr);
			if (slot->finished != VK_NULL_HANDLE)
				device->vk.DestroyFence(device->handle, slot->finished, nullptr);
			if (slot->pool != VK_NULL_HANDLE)
				device->vk.DestroyCommandPool(device->handle, slot->pool, nullptr);
		}
	}
	if (device->handle != VK_NULL_HANDLE && device->vk.DestroyDevice != nullptr)
		device->vk.DestroyDevice(device->handle, nullptr);
	if (device->instance != VK_NULL_HANDLE)
	{
		if (device->surface != VK_NULL_HANDLE && device->vki.DestroySurfaceKHR != nullptr)
			device->vki.DestroySurfaceKHR(device->instance, device->surface, nullptr);
		// a half-loaded table still has to let the instance go
		const PFN_vkDestroyInstance destroyInstance = device->vki.DestroyInstance != nullptr
			? device->vki.DestroyInstance
			: reinterpret_cast<PFN_vkDestroyInstance>(device->host.getInstanceProcAddr(device->instance, "vkDestroyInstance"));
		if (destroyInstance != nullptr)
			destroyInstance(device->instance, nullptr);
	}
	const Host host = device->host;
	*device = {};
	device->host = host;
}

bool CreateSwapchain(Device *device, const SwapchainDesc *desc)
{
	// nothing may still be drawing to the images that are about to go
	WaitDeviceIdle(device);

	// a fullscreen request only means something to a device with the extension; without it the swapchain is an
	// ordinary one and AcquireFullScreenExclusive says no
	const void *const request = device->fullScreenExclusive ? desc->next : nullptr;
	VkPhysicalDeviceSurfaceInfo2KHR surfaceInfo = {};
	surfaceInfo.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR;
	surfaceInfo.pNext = request;
	surfaceInfo.surface = device->surface;
	VkSurfaceCapabilitiesKHR capabilities;
	VkResult result;
	if (device->vki.GetPhysicalDeviceSurfaceCapabilities2KHR != nullptr)
	{
		// the query that sees the request: what the surface can do fullscreen can differ from what it can do windowed
		VkSurfaceCapabilities2KHR capabilities2 = {};
		capabilities2.sType = VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR;
		result = device->vki.GetPhysicalDeviceSurfaceCapabilities2KHR(device->physical, &surfaceInfo, &capabilities2);
		capabilities = capabilities2.surfaceCapabilities;
	}
	else
		result = device->vki.GetPhysicalDeviceSurfaceCapabilitiesKHR(device->physical, device->surface, &capabilities);
	if (result != VK_SUCCESS)
	{
		Message(device, "Vulkan: the surface's capabilities could not be read");
		return false;
	}

	// The game writes display-ready values to an 8-bit UNORM back buffer (DXGI_FORMAT_R8G8B8A8_UNORM in the
	// Direct3D build), so no sRGB format: the same bytes, in whichever channel order the surface has.
	uint32_t formatCount = MAX_SURFACE_FORMATS;
	result = device->vki.GetPhysicalDeviceSurfaceFormatsKHR(device->physical, device->surface, &formatCount, s_surfaceFormats);
	if ((result != VK_SUCCESS && result != VK_INCOMPLETE) || formatCount == 0)
	{
		Message(device, "Vulkan: the surface offers no formats");
		return false;
	}
	const VkSurfaceFormatKHR *chosen = nullptr;
	// P0194: ten bits of the HDR10 signal, which a driver lists while the display is in HDR
	for (uint32_t i = 0; i < formatCount && chosen == nullptr && desc->hdrPeak > 0.0f; ++i)
	{
		if ((s_surfaceFormats[i].format == VK_FORMAT_A2B10G10R10_UNORM_PACK32 || s_surfaceFormats[i].format == VK_FORMAT_A2R10G10B10_UNORM_PACK32) &&
		    s_surfaceFormats[i].colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT)
			chosen = &s_surfaceFormats[i];
	}
	const bool hdr = chosen != nullptr;
	for (uint32_t i = 0; i < formatCount && chosen == nullptr; ++i)
	{
		if (s_surfaceFormats[i].format == VK_FORMAT_R8G8B8A8_UNORM && s_surfaceFormats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			chosen = &s_surfaceFormats[i];
	}
	for (uint32_t i = 0; i < formatCount && chosen == nullptr; ++i)
	{
		if (s_surfaceFormats[i].format == VK_FORMAT_B8G8R8A8_UNORM && s_surfaceFormats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			chosen = &s_surfaceFormats[i];
	}
	if (chosen == nullptr)
	{
		Message(device, "Vulkan: the surface has no 8-bit RGBA or BGRA UNORM format");
		return false;
	}

	// v-sync is FIFO (always there). Without it the frame is shown the moment it is done, tearing as the Direct3D
	// build does; mailbox is the next best where a surface has no immediate mode.
	VkPresentModeKHR presentModes[MAX_PRESENT_MODES];
	uint32_t presentModeCount = MAX_PRESENT_MODES;
	result = request != nullptr
		? device->vki.GetPhysicalDeviceSurfacePresentModes2EXT(device->physical, &surfaceInfo, &presentModeCount, presentModes)
		: device->vki.GetPhysicalDeviceSurfacePresentModesKHR(device->physical, device->surface, &presentModeCount, presentModes);
	if (result != VK_SUCCESS && result != VK_INCOMPLETE)
		presentModeCount = 0;
	VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
	if (!desc->vsync)
	{
		bool immediate = false, mailbox = false;
		for (uint32_t i = 0; i < presentModeCount; ++i)
		{
			immediate = immediate || presentModes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR;
			mailbox = mailbox || presentModes[i] == VK_PRESENT_MODE_MAILBOX_KHR;
		}
		if (immediate)
			presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
		else if (mailbox)
			presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
	}

	VkExtent2D extent = capabilities.currentExtent;
	if (extent.width == UINT32_MAX)
	{
		// the surface takes the swapchain's size
		extent.width = desc->width < capabilities.minImageExtent.width ? capabilities.minImageExtent.width
			: desc->width > capabilities.maxImageExtent.width ? capabilities.maxImageExtent.width : desc->width;
		extent.height = desc->height < capabilities.minImageExtent.height ? capabilities.minImageExtent.height
			: desc->height > capabilities.maxImageExtent.height ? capabilities.maxImageExtent.height : desc->height;
	}
	if (extent.width == 0 || extent.height == 0)
	{
		Message(device, "Vulkan: the window has no area to present to (minimised)");
		return false;
	}

	// one more than the least the surface needs, so the game is never waiting on the compositor for an image
	uint32_t imageCount = capabilities.minImageCount + 1;
	if (capabilities.maxImageCount != 0 && imageCount > capabilities.maxImageCount)
		imageCount = capabilities.maxImageCount;
	if (imageCount > MAX_SWAPCHAIN_IMAGES)
		imageCount = MAX_SWAPCHAIN_IMAGES;

	VkSwapchainCreateInfoKHR info = {};
	info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	info.pNext = request;
	VkSwapchainLatencyCreateInfoNV latencyInfo = {};
	latencyInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_LATENCY_CREATE_INFO_NV;
	latencyInfo.pNext = request;
	latencyInfo.latencyModeEnable = VK_TRUE;  // may be put in a low latency mode, not that it is
	if (device->latency.reflex)
		info.pNext = &latencyInfo;
	info.surface = device->surface;
	info.minImageCount = imageCount;
	info.imageFormat = chosen->format;
	info.imageColorSpace = chosen->colorSpace;
	info.imageExtent = extent;
	info.imageArrayLayers = 1;
	// drawn to, and read back for screenshots where the surface allows
	info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
	info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	info.preTransform = capabilities.currentTransform;
	info.compositeAlpha = (capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0 ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
		: (capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) != 0 ? VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
		: (capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) != 0 ? VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR
		: VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
	info.presentMode = presentMode;
	info.clipped = VK_TRUE;
	info.oldSwapchain = device->swapchain.handle;
	VkSwapchainKHR handle = VK_NULL_HANDLE;
	LatencySwapchainGone(device);
	result = device->vk.CreateSwapchainKHR(device->handle, &info, nullptr, &handle);

	// the old one is retired whether or not the new one was made, and the display with it
	ReleaseFullScreenExclusive(device);
	DestroySwapchainImages(device);
	if (device->swapchain.handle != VK_NULL_HANDLE)
		device->vk.DestroySwapchainKHR(device->handle, device->swapchain.handle, nullptr);
	device->swapchain = {};
	if (result != VK_SUCCESS)
	{
		char text[400];
		sprintf(text, "Vulkan: the swapchain could not be created (VkResult %d): %ux%u (window %ux%u, surface %ux%u to %ux%u), "
		        "%u images, format %d, present mode %d, fullscreen request %s",
		        static_cast<int>(result), extent.width, extent.height, desc->width, desc->height,
		        capabilities.minImageExtent.width, capabilities.minImageExtent.height, capabilities.maxImageExtent.width,
		        capabilities.maxImageExtent.height, imageCount, static_cast<int>(info.imageFormat), static_cast<int>(presentMode),
		        request == nullptr ? "none" : desc->refusedNext != nullptr ? "exclusive" : "chained");
		Message(device, text);
		if (request != nullptr && desc->refusedNext != nullptr)
		{
			// The driver has the extension but won't make an exclusive swapchain for this window and monitor: exclusive
			// fullscreen is not to be had here, as on a driver without the extension (docs/vulkan-renderer.md,
			// "Decided"). The swapchain is made for a borderless window instead, and the caller told (exclusiveRefused).
			Message(device, "Vulkan: the driver refused an exclusive fullscreen swapchain; making one for a borderless window");
			SwapchainDesc windowed = *desc;
			windowed.next = desc->refusedNext;
			windowed.refusedNext = nullptr;
			if (!CreateSwapchain(device, &windowed))
				return false;
			device->exclusiveRefused = true;
			device->exclusiveRequested = false;  // nothing to acquire
			return true;
		}
		return false;
	}
	device->exclusiveRefused = false;

	Swapchain *const swapchain = &device->swapchain;
	swapchain->handle = handle;
	swapchain->format = info.imageFormat;
	swapchain->colorSpace = info.imageColorSpace;
	swapchain->hdr = hdr;
	if (hdr && device->vk.SetHdrMetadataEXT != nullptr)
	{
		// the picture is rolled off for this display already, so a television has nothing left to map
		VkHdrMetadataEXT metadata = {};
		metadata.sType = VK_STRUCTURE_TYPE_HDR_METADATA_EXT;
		metadata.displayPrimaryRed = {0.708f, 0.292f};  // Rec. 2020 and D65
		metadata.displayPrimaryGreen = {0.170f, 0.797f};
		metadata.displayPrimaryBlue = {0.131f, 0.046f};
		metadata.whitePoint = {0.3127f, 0.3290f};
		metadata.maxLuminance = metadata.maxContentLightLevel = desc->hdrPeak;
		metadata.minLuminance = 0.0001f;
		metadata.maxFrameAverageLightLevel = desc->hdrPeak * 0.5f;
		device->vk.SetHdrMetadataEXT(device->handle, 1, &handle, &metadata);
	}
	swapchain->extent = extent;
	swapchain->presentMode = presentMode;
	swapchain->usage = info.imageUsage;
	device->exclusiveRequested = request != nullptr;
	// the driver may make more images than asked for: more than the table holds can't be used
	uint32_t made = 0;
	if (device->vk.GetSwapchainImagesKHR(device->handle, handle, &made, nullptr) != VK_SUCCESS || made == 0 || made > MAX_SWAPCHAIN_IMAGES)
	{
		Message(device, "Vulkan: the swapchain has an unusable number of images");
		DestroySwapchain(device);
		return false;
	}
	if (device->vk.GetSwapchainImagesKHR(device->handle, handle, &made, swapchain->images) != VK_SUCCESS)
	{
		Message(device, "Vulkan: the swapchain's images could not be read");
		DestroySwapchain(device);
		return false;
	}
	swapchain->imageCount = made;
	for (uint32_t i = 0; i < made; ++i)
	{
		VkImageViewCreateInfo viewInfo = {};
		viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		viewInfo.image = swapchain->images[i];
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.format = swapchain->format;
		viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		viewInfo.subresourceRange.levelCount = 1;
		viewInfo.subresourceRange.layerCount = 1;
		VkSemaphoreCreateInfo semaphoreInfo = {};
		semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
		if (device->vk.CreateImageView(device->handle, &viewInfo, nullptr, &swapchain->views[i]) != VK_SUCCESS ||
			device->vk.CreateSemaphore(device->handle, &semaphoreInfo, nullptr, &swapchain->rendered[i]) != VK_SUCCESS)
		{
			Message(device, "Vulkan: the swapchain's image views could not be created");
			DestroySwapchain(device);
			return false;
		}
	}
	LatencySwapchainMade(device);
	return true;
}

FrameStatus BeginFrame(Device *device, VkCommandBuffer *commands)
{
	FrameSlot *const slot = &device->frames[device->frameNumber % FRAME_SLOTS];
	const double arrived = device->latency.now != nullptr ? device->latency.now() : 0;
	if (slot->submitted)
	{
		// the frame this slot last held has to be off the GPU before its commands are recorded over
		if (device->vk.WaitForFences(device->handle, 1, &slot->finished, VK_TRUE, UINT64_MAX) != VK_SUCCESS)
			return FRAME_FAILED;
		device->vk.ResetFences(device->handle, 1, &slot->finished);
		slot->submitted = false;
	}
	const bool held = device->imageHeld;
	if (!held)
	{
		const VkResult acquired = device->vk.AcquireNextImageKHR(device->handle, device->swapchain.handle, UINT64_MAX, slot->acquired, VK_NULL_HANDLE, &device->imageIndex);
		if (acquired == VK_ERROR_OUT_OF_DATE_KHR)
			return FRAME_OUT_OF_DATE;
		if (acquired == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT)
		{
			device->exclusiveHeld = false;
			return FRAME_FULLSCREEN_LOST;
		}
		// a suboptimal image is still ours and still presentable: the frame is drawn, and EndFrame reports it
		if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR)
			return FRAME_FAILED;
	}
	device->imageHeld = false;
	device->imageAcquired = !held;
	if (device->latency.now != nullptr)
		device->latency.waited += device->latency.now() - arrived;
	if (device->vk.ResetCommandPool(device->handle, slot->pool, 0) != VK_SUCCESS)
		return FRAME_FAILED;
	VkCommandBufferBeginInfo beginInfo = {};
	beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	if (device->vk.BeginCommandBuffer(slot->commands, &beginInfo) != VK_SUCCESS)
		return FRAME_FAILED;
	// what a newly acquired image held is not kept: the frame draws all of it. A kept one is drawn on.
	TransitionImage(device, slot->commands, device->swapchain.images[device->imageIndex],
		held ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
	device->recording = true;
	*commands = slot->commands;
	return FRAME_OK;
}

FrameStatus EndFrame(Device *device, const VkCommandBuffer *commands, uint32_t commandCount, bool present)
{
	if (!device->recording)
		return FRAME_FAILED;
	device->recording = false;
	FrameSlot *const slot = &device->frames[device->frameNumber % FRAME_SLOTS];
	const uint32_t image = device->imageIndex;
	if (device->vk.EndCommandBuffer(slot->commands) != VK_SUCCESS)
		return FRAME_FAILED;
	const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	VkCommandBuffer submitted[FRAME_MAX_COMMAND_BUFFERS + 2];
	uint32_t count = 0;
	submitted[count++] = slot->commands;
	for (uint32_t i = 0; i < commandCount && i < FRAME_MAX_COMMAND_BUFFERS; ++i)
		submitted[count++] = commands[i];
	VkSubmitInfo submit = {};
	submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit.waitSemaphoreCount = device->imageAcquired ? 1 : 0;
	submit.pWaitSemaphores = &slot->acquired;
	submit.pWaitDstStageMask = &waitStage;
	submit.pCommandBuffers = submitted;
	LatencySubmission submission;
	if (!present)
	{
		// the image stays a colour attachment, still ours, for the next frame
		submit.commandBufferCount = count;
		LatencyPrepareSubmit(device, &submission, &submit);
		const bool accepted = SubmitToQueue(device, 1, &submit, slot->finished) == VK_SUCCESS;
		LatencySubmitted(device, accepted);
		device->latency.drawn = 0;  // it is the frame that is presented that has a number
		if (!accepted)
			return FRAME_FAILED;
		slot->submitted = true;
		++device->frameNumber;
		device->imageHeld = true;
		return FRAME_OK;
	}
	// the image goes to presentation after everything the frame recorded
	VkCommandBufferBeginInfo beginInfo = {};
	beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	if (device->vk.BeginCommandBuffer(slot->present, &beginInfo) != VK_SUCCESS)
		return FRAME_FAILED;
	TransitionImage(device, slot->present, device->swapchain.images[image], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
	if (device->vk.EndCommandBuffer(slot->present) != VK_SUCCESS)
		return FRAME_FAILED;
	submitted[count++] = slot->present;
	submit.commandBufferCount = count;
	submit.signalSemaphoreCount = 1;
	submit.pSignalSemaphores = &device->swapchain.rendered[image];
	LatencyPrepareSubmit(device, &submission, &submit);
	const bool accepted = SubmitToQueue(device, 1, &submit, slot->finished) == VK_SUCCESS;
	LatencySubmitted(device, accepted);
	if (!accepted)
		return FRAME_FAILED;
	slot->submitted = true;
	++device->frameNumber;
	VkPresentInfoKHR presentInfo = {};
	presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	presentInfo.waitSemaphoreCount = 1;
	presentInfo.pWaitSemaphores = &device->swapchain.rendered[image];
	presentInfo.swapchainCount = 1;
	presentInfo.pSwapchains = &device->swapchain.handle;
	presentInfo.pImageIndices = &image;
	LatencyPresent presentId;
	LatencyBeforePresent(device, &presentId, &presentInfo);
	const VkResult presented = PresentToQueue(device, &presentInfo);
	LatencyAfterPresent(device);
	if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR)
		return FRAME_OUT_OF_DATE;
	if (presented == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT)
	{
		device->exclusiveHeld = false;
		return FRAME_FULLSCREEN_LOST;
	}
	return presented == VK_SUCCESS ? FRAME_OK : FRAME_FAILED;
}

bool CreateOcclusionPool(Device *device, uint32_t count, VkQueryPool *pool)
{
	VkQueryPoolCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
	info.queryType = VK_QUERY_TYPE_OCCLUSION;
	info.queryCount = count;
	if (device->vk.CreateQueryPool(device->handle, &info, nullptr, pool) == VK_SUCCESS)
		return true;
	*pool = VK_NULL_HANDLE;
	return false;
}

void DestroyOcclusionPool(Device *device, VkQueryPool pool)
{
	if (pool != VK_NULL_HANDLE)
		device->vk.DestroyQueryPool(device->handle, pool, nullptr);
}

void BeginOcclusion(Device *device, VkCommandBuffer commands, VkQueryPool pool, uint32_t slot)
{
	// a slot starts unavailable and is reset before every use
	device->vk.ResetQueryPool(device->handle, pool, slot, 1);
	device->vk.CmdBeginQuery(commands, pool, slot, device->occlusionQueryPrecise ? VK_QUERY_CONTROL_PRECISE_BIT : 0);
}

void EndOcclusion(Device *device, VkCommandBuffer commands, VkQueryPool pool, uint32_t slot)
{
	device->vk.CmdEndQuery(commands, pool, slot);
}

bool ReadOcclusion(const Device *device, VkQueryPool pool, uint32_t slot, uint64_t *samples)
{
	return device->vk.GetQueryPoolResults(device->handle, pool, slot, 1, sizeof(*samples), samples, sizeof(*samples),
	                                      VK_QUERY_RESULT_64_BIT) == VK_SUCCESS;
}

bool MakeMemoryBlock(Device *device, uint32_t type, VkDeviceSize size, VkDeviceMemory *memory, void **mapped)
{
	VkMemoryAllocateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	info.allocationSize = size;
	info.memoryTypeIndex = type;
	if (device->vk.AllocateMemory(device->handle, &info, nullptr, memory) != VK_SUCCESS)
		return false;
	if ((device->memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0 &&
		device->vk.MapMemory(device->handle, *memory, 0, VK_WHOLE_SIZE, 0, mapped) != VK_SUCCESS)
	{
		device->vk.FreeMemory(device->handle, *memory, nullptr);
		return false;
	}
	return true;
}

void FreeMemoryBlock(Device *device, VkDeviceMemory memory)
{
	device->vk.FreeMemory(device->handle, memory, nullptr);  // freeing mapped memory unmaps it
}

VkDeviceSize SharedBlockSize(const Device *device)
{
	// 64 MiB, but at most an eighth of the smallest heap, so a small heap still holds several
	VkDeviceSize size = 64ull << 20;
	for (uint32_t i = 0; i < device->memory.memoryHeapCount; ++i)
		if (device->memory.memoryHeaps[i].size / 8 < size)
			size = device->memory.memoryHeaps[i].size / 8;
	return size < (1ull << 20) ? 1ull << 20 : size;
}

bool Allocate(Allocator *allocator, const VkMemoryRequirements *requirements, VkMemoryPropertyFlags flags, Allocation *allocation)
{
	const uint32_t type = FindMemoryType(allocator->device, requirements->memoryTypeBits, flags);
	if (type != UINT32_MAX)
		return Allocate(allocator, type, requirements->size, requirements->alignment, allocation);
	*allocation = {};
	allocation->range = MEMORY_NO_RANGE;
	return false;
}

}  // namespace gfx
#endif  // T6_VULKAN
