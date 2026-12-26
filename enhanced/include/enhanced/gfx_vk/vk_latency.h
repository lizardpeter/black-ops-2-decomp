// enhanced/include/enhanced/gfx_vk/vk_latency.h: the low latency modes in the device layer (P0166;
// docs/low-latency.md). Each does the same thing: it holds the game back at the start of a frame, before the frame reads
// its input, so that the frame doesn't then wait in a queue behind others.
// - LATENCY_REFLEX: NVIDIA Reflex, VK_NV_low_latency2. The driver decides the wait (LatencySleep) from the markers each
//   frame sets on its way.
// - LATENCY_ANTI_LAG: AMD Radeon Anti-Lag 2, VK_AMD_anti_lag. The driver waits inside LatencySleep, and is told of the
//   frame's present.
// - LATENCY_BUILT_IN: any GPU. Nothing happens here but the timeline semaphore that counts the frames the GPU has
//   finished; the waiting is the caller's (enhanced/frame_pacer.h, enhanced/gfx_vk/r_latency.cpp).
// Intel Xe Low Latency has no Vulkan interface (Intel offers it for Direct3D 12 alone): LATENCY_XELL is never had here.
//
// Frames are named by numbers the caller counts up, one per LatencySleep. The game's own frame is the one passed to
// LatencyMark from its thread; the frame the render thread is drawing, submitting and presenting is Latency::drawn.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_device.h"  // the Direct3D 12 renderer's
#endif
#ifdef T6_VULKAN
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan_core.h>

namespace gfx {

struct Device;

enum LatencyMode : uint32_t
{
	LATENCY_OFF,
	LATENCY_BUILT_IN,
	LATENCY_REFLEX,
	LATENCY_REFLEX_BOOST,  // and the GPU's clocks kept up when the CPU is the limit
	LATENCY_ANTI_LAG,
	LATENCY_XELL,  // Intel Xe Low Latency: Direct3D 12's only (dx_latency.cpp)
	LATENCY_MODES,
};

// VK_AMD_anti_lag, which the build's Vulkan headers may be too old for (Khronos' vulkan_core.h has these under the same
// names less the prefix).
enum : int32_t
{
	AMD_STRUCTURE_ANTI_LAG_FEATURES = 1000476000,           // VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ANTI_LAG_FEATURES_AMD
	AMD_STRUCTURE_ANTI_LAG_DATA = 1000476001,               // VK_STRUCTURE_TYPE_ANTI_LAG_DATA_AMD
	AMD_STRUCTURE_ANTI_LAG_PRESENTATION_INFO = 1000476002,  // VK_STRUCTURE_TYPE_ANTI_LAG_PRESENTATION_INFO_AMD
};
struct AmdAntiLagFeatures { VkStructureType sType; void *pNext; VkBool32 antiLag; };
enum AmdAntiLagMode : int32_t { AMD_ANTI_LAG_DRIVER_CONTROL = 0, AMD_ANTI_LAG_ON = 1, AMD_ANTI_LAG_OFF = 2 };
enum AmdAntiLagStage : int32_t { AMD_ANTI_LAG_STAGE_INPUT = 0, AMD_ANTI_LAG_STAGE_PRESENT = 1 };
struct AmdAntiLagPresentationInfo { VkStructureType sType; void *pNext; AmdAntiLagStage stage; uint64_t frameIndex; };
struct AmdAntiLagData { VkStructureType sType; const void *pNext; AmdAntiLagMode mode; uint32_t maxFPS; const AmdAntiLagPresentationInfo *pPresentationInfo; };
typedef void (VKAPI_PTR *AntiLagUpdateFunction)(VkDevice device, const AmdAntiLagData *data);

// How far a frame has come (VkLatencyMarkerNV's order).
enum LatencyMarker : uint32_t
{
	LATENCY_SIMULATION_START = 0,
	LATENCY_SIMULATION_END = 1,
	LATENCY_SUBMIT_START = 2,
	LATENCY_SUBMIT_END = 3,
	LATENCY_PRESENT_START = 4,
	LATENCY_PRESENT_END = 5,
	LATENCY_INPUT_SAMPLE = 6,
};

struct Latency
{
	bool reflex, antiLag;            // the device has the extension, and it is enabled
	PFN_vkSetLatencySleepModeNV SetLatencySleepModeNV;
	PFN_vkLatencySleepNV LatencySleepNV;
	PFN_vkSetLatencyMarkerNV SetLatencyMarkerNV;
	AntiLagUpdateFunction AntiLagUpdateAMD;
	VkSemaphore sleep;               // timeline: Reflex signals it when the frame may start
	uint64_t sleepValue;
	VkSemaphore finished;            // timeline: how many submissions the GPU has finished
	volatile uint64_t submitted;     // how many were made: the value the last one signals
	volatile uint32_t mode;          // LatencyMode, set between frames by the thread that sleeps
	uint32_t antiLagMode;            // what the driver was last told (LATENCY_OFF or LATENCY_ANTI_LAG)
	uint64_t drawn;                  // the render thread's frame, 0 when what it presents isn't one of the game's frames
	uint64_t presented;              // the last number given to a present (they must go up)
	// The caller's, for the built-in mode; null where nobody listens. All on the render thread.
	void (*onSubmit)(void);          // told right after each submission
	void (*onPresent)(bool returned);  // before and after each present call
	double (*now)(void);             // a clock in microseconds
	double waited;                   // how long, by it, the render thread waited since the last submission for a free
	                                 // frame slot and a swapchain image
	bool swapchain;                  // the device has a swapchain, and it isn't being replaced
	volatile int lock;               // `swapchain`, and the calls that name it from another thread than the render thread
};

// What CreateDevice asks the device for. The feature structures live here while it does.
struct LatencyFeatures
{
	VkPhysicalDevicePresentIdFeaturesKHR presentId;
	AmdAntiLagFeatures antiLag;
};
// The extensions this device has of the two (`has` answers for one name) are added to `extensions`, and their features,
// asked for, ahead of `next`. The new head of the chain.
void *LatencyRequest(Device *device, bool (*has)(const void *context, const char *name), const void *context,
                     LatencyFeatures *features, const char **extensions, uint32_t *extensionCount, void *next);
// Once the device exists: the extensions' functions and the semaphores. False without the semaphores.
bool CreateLatency(Device *device);
void DestroyLatency(Device *device);

bool LatencyHas(const Device *device, uint32_t mode);
// The mode from the next LatencySleep on (one the device has). The thread that calls LatencySleep.
void LatencySetMode(Device *device, uint32_t mode);
// Around the swapchain's replacement: from the first on no thread names it, and a new one, which starts in no mode, is told
// the current mode by the second.
void LatencySwapchainGone(Device *device);
void LatencySwapchainMade(Device *device);

// The start of frame `frame`, before it reads its input: returns when the driver thinks it should.
void LatencySleep(Device *device, uint64_t frame);
void LatencyMark(Device *device, uint64_t frame, LatencyMarker marker);

// Waits up to `timeout` nanoseconds until the GPU has finished submission `count` (1 the first). Any thread.
bool LatencyWaitFinished(const Device *device, uint64_t count, uint64_t timeout);

// EndFrame's: the structures chained to the frame's submission and present, and the calls around them.
struct LatencySubmission
{
	VkTimelineSemaphoreSubmitInfo timeline;
	VkLatencySubmissionPresentIdNV presentId;
	uint64_t signalValues[2];
	VkSemaphore signals[2];
};
// Adds the finished semaphore after the submit info's own (at most one) signal semaphore, and names the frame.
void LatencyPrepareSubmit(Device *device, LatencySubmission *chain, VkSubmitInfo *submit);
void LatencySubmitted(Device *device, bool accepted);
struct LatencyPresent
{
	VkPresentIdKHR info;
	uint64_t id;
};
void LatencyBeforePresent(Device *device, LatencyPresent *chain, VkPresentInfoKHR *present);
void LatencyAfterPresent(Device *device);

}  // namespace gfx
#endif  // T6_VULKAN
