// enhanced/gfx_vk/vk_latency.cpp: NVIDIA Reflex, AMD Radeon Anti-Lag 2 and the finished frames' count (vk_latency.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_device.h"
#include "enhanced/gfx_vk/vk_lock.h"

namespace gfxvk {
namespace {

// Longest wait for a driver to say a frame may start: past it the frame starts anyway (a driver that never answers must
// not stop the game).
const uint64_t SLEEP_TIMEOUT = 100000000;  // 100 ms

bool IsReflex(uint32_t mode)
{
	return mode == LATENCY_REFLEX || mode == LATENCY_REFLEX_BOOST;
}

bool CreateTimeline(Device *device, VkSemaphore *semaphore)
{
	VkSemaphoreTypeCreateInfo type = {};
	type.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
	type.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
	VkSemaphoreCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	info.pNext = &type;
	return device->vk.CreateSemaphore(device->handle, &info, nullptr, semaphore) == VK_SUCCESS;
}

bool WaitTimeline(const Device *device, VkSemaphore semaphore, uint64_t value, uint64_t timeout)
{
	VkSemaphoreWaitInfo wait = {};
	wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
	wait.semaphoreCount = 1;
	wait.pSemaphores = &semaphore;
	wait.pValues = &value;
	return device->vk.WaitSemaphores(device->handle, &wait, timeout) == VK_SUCCESS;
}

// The swapchain's sleep mode (the lock held).
void ApplyReflexMode(Device *device)
{
	const Latency &latency = device->latency;
	if (!latency.reflex || !latency.swapchain)
		return;
	VkLatencySleepModeInfoNV info = {};
	info.sType = VK_STRUCTURE_TYPE_LATENCY_SLEEP_MODE_INFO_NV;
	info.lowLatencyMode = IsReflex(latency.mode);
	info.lowLatencyBoost = latency.mode == LATENCY_REFLEX_BOOST;
	latency.SetLatencySleepModeNV(device->handle, device->swapchain.handle, &info);
}

void AntiLagUpdate(const Device *device, AmdAntiLagMode mode, AmdAntiLagStage stage, uint64_t frame)
{
	AmdAntiLagPresentationInfo presentation = {};
	presentation.sType = static_cast<VkStructureType>(AMD_STRUCTURE_ANTI_LAG_PRESENTATION_INFO);
	presentation.stage = stage;
	presentation.frameIndex = frame;
	AmdAntiLagData data = {};
	data.sType = static_cast<VkStructureType>(AMD_STRUCTURE_ANTI_LAG_DATA);
	data.mode = mode;
	data.pPresentationInfo = mode == AMD_ANTI_LAG_ON ? &presentation : nullptr;
	device->latency.AntiLagUpdateAMD(device->handle, &data);
}

}  // namespace

void *LatencyRequest(Device *device, bool (*has)(const void *context, const char *name), const void *context,
                     LatencyFeatures *features, const char **extensions, uint32_t *extensionCount, void *next)
{
	Latency &latency = device->latency;
	*features = {};
	features->presentId.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
	features->antiLag.sType = static_cast<VkStructureType>(AMD_STRUCTURE_ANTI_LAG_FEATURES);
	latency.reflex = has(context, VK_NV_LOW_LATENCY_2_EXTENSION_NAME) && has(context, VK_KHR_PRESENT_ID_EXTENSION_NAME);
	latency.antiLag = has(context, "VK_AMD_anti_lag");
	VkPhysicalDeviceFeatures2 query = {};
	query.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	if (latency.reflex)
	{
		features->presentId.pNext = query.pNext;
		query.pNext = &features->presentId;
	}
	if (latency.antiLag)
	{
		features->antiLag.pNext = query.pNext;
		query.pNext = &features->antiLag;
	}
	if (query.pNext == nullptr)
		return next;
	device->vki.GetPhysicalDeviceFeatures2(device->physical, &query);
	latency.reflex = latency.reflex && features->presentId.presentId;
	latency.antiLag = latency.antiLag && features->antiLag.antiLag;
	if (latency.reflex)
	{
		extensions[(*extensionCount)++] = VK_NV_LOW_LATENCY_2_EXTENSION_NAME;
		extensions[(*extensionCount)++] = VK_KHR_PRESENT_ID_EXTENSION_NAME;
		features->presentId.pNext = next;
		next = &features->presentId;
	}
	if (latency.antiLag)
	{
		extensions[(*extensionCount)++] = "VK_AMD_anti_lag";
		features->antiLag.pNext = next;
		next = &features->antiLag;
	}
	return next;
}

bool CreateLatency(Device *device)
{
	Latency &latency = device->latency;
	if (latency.reflex)
	{
		latency.SetLatencySleepModeNV = reinterpret_cast<PFN_vkSetLatencySleepModeNV>(device->vki.GetDeviceProcAddr(device->handle, "vkSetLatencySleepModeNV"));
		latency.LatencySleepNV = reinterpret_cast<PFN_vkLatencySleepNV>(device->vki.GetDeviceProcAddr(device->handle, "vkLatencySleepNV"));
		latency.SetLatencyMarkerNV = reinterpret_cast<PFN_vkSetLatencyMarkerNV>(device->vki.GetDeviceProcAddr(device->handle, "vkSetLatencyMarkerNV"));
		latency.reflex = latency.SetLatencySleepModeNV != nullptr && latency.LatencySleepNV != nullptr && latency.SetLatencyMarkerNV != nullptr;
	}
	if (latency.antiLag)
	{
		latency.AntiLagUpdateAMD = reinterpret_cast<AntiLagUpdateFunction>(device->vki.GetDeviceProcAddr(device->handle, "vkAntiLagUpdateAMD"));
		latency.antiLag = latency.AntiLagUpdateAMD != nullptr;
	}
	return CreateTimeline(device, &latency.sleep) && CreateTimeline(device, &latency.finished);
}

void DestroyLatency(Device *device)
{
	Latency &latency = device->latency;
	if (latency.sleep != VK_NULL_HANDLE)
		device->vk.DestroySemaphore(device->handle, latency.sleep, nullptr);
	if (latency.finished != VK_NULL_HANDLE)
		device->vk.DestroySemaphore(device->handle, latency.finished, nullptr);
	latency = {};
}

bool LatencyHas(const Device *device, uint32_t mode)
{
	switch (mode)
	{
	case LATENCY_OFF:
	case LATENCY_BUILT_IN: return true;
	case LATENCY_REFLEX:
	case LATENCY_REFLEX_BOOST: return device->latency.reflex;
	case LATENCY_ANTI_LAG: return device->latency.antiLag;
	default: return false;
	}
}

void LatencySetMode(Device *device, uint32_t mode)
{
	Latency &latency = device->latency;
	if (latency.mode == mode || !LatencyHas(device, mode))
		return;
	const uint32_t before = latency.mode;
	{
		Lock lock(&latency.lock);
		latency.mode = mode;
		if (IsReflex(before) || IsReflex(mode))
			ApplyReflexMode(device);
	}
	if (before == LATENCY_ANTI_LAG)
		AntiLagUpdate(device, AMD_ANTI_LAG_OFF, AMD_ANTI_LAG_STAGE_INPUT, 0);
}

void LatencySwapchainGone(Device *device)
{
	Lock lock(&device->latency.lock);
	device->latency.swapchain = false;
}

void LatencySwapchainMade(Device *device)
{
	Lock lock(&device->latency.lock);
	device->latency.swapchain = true;
	if (IsReflex(device->latency.mode))
		ApplyReflexMode(device);
}

void LatencySleep(Device *device, uint64_t frame)
{
	Latency &latency = device->latency;
	if (IsReflex(latency.mode))
	{
		VkLatencySleepInfoNV info = {};
		info.sType = VK_STRUCTURE_TYPE_LATENCY_SLEEP_INFO_NV;
		info.signalSemaphore = latency.sleep;
		info.value = latency.sleepValue + 1;
		VkResult result;
		{
			// the call returns at once: it is the semaphore that is waited for, without the lock
			Lock lock(&latency.lock);
			if (!latency.swapchain)
				return;
			result = latency.LatencySleepNV(device->handle, device->swapchain.handle, &info);
		}
		if (result != VK_SUCCESS)
			return;
		++latency.sleepValue;
		WaitTimeline(device, latency.sleep, latency.sleepValue, SLEEP_TIMEOUT);
	}
	else if (latency.mode == LATENCY_ANTI_LAG)
		AntiLagUpdate(device, AMD_ANTI_LAG_ON, AMD_ANTI_LAG_STAGE_INPUT, frame);
}

void LatencyMark(Device *device, uint64_t frame, LatencyMarker marker)
{
	Latency &latency = device->latency;
	if (!IsReflex(latency.mode) || frame == 0)
		return;
	Lock lock(&latency.lock);
	if (!latency.swapchain)
		return;
	VkSetLatencyMarkerInfoNV info = {};
	info.sType = VK_STRUCTURE_TYPE_SET_LATENCY_MARKER_INFO_NV;
	info.presentID = frame;
	info.marker = static_cast<VkLatencyMarkerNV>(marker);
	latency.SetLatencyMarkerNV(device->handle, device->swapchain.handle, &info);
}

bool LatencyWaitFinished(const Device *device, uint64_t count, uint64_t timeout)
{
	return WaitTimeline(device, device->latency.finished, count, timeout);
}

void LatencyPrepareSubmit(Device *device, LatencySubmission *chain, VkSubmitInfo *submit)
{
	Latency &latency = device->latency;
	if (latency.drawn <= latency.presented)
		latency.drawn = 0;  // presented already (a frame drawn again): this one goes without a number
	*chain = {};
	uint32_t count = 0;
	if (submit->signalSemaphoreCount != 0)
		chain->signals[count++] = submit->pSignalSemaphores[0];  // (a binary semaphore: its value isn't read)
	chain->signals[count] = latency.finished;
	chain->signalValues[count++] = latency.submitted + 1;
	chain->timeline.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO;
	chain->timeline.pNext = submit->pNext;
	chain->timeline.signalSemaphoreValueCount = count;
	chain->timeline.pSignalSemaphoreValues = chain->signalValues;
	submit->signalSemaphoreCount = count;
	submit->pSignalSemaphores = chain->signals;
	submit->pNext = &chain->timeline;
	if (latency.reflex && latency.drawn != 0)
	{
		chain->presentId.sType = VK_STRUCTURE_TYPE_LATENCY_SUBMISSION_PRESENT_ID_NV;
		chain->presentId.pNext = submit->pNext;
		chain->presentId.presentID = latency.drawn;
		submit->pNext = &chain->presentId;
	}
	LatencyMark(device, latency.drawn, LATENCY_SUBMIT_START);
}

void LatencySubmitted(Device *device, bool accepted)
{
	Latency &latency = device->latency;
	LatencyMark(device, latency.drawn, LATENCY_SUBMIT_END);
	if (!accepted)
		return;
	__atomic_store_n(&latency.submitted, latency.submitted + 1, __ATOMIC_RELEASE);
	if (latency.onSubmit != nullptr)
		latency.onSubmit();
	latency.waited = 0;
}

void LatencyBeforePresent(Device *device, LatencyPresent *chain, VkPresentInfoKHR *present)
{
	Latency &latency = device->latency;
	if (latency.drawn != 0)
		latency.presented = latency.drawn;
	if (latency.reflex && latency.drawn != 0)
	{
		*chain = {};
		chain->id = latency.drawn;
		chain->info.sType = VK_STRUCTURE_TYPE_PRESENT_ID_KHR;
		chain->info.pNext = present->pNext;
		chain->info.swapchainCount = 1;
		chain->info.pPresentIds = &chain->id;
		present->pNext = &chain->info;
	}
	LatencyMark(device, latency.drawn, LATENCY_PRESENT_START);
	if (latency.onPresent != nullptr)
		latency.onPresent(false);
	if (latency.mode == LATENCY_ANTI_LAG && latency.drawn != 0)
		AntiLagUpdate(device, AMD_ANTI_LAG_ON, AMD_ANTI_LAG_STAGE_PRESENT, latency.drawn);
}

void LatencyAfterPresent(Device *device)
{
	if (device->latency.onPresent != nullptr)
		device->latency.onPresent(true);
	LatencyMark(device, device->latency.drawn, LATENCY_PRESENT_END);
	device->latency.drawn = 0;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
