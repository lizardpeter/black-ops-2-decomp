// enhanced/include/enhanced/gfx_vk/vk_device.h: the Vulkan renderer's device layer (docs/vulkan-renderer.md): the
// instance, the device, the swapchain on the game's window and the frame loop around it. The engine's own functions
// (R_CreateDeviceInternal, R_InitRenderTargets, RB_SwapBuffers, ...) are implemented on top of this in files named
// after theirs.
//
// Nothing here is linked against a Vulkan library: every function is found through the loader entry point the host
// supplies and called through the two tables below. Freestanding: no C++ library, no allocation.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_device.h"  // the Direct3D 12 renderer's
#endif
#ifdef T6_VULKAN
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan_core.h>
#include "enhanced/gfx_vk/vk_latency.h"

namespace gfx {

// The names the files shared with the Direct3D 12 renderer use (enhanced/gfx_dx12/ has its own).
#define API_NAME "Vulkan"
using DeviceSize = VkDeviceSize;
using PixelFormat = VkFormat;
using ViewHandle = VkImageView;
using AspectFlags = VkImageAspectFlags;
using Commands = VkCommandBuffer;
using QueryPoolHandle = VkQueryPool;
using MemoryHandle = VkDeviceMemory;
using DrawTopology = VkPrimitiveTopology;
constexpr DrawTopology TOPOLOGY_TRIANGLE_LIST = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, TOPOLOGY_TRIANGLE_STRIP = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
constexpr AspectFlags ASPECT_COLOR = VK_IMAGE_ASPECT_COLOR_BIT, ASPECT_DEPTH = VK_IMAGE_ASPECT_DEPTH_BIT;

// The instance-level functions the renderer uses (found with vkGetInstanceProcAddr).
#define GFXVK_INSTANCE_FUNCTIONS(X) \
	X(DestroyInstance) \
	X(EnumeratePhysicalDevices) \
	X(GetPhysicalDeviceProperties) \
	X(GetPhysicalDeviceFeatures2) \
	X(GetPhysicalDeviceQueueFamilyProperties) \
	X(GetPhysicalDeviceMemoryProperties) \
	X(GetPhysicalDeviceFormatProperties) \
	X(EnumerateDeviceExtensionProperties) \
	X(CreateDevice) \
	X(GetDeviceProcAddr) \
	X(DestroySurfaceKHR) \
	X(GetPhysicalDeviceSurfaceSupportKHR) \
	X(GetPhysicalDeviceSurfaceCapabilitiesKHR) \
	X(GetPhysicalDeviceSurfaceFormatsKHR) \
	X(GetPhysicalDeviceSurfacePresentModesKHR)

// The device-level functions (found with vkGetDeviceProcAddr, so calls go straight to the driver).
#define GFXVK_DEVICE_FUNCTIONS(X) \
	X(DestroyDevice) \
	X(GetDeviceQueue) \
	X(DeviceWaitIdle) \
	X(CreateSwapchainKHR) \
	X(DestroySwapchainKHR) \
	X(GetSwapchainImagesKHR) \
	X(AcquireNextImageKHR) \
	X(QueuePresentKHR) \
	X(QueueSubmit) \
	X(CreateImageView) \
	X(DestroyImageView) \
	X(CreateCommandPool) \
	X(DestroyCommandPool) \
	X(ResetCommandPool) \
	X(AllocateCommandBuffers) \
	X(BeginCommandBuffer) \
	X(EndCommandBuffer) \
	X(CreateSemaphore) \
	X(DestroySemaphore) \
	X(CreateFence) \
	X(DestroyFence) \
	X(WaitForFences) \
	X(ResetFences) \
	X(CmdPipelineBarrier2) \
	X(CmdBeginRendering) \
	X(CmdEndRendering) \
	X(CmdCopyImageToBuffer) \
	X(CreateBuffer) \
	X(DestroyBuffer) \
	X(GetBufferMemoryRequirements) \
	X(BindBufferMemory) \
	X(AllocateMemory) \
	X(FreeMemory) \
	X(MapMemory) \
	X(UnmapMemory) \
	X(CreateImage) \
	X(DestroyImage) \
	X(GetImageMemoryRequirements) \
	X(BindImageMemory) \
	X(CmdCopyBufferToImage) \
	X(CmdCopyImage) \
	X(CmdResolveImage) \
	X(CmdBlitImage) \
	X(CmdCopyBuffer) \
	X(CreateSampler) \
	X(DestroySampler) \
	X(CmdExecuteCommands) \
	X(CmdClearAttachments) \
	X(CreateShaderModule) \
	X(DestroyShaderModule) \
	X(CreateDescriptorSetLayout) \
	X(DestroyDescriptorSetLayout) \
	X(CreatePipelineLayout) \
	X(DestroyPipelineLayout) \
	X(CreateDescriptorPool) \
	X(DestroyDescriptorPool) \
	X(AllocateDescriptorSets) \
	X(UpdateDescriptorSets) \
	X(CreatePipelineCache) \
	X(DestroyPipelineCache) \
	X(GetPipelineCacheData) \
	X(CreateGraphicsPipelines) \
	X(CreateComputePipelines) \
	X(DestroyPipeline) \
	X(CmdBindPipeline) \
	X(CmdBindDescriptorSets) \
	X(CmdPushDescriptorSetKHR) \
	X(CmdBindVertexBuffers) \
	X(CmdBindVertexBuffers2) \
	X(CmdBindIndexBuffer) \
	X(CmdDraw) \
	X(CmdDrawIndexed) \
	X(CmdDispatch) \
	X(WaitSemaphores) \
	X(GetSemaphoreCounterValue) \
	X(CmdSetViewport) \
	X(CmdSetScissor) \
	X(CmdSetDepthBias) \
	X(CmdSetStencilReference) \
	X(CmdSetStencilWriteMask) \
	X(GetFenceStatus) \
	X(CreateQueryPool) \
	X(DestroyQueryPool) \
	X(ResetQueryPool) \
	X(CmdBeginQuery) \
	X(CmdEndQuery) \
	X(GetQueryPoolResults)

// vkGetPhysicalDeviceSurfacePresentModes2EXT and the two calls that take and give back the display: declared in the
// Windows-only header, written out here so this header stays the same everywhere.
typedef VkResult (VKAPI_PTR *SurfacePresentModes2Function)(VkPhysicalDevice physical, const VkPhysicalDeviceSurfaceInfo2KHR *surfaceInfo, uint32_t *count, VkPresentModeKHR *modes);
typedef VkResult (VKAPI_PTR *FullScreenExclusiveFunction)(VkDevice device, VkSwapchainKHR swapchain);

struct InstanceFunctions
{
#define X(name) PFN_vk##name name;
	GFXVK_INSTANCE_FUNCTIONS(X)
#undef X
	// null without their extensions
	PFN_vkGetPhysicalDeviceSurfaceCapabilities2KHR GetPhysicalDeviceSurfaceCapabilities2KHR;  // VK_KHR_get_surface_capabilities2
	SurfacePresentModes2Function GetPhysicalDeviceSurfacePresentModes2EXT;                     // VK_EXT_full_screen_exclusive
};

struct DeviceFunctions
{
#define X(name) PFN_vk##name name;
	GFXVK_DEVICE_FUNCTIONS(X)
#undef X
	// null without VK_EXT_full_screen_exclusive
	FullScreenExclusiveFunction AcquireFullScreenExclusiveModeEXT;
	FullScreenExclusiveFunction ReleaseFullScreenExclusiveModeEXT;
	PFN_vkSetHdrMetadataEXT SetHdrMetadataEXT;  // null without VK_EXT_hdr_metadata
};

// What the program around the renderer supplies: the game on Windows, a test on a machine without a display.
struct Host
{
	PFN_vkGetInstanceProcAddr getInstanceProcAddr;  // the loader's entry point
	const char *const *instanceExtensions;          // the window system's surface extensions, and any the host wants
	uint32_t instanceExtensionCount;
	const char *const *layers;                      // none in the game
	uint32_t layerCount;
	const void *instanceNext;                       // chained to VkInstanceCreateInfo (a test's debug messenger)
	// Makes the surface for the host's window; called once, after the instance exists.
	VkResult (*createSurface)(const Host *host, VkInstance instance, VkSurfaceKHR *surface);
	void *window;
	void (*message)(const char *text);              // told why something failed; may be null
	// The window's drawable size now (its client area), for a renderer to notice a swapchain that no longer fits it
	// when the window system doesn't say so (a swapchain made before the window got its size). May be null.
	bool (*windowSize)(const Host *host, uint32_t *width, uint32_t *height);
};

enum : uint32_t { MAX_SWAPCHAIN_IMAGES = 8, FRAME_SLOTS = 2, FRAME_MAX_COMMAND_BUFFERS = 8 };

struct Swapchain
{
	VkSwapchainKHR handle;
	VkFormat format;
	VkColorSpaceKHR colorSpace;
	bool hdr;  // the HDR10 signal (P0194): the image takes hdr.hlsl's present_ps and nothing else
	VkExtent2D extent;
	VkPresentModeKHR presentMode;
	VkImageUsageFlags usage;
	uint32_t imageCount;
	VkImage images[MAX_SWAPCHAIN_IMAGES];
	VkImageView views[MAX_SWAPCHAIN_IMAGES];
	VkSemaphore rendered[MAX_SWAPCHAIN_IMAGES];  // signalled when the image's frame is submitted; present waits on it
};

// One frame being recorded or on its way through the GPU. Two slots: the frame being built and the one queued.
struct FrameSlot
{
	VkCommandPool pool;
	VkCommandBuffer commands;  // the image's acquisition, then whatever the caller records into it
	VkCommandBuffer present;   // the image's change to presentation, after everything else the frame submits
	VkFence finished;       // signalled when the slot's last submission has run
	VkSemaphore acquired;   // signalled when the image acquired for the slot can be drawn to
	bool submitted;
};

struct Device
{
	Host host;
	InstanceFunctions vki;
	DeviceFunctions vk;
	VkInstance instance;
	VkPhysicalDevice physical;
	VkDevice handle;
	VkSurfaceKHR surface;
	uint32_t queueFamily;
	VkQueue queue;
	bool compute;              // the queue runs compute shaders too (the GPU late latch)
	VkPhysicalDeviceProperties properties;
	VkPhysicalDeviceMemoryProperties memory;
	bool fullScreenExclusive;  // VK_EXT_full_screen_exclusive is enabled (docs/vulkan-renderer.md, "Decided")
	bool samplerAnisotropy;    // enabled where the device has it (r_texFilterQuality's anisotropic filters)
	bool fillModeNonSolid;     // enabled where the device has it (state bit 31's wireframe)
	bool occlusionQueryPrecise;  // enabled where the device has it: occlusion queries count samples exactly
	Latency latency;           // the vendors' low latency modes and what the built-in one is told (P0166)
	Swapchain swapchain;
	FrameSlot frames[FRAME_SLOTS];
	uint32_t frameNumber;      // frames begun
	uint32_t imageIndex;       // the swapchain image of the frame being recorded
	bool recording;
	// The frame ended without presenting (EndFrame's `present` false, as the Direct3D build skips Present while a
	// high-resolution screenshot is taken): its image is still ours, and the next frame draws on into it.
	bool imageHeld;
	bool imageAcquired;        // the frame being recorded acquired its image (its slot's semaphore is to be waited on)
	bool exclusiveRequested;   // the swapchain was made with a fullscreen request chained
	bool exclusiveHeld;        // the display is ours (AcquireFullScreenExclusive)
	bool exclusiveRefused;     // the last swapchain asked for exclusive fullscreen, the driver refused, and it was made
	                           // for a borderless window instead (CreateSwapchain)
	// The queue's lock: Vulkan leaves submitting, presenting and waiting for the device to the application to
	// serialize, and the render thread's frames and the uploads of any thread share the one queue (SubmitToQueue,
	// PresentToQueue, WaitDeviceIdle)
	mutable volatile int queueLock;
};

struct SwapchainDesc
{
	uint32_t width, height;  // the window's client size; the surface's own size wins when it has one
	bool vsync;              // FIFO; otherwise immediate where the surface offers it
	// The window system's fullscreen request (VkSurfaceFullScreenExclusiveInfoEXT and what goes with it), or null.
	// Chained to the surface queries and to VkSwapchainCreateInfoKHR, as the extension requires of both.
	const void *next;
	// When `next` asks for exclusive fullscreen: the request to make the swapchain with if the driver refuses that one
	// (a borderless window's), or null to fail instead. CreateSwapchain then sets Device::exclusiveRefused.
	const void *refusedNext;
	float hdrPeak;           // above 0: the HDR10 signal if the surface has it, for a display with this peak in nits
};

enum FrameStatus : uint32_t
{
	FRAME_OK,
	FRAME_OUT_OF_DATE,      // the surface changed: make the swapchain again and begin again
	FRAME_FULLSCREEN_LOST,  // exclusive fullscreen was taken away (alt-tab): release, and acquire again on activation
	FRAME_FAILED,           // the device or surface is lost
};

// The instance, the host's surface, the best physical device that can present to it, and the logical device.
// False, with a message, when the machine can't run the renderer: Vulkan 1.3 with dynamic rendering and
// synchronization2, host query reset, null descriptors (VK_EXT_robustness2), BC texture compression (the zones' textures), VK_KHR_swapchain and VK_KHR_push_descriptor are
// required.
bool CreateDevice(Device *device, const Host *host);
// Waits for the GPU, then destroys everything CreateDevice and CreateSwapchain made. Safe on a half-made device.
void DestroyDevice(Device *device);

// Makes the swapchain, or replaces the one there is (after a resize, a v-sync change or FRAME_OUT_OF_DATE).
bool CreateSwapchain(Device *device, const SwapchainDesc *desc);
void DestroySwapchain(Device *device);

// Begins the next frame: waits until its slot's previous frame has left the GPU, takes the next swapchain image and
// starts the slot's command buffer with the image ready to be a colour attachment. After a frame that was not
// presented the image is the one that frame drew, kept as it is.
FrameStatus BeginFrame(Device *device, VkCommandBuffer *commands);
// Ends it (the frame on its way is Latency::drawn): the frame's command buffer, then `commands` (the renderer's own primaries, at most
// FRAME_MAX_COMMAND_BUFFERS) are submitted, the image is handed to presentation and the frame presented. With
// `present` false the commands are submitted and the image kept for the next frame.
FrameStatus EndFrame(Device *device, const VkCommandBuffer *commands = nullptr, uint32_t commandCount = 0, bool present = true);
// Waits until frame `frame` has finished on the GPU. False for the frame being recorded (it never would).
bool WaitFrame(Device *device, uint32_t frame);

// Exclusive fullscreen, application controlled (docs/vulkan-renderer.md, "Decided"): the swapchain is made with the
// request in SwapchainDesc::next, then the display is taken here where the Direct3D build calls SetFullscreenState,
// and given back before the window lets go of it. False when the device has no VK_EXT_full_screen_exclusive, the
// swapchain was made without a request, or the display could not be taken: the caller says so, and does not pass a
// borderless window off as exclusive.
bool AcquireFullScreenExclusive(Device *device);
void ReleaseFullScreenExclusive(Device *device);

// Whether frame `frame` (a device frameNumber) has finished on the GPU. False for the frame being recorded.
bool FrameFinished(const Device *device, uint32_t frame);

// vkQueueSubmit, vkQueuePresentKHR and vkDeviceWaitIdle with the queue's lock held: the only way the renderer reaches
// the queue, from any thread.
VkResult SubmitToQueue(const Device *device, uint32_t count, const VkSubmitInfo *submits, VkFence fence);
VkResult PresentToQueue(const Device *device, const VkPresentInfoKHR *present);
void WaitDeviceIdle(const Device *device);

// The index of a memory type among `typeBits` with all of `flags`, or UINT32_MAX.
uint32_t FindMemoryType(const Device *device, uint32_t typeBits, VkMemoryPropertyFlags flags);

// The swapchain image of the frame being recorded moves between layouts (and the stages and accesses that go with
// them) in one barrier.
void TransitionImage(const Device *device, VkCommandBuffer commands, VkImage image, VkImageLayout from, VkImageLayout to);

// Occlusion counters (vk_query.h): `count` of them, reset one at a time by the CPU before each is begun again.
bool CreateOcclusionPool(Device *device, uint32_t count, QueryPoolHandle *pool);
void DestroyOcclusionPool(Device *device, QueryPoolHandle pool);
void BeginOcclusion(Device *device, Commands commands, QueryPoolHandle pool, uint32_t slot);
void EndOcclusion(Device *device, Commands commands, QueryPoolHandle pool, uint32_t slot);
// The samples counted by the slot's last begin and end, once their frame has finished.
bool ReadOcclusion(const Device *device, QueryPoolHandle pool, uint32_t slot, uint64_t *samples);

// Whether there is a swapchain to draw into.
inline bool SwapchainReady(const Device *device) { return device->swapchain.handle != VK_NULL_HANDLE; }

}  // namespace gfx
#endif  // T6_VULKAN
