// enhanced/gfx_vk/vk_latch.cpp: the late latch's buffers and its compute shader (vk_latch.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_latch.h"
#include "enhanced/gfx_vk/camera_latch_spv.h"

#include <string.h>

namespace gfxvk {
namespace {

// Offsets a uniform or storage descriptor may have on every device (minUniformBufferOffsetAlignment is at most 256).
enum : uint32_t { STRIDE = 256, IDENTITY_AT = 0, PARAMS_AT = STRIDE, CPU_AT = STRIDE * (1 + FRAME_SLOTS), SHARED_SIZE = STRIDE * (1 + 2 * FRAME_SLOTS) };

unsigned char *Shared(const CameraLatch *latch, uint32_t offset)
{
	return static_cast<unsigned char *>(latch->shared.memory.mapped) + offset;
}

bool CreateComputePipeline(CameraLatch *latch)
{
	Device *device = latch->resources->device;
	VkDescriptorSetLayoutBinding bindings[3] = {};
	for (uint32_t i = 0; i < 3; ++i)
	{
		bindings[i].binding = i;
		bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		bindings[i].descriptorCount = 1;
		bindings[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
	}
	VkDescriptorSetLayoutCreateInfo setInfo = {};
	setInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	setInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR;
	setInfo.bindingCount = 3;
	setInfo.pBindings = bindings;
	if (device->vk.CreateDescriptorSetLayout(device->handle, &setInfo, nullptr, &latch->setLayout) != VK_SUCCESS)
		return false;
	VkPipelineLayoutCreateInfo layoutInfo = {};
	layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	layoutInfo.setLayoutCount = 1;
	layoutInfo.pSetLayouts = &latch->setLayout;
	if (device->vk.CreatePipelineLayout(device->handle, &layoutInfo, nullptr, &latch->layout) != VK_SUCCESS)
		return false;
	VkShaderModuleCreateInfo moduleInfo = {};
	moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	moduleInfo.codeSize = sizeof(CAMERA_LATCH_SPV);
	moduleInfo.pCode = CAMERA_LATCH_SPV;
	VkShaderModule module;
	if (device->vk.CreateShaderModule(device->handle, &moduleInfo, nullptr, &module) != VK_SUCCESS)
		return false;
	VkComputePipelineCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
	info.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	info.stage.module = module;
	info.stage.pName = "main";
	info.layout = latch->layout;
	const bool made = device->vk.CreateComputePipelines(device->handle, VK_NULL_HANDLE, 1, &info, nullptr, &latch->pipeline) == VK_SUCCESS;
	device->vk.DestroyShaderModule(device->handle, module, nullptr);
	if (!made)
		latch->pipeline = VK_NULL_HANDLE;
	return made;
}

void Barrier(const Device *device, VkCommandBuffer commands, VkPipelineStageFlags2 from, VkAccessFlags2 written, VkPipelineStageFlags2 to, VkAccessFlags2 read)
{
	VkMemoryBarrier2 barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
	barrier.srcStageMask = from;
	barrier.srcAccessMask = written;
	barrier.dstStageMask = to;
	barrier.dstAccessMask = read;
	VkDependencyInfo dependency = {};
	dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	dependency.memoryBarrierCount = 1;
	dependency.pMemoryBarriers = &barrier;
	device->vk.CmdPipelineBarrier2(commands, &dependency);
}

}  // namespace

bool CreateLatch(CameraLatch *latch, Resources *resources)
{
	memset(latch, 0, sizeof(*latch));
	latch->resources = resources;
	BufferDesc shared = {};
	shared.size = SHARED_SIZE;
	shared.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
	shared.kind = BUFFER_DYNAMIC;
	BufferDesc turned = {};
	turned.size = STRIDE * FRAME_SLOTS;
	turned.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
	turned.kind = BUFFER_STATIC;
	BufferDesc live = {};
	live.size = STRIDE;
	live.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
	live.kind = BUFFER_READBACK;  // cached and coherent system memory: cheap for the input thread, never stale for the GPU
	if (!CreateBuffer(resources, &shared, &latch->shared) || !CreateBuffer(resources, &turned, &latch->turned) ||
	    !CreateBuffer(resources, &live, &latch->live))
	{
		DestroyLatch(latch);
		return false;
	}
	CameraLatchMatrices identity;
	CameraLatch_Identity(&identity);
	memcpy(Shared(latch, IDENTITY_AT), &identity, sizeof(identity));
	for (uint32_t i = 0; i < FRAME_SLOTS; ++i)
		memcpy(Shared(latch, CPU_AT + STRIDE * i), &identity, sizeof(identity));
	memset(latch->live.memory.mapped, 0, STRIDE);  // (its check is wrong until the first report: the fallback counts)
	// The GPU mode is one the renderer can do without.
	if (resources->device->compute)
		CreateComputePipeline(latch);
	return true;
}

void DestroyLatch(CameraLatch *latch)
{
	if (latch->resources == nullptr)
		return;
	Device *device = latch->resources->device;
	if (latch->pipeline != VK_NULL_HANDLE)
		device->vk.DestroyPipeline(device->handle, latch->pipeline, nullptr);
	if (latch->layout != VK_NULL_HANDLE)
		device->vk.DestroyPipelineLayout(device->handle, latch->layout, nullptr);
	if (latch->setLayout != VK_NULL_HANDLE)
		device->vk.DestroyDescriptorSetLayout(device->handle, latch->setLayout, nullptr);
	Buffer *const buffers[] = {&latch->shared, &latch->turned, &latch->live};
	for (Buffer *buffer : buffers)
		if (buffer->handle != VK_NULL_HANDLE)
			DestroyBuffer(latch->resources, buffer);
	memset(latch, 0, sizeof(*latch));
}

void BeginLatch(CameraLatch *latch, VkCommandBuffer commands, uint32_t slot, uint32_t mode, const CameraLatchParams &params)
{
	latch->mode = mode;
	latch->params = params;
	if (mode != CAMERA_LATCH_GPU || !LatchOnGpu(latch))
		return;
	const Device *device = latch->resources->device;
	// Everything recorded before the view first, so that the mouse is read when the GPU gets here and not at the frame's
	// start; and whatever a cache holds of the live record dropped.
	Barrier(device, commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT | VK_PIPELINE_STAGE_2_HOST_BIT,
	        VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_HOST_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
	        VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
	const VkDescriptorBufferInfo buffers[3] = {
		{latch->shared.handle, PARAMS_AT + STRIDE * slot, sizeof(CameraLatchParams)},
		{latch->live.handle, 0, sizeof(CameraLatchLive)},
		{latch->turned.handle, STRIDE * slot, sizeof(CameraLatchMatrices)},
	};
	VkWriteDescriptorSet write = {};
	write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	write.descriptorCount = 3;
	write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
	write.pBufferInfo = buffers;
	device->vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, latch->pipeline);
	device->vk.CmdPushDescriptorSetKHR(commands, VK_PIPELINE_BIND_POINT_COMPUTE, latch->layout, 0, 1, &write);
	device->vk.CmdDispatch(commands, 1, 1, 1);
	Barrier(device, commands, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
	        VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT, VK_ACCESS_2_UNIFORM_READ_BIT);
}

void FinishLatch(CameraLatch *latch, uint32_t slot)
{
	if (latch->mode == CAMERA_LATCH_OFF)
		return;
	int x = latch->params.baseX, y = latch->params.baseY;
	if (latch->mouseNow != nullptr)
		latch->mouseNow(&x, &y);
	if (latch->mode == CAMERA_LATCH_GPU && LatchOnGpu(latch))
	{
		latch->params.fallbackX = x;
		latch->params.fallbackY = y;
		memcpy(Shared(latch, PARAMS_AT + STRIDE * slot), &latch->params, sizeof(latch->params));
	}
	else
	{
		CameraLatchMatrices matrices;
		CameraLatch_Matrices(latch->params, x, y, &matrices);
		memcpy(Shared(latch, CPU_AT + STRIDE * slot), &matrices, sizeof(matrices));
	}
	latch->mode = CAMERA_LATCH_OFF;
}

VkDescriptorBufferInfo LatchBinding(const CameraLatch *latch, uint32_t slot, uint32_t mode)
{
	if (mode == CAMERA_LATCH_GPU && LatchOnGpu(latch))
		return {latch->turned.handle, STRIDE * slot, sizeof(CameraLatchMatrices)};
	const uint32_t offset = mode == CAMERA_LATCH_OFF ? uint32_t(IDENTITY_AT) : CPU_AT + STRIDE * slot;
	return {latch->shared.handle, offset, sizeof(CameraLatchMatrices)};
}

}  // namespace gfxvk
#endif  // T6_VULKAN
