// enhanced/gfx_vk/vk_pass.cpp: bound state and render passes (vk_pass.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_pass.h"
#include "enhanced/gfx_vk/vk_texture.h"

#include <string.h>

namespace gfxvk {
namespace {

enum : uint32_t { MAX_BARRIERS = 64 };

struct Barriers
{
	VkImageMemoryBarrier2 items[MAX_BARRIERS];
	uint32_t count;
};

void StageAccess(VkImageLayout layout, VkPipelineStageFlags2 *stage, VkAccessFlags2 *access)
{
	switch (layout)
	{
	case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
		*access = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
		break;
	case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
		*access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		break;
	case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
	case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
		*access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
		break;
	case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
		*access = VK_ACCESS_2_TRANSFER_READ_BIT;
		break;
	case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
		*stage = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
		*access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
		break;
	case VK_IMAGE_LAYOUT_UNDEFINED:
		*stage = VK_PIPELINE_STAGE_2_NONE;
		*access = 0;
		break;
	default:
		*stage = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
		*access = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
		break;
	}
}

Image *Owner(Image *image)
{
	return image->owner != nullptr ? image->owner : image;
}

bool IsTarget(const Image *owner)
{
	return (owner->desc.usage & (IMAGE_COLOR_TARGET | IMAGE_DEPTH_TARGET)) != 0;
}

VkImageLayout AttachmentLayout(const Image *owner)
{
	return owner->info.depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
}

VkImageLayout SampledLayout(const Image *owner)
{
	return owner->info.depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

void AddBarrier(Barriers *barriers, Image *owner, uint32_t mip, VkImageLayout from, VkImageLayout to)
{
	if (barriers->count == MAX_BARRIERS)
		return;
	VkImageMemoryBarrier2 &barrier = barriers->items[barriers->count++];
	memset(&barrier, 0, sizeof(barrier));
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
	StageAccess(from, &barrier.srcStageMask, &barrier.srcAccessMask);
	StageAccess(to, &barrier.dstStageMask, &barrier.dstAccessMask);
	barrier.oldLayout = from;
	barrier.newLayout = to;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = owner->handle;
	barrier.subresourceRange.aspectMask = owner->aspect;
	barrier.subresourceRange.baseMipLevel = mip;
	barrier.subresourceRange.levelCount = 1;
	barrier.subresourceRange.layerCount = owner->layers;
}

LocalLayout *FindLocal(PassState *state, Image *owner, uint32_t mip)
{
	for (uint32_t i = 0; i < state->localCount; ++i)
		if (state->local[i].owner == owner && state->local[i].mip == mip)
			return &state->local[i];
	return nullptr;
}

// The layout a mip is in as this context's commands stand: a worker's own view of it, or the image's.
VkImageLayout CurrentLayout(PassState *state, Image *owner, uint32_t mip)
{
	if (state->deferred)
	{
		const LocalLayout *local = FindLocal(state, owner, mip);
		return local != nullptr ? local->current : VK_IMAGE_LAYOUT_MAX_ENUM;  // not used yet: whatever it is wanted in
	}
	return owner->mipLayouts[mip];
}

// Moves one mip of a target image to `to` (every layer, every aspect), unless it is there already. A worker's first
// use of a mip records no barrier: the render thread brings it there before executing the worker's commands.
void Move(PassState *state, Barriers *barriers, Image *owner, uint32_t mip, VkImageLayout to)
{
	if (state->deferred)
	{
		LocalLayout *local = FindLocal(state, owner, mip);
		if (local == nullptr)
		{
			if (state->localCount < PASS_LOCAL_LAYOUTS)
			{
				state->local[state->localCount++] = {owner, mip, to, to};
				return;
			}
			++state->localOverflow;  // falls back to the image's own layout below
		}
		else
		{
			if (local->current != to)
				AddBarrier(barriers, owner, mip, local->current, to);
			local->current = to;
			return;
		}
	}
	VkImageLayout &from = owner->mipLayouts[mip];
	if (from == to)
		return;
	AddBarrier(barriers, owner, mip, from, to);
	from = to;
}

void Record(PassState *state, Barriers *barriers)
{
	if (barriers->count == 0)
		return;
	CommandContext *context = state->context;
	VkDependencyInfo dependency = {};
	dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	dependency.imageMemoryBarrierCount = barriers->count;
	dependency.pImageMemoryBarriers = barriers->items;
	context->device->vk.CmdPipelineBarrier2(context->commands[context->slot], &dependency);
	barriers->count = 0;
}

bool SameSubresource(const TargetView *a, const TargetView *b)
{
	if (a == b)
		return true;
	return a != nullptr && b != nullptr && a->image != nullptr && a->image == b->image && a->mip == b->mip;
}

void ToAttachment(PassState *state, Barriers *barriers, TargetView *view)
{
	if (view != nullptr && view->image != nullptr)
		Move(state, barriers, view->image, view->mip, AttachmentLayout(view->image));
}

// A pass over `colors` and `depth`, each with its own clear (or the load its layout allows); records the barriers its
// attachments need first.
void BeginRendering(PassState *state, TargetView *const *colors, uint32_t colorCount, TargetView *depth,
	const bool *clearColor, const VkClearColorValue *colorValue, uint32_t clearDepthFlags, VkClearDepthStencilValue depthValue)
{
	CommandContext *context = state->context;
	Barriers barriers;
	barriers.count = 0;
	// what each attachment held before: an undefined mip has nothing to load
	// (a worker can't know: what it hasn't used yet is loaded)
	bool colorDefined[CONTEXT_MAX_COLOR_TARGETS] = {};
	for (uint32_t i = 0; i < colorCount; ++i)
	{
		colorDefined[i] = colors[i] != nullptr && (colors[i]->image == nullptr || CurrentLayout(state, colors[i]->image, colors[i]->mip) != VK_IMAGE_LAYOUT_UNDEFINED);
		ToAttachment(state, &barriers, colors[i]);
	}
	const bool depthDefined = depth != nullptr && CurrentLayout(state, depth->image, depth->mip) != VK_IMAGE_LAYOUT_UNDEFINED;
	ToAttachment(state, &barriers, depth);
	Record(state, &barriers);

	VkRenderingAttachmentInfo colorInfo[CONTEXT_MAX_COLOR_TARGETS] = {};
	VkRenderingAttachmentInfo depthInfo = {}, stencilInfo = {};
	uint32_t width = UINT32_MAX, height = UINT32_MAX;
	for (uint32_t i = 0; i < colorCount; ++i)
	{
		VkRenderingAttachmentInfo &info = colorInfo[i];
		info.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
		if (colors[i] == nullptr)
			continue;  // an unbound slot: imageView stays null
		info.imageView = AttachmentView(state, colors[i]);
		info.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		info.loadOp = clearColor[i] ? VK_ATTACHMENT_LOAD_OP_CLEAR : colorDefined[i] ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		info.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		info.clearValue.color = colorValue[i];
		// the back buffer is the swapchain image, as large as the window now is: the engine's idea of its size (the
		// size it asked for) can be larger, which Direct3D's swap chain scales and a pass may not draw past
		const bool back = colors[i]->kind == TARGET_BACK_BUFFER;
		const uint32_t viewWidth = back ? context->device->swapchain.extent.width : colors[i]->width;
		const uint32_t viewHeight = back ? context->device->swapchain.extent.height : colors[i]->height;
		width = viewWidth < width ? viewWidth : width;
		height = viewHeight < height ? viewHeight : height;
	}
	VkRenderingInfo rendering = {};
	rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
	rendering.layerCount = 1;
	rendering.colorAttachmentCount = colorCount;
	rendering.pColorAttachments = colorInfo;
	if (depth != nullptr)
	{
		depthInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
		depthInfo.imageView = depth->view;
		depthInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
		depthInfo.loadOp = (clearDepthFlags & CLEAR_DEPTH) ? VK_ATTACHMENT_LOAD_OP_CLEAR : depthDefined ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		depthInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		depthInfo.clearValue.depthStencil = depthValue;
		rendering.pDepthAttachment = &depthInfo;
		if (depth->aspect & VK_IMAGE_ASPECT_STENCIL_BIT)
		{
			stencilInfo = depthInfo;
			stencilInfo.loadOp = (clearDepthFlags & CLEAR_STENCIL) ? VK_ATTACHMENT_LOAD_OP_CLEAR : depthDefined ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			rendering.pStencilAttachment = &stencilInfo;
		}
		width = depth->width < width ? depth->width : width;
		height = depth->height < height ? depth->height : height;
	}
	if (width == UINT32_MAX)
		width = height = 1;  // nothing bound: an empty pass
	rendering.renderArea.extent.width = width;
	rendering.renderArea.extent.height = height;
	context->device->vk.CmdBeginRendering(context->commands[context->slot], &rendering);
	++state->passes;
}

bool Recording(const PassState *state)
{
	return state->context != nullptr && state->context->recording;
}

}  // namespace

void InitPassState(PassState *state, CommandContext *context)
{
	memset(state, 0, sizeof(*state));
	state->context = context;
	state->deferred = context != nullptr && context->kind == CONTEXT_DEFERRED;
	// R_InitCmdBufState's scissor: everything
	state->scissor.extent.width = 8192;
	state->scissor.extent.height = 8192;
	state->stencilWriteMask = 0xFF;
}

VkImageView AttachmentView(const PassState *state, const TargetView *view)
{
	if (view->kind == TARGET_BACK_BUFFER)
	{
		const Device *device = state->context->device;
		return device->swapchain.views[device->imageIndex];
	}
	return view->view;
}

void EndPass(PassState *state)
{
	if (!Recording(state))
	{
		state->open = false;
		return;
	}
	bool pending = state->clearDepthFlags != 0;
	for (uint32_t i = 0; i < state->colorCount; ++i)
		pending = pending || state->clearColor[i];
	if (!state->open && pending)
	{
		// the clears the pass was waiting for: a pass of its own
		BeginRendering(state, state->colors, state->colorCount, state->depth, state->clearColor, state->colorValue,
			state->clearDepthFlags, state->depthValue);
		state->open = true;
	}
	memset(state->clearColor, 0, sizeof(state->clearColor));
	state->clearDepthFlags = 0;
	if (state->open)
	{
		state->context->device->vk.CmdEndRendering(state->context->commands[state->context->slot]);
		state->open = false;
	}
}

void SetTargets(PassState *state, TargetView *const *colors, uint32_t colorCount, TargetView *depth)
{
	if (colorCount > CONTEXT_MAX_COLOR_TARGETS)
		colorCount = CONTEXT_MAX_COLOR_TARGETS;
	// trailing null colour slots bind nothing
	while (colorCount > 0 && colors[colorCount - 1] == nullptr)
		--colorCount;
	bool same = colorCount == state->colorCount && depth == state->depth;
	for (uint32_t i = 0; same && i < colorCount; ++i)
		same = colors[i] == state->colors[i];
	if (same)
		return;
	EndPass(state);
	memset(state->colors, 0, sizeof(state->colors));
	for (uint32_t i = 0; i < colorCount; ++i)
		state->colors[i] = colors[i];
	state->colorCount = colorCount;
	state->depth = depth;
}

void SetViewport(PassState *state, float x, float y, float width, float height, float minDepth, float maxDepth)
{
	state->viewport.x = x;
	state->viewport.y = y;
	state->viewport.width = width;
	state->viewport.height = height;
	state->viewport.minDepth = minDepth;
	state->viewport.maxDepth = maxDepth;
}

void SetShaderResource(PassState *state, uint32_t slot, Image *image)
{
	if (slot < PASS_SHADER_RESOURCES)
		state->textures[slot] = image;
}

void ClearColor(PassState *state, TargetView *view, const float color[4])
{
	if (view == nullptr || view->kind == TARGET_DEPTH || !Recording(state))
		return;
	VkClearColorValue value;
	for (int c = 0; c < 4; ++c)
		value.float32[c] = color[c];
	for (uint32_t i = 0; i < state->colorCount; ++i)
	{
		if (!SameSubresource(state->colors[i], view))
			continue;
		if (state->open)
		{
			VkClearAttachment attachment = {};
			attachment.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			attachment.colorAttachment = i;
			attachment.clearValue.color = value;
			VkClearRect rect = {};
			rect.rect.extent.width = view->width;
			rect.rect.extent.height = view->height;
			rect.layerCount = 1;
			state->context->device->vk.CmdClearAttachments(state->context->commands[state->context->slot], 1, &attachment, 1, &rect);
		}
		else
		{
			state->clearColor[i] = true;
			state->colorValue[i] = value;
		}
		return;
	}
	// not bound: a pass of its own, and the bound targets' pass is reopened when next needed
	EndPass(state);
	const bool clear = true;
	VkClearDepthStencilValue unused = {};
	BeginRendering(state, &view, 1, nullptr, &clear, &value, 0, unused);
	state->context->device->vk.CmdEndRendering(state->context->commands[state->context->slot]);
}

void ClearDepthStencil(PassState *state, TargetView *view, uint32_t flags, float depth, uint8_t stencil)
{
	flags &= CLEAR_DEPTH | CLEAR_STENCIL;
	if (view == nullptr || view->kind != TARGET_DEPTH || flags == 0 || !Recording(state))
		return;
	if (!(view->aspect & VK_IMAGE_ASPECT_STENCIL_BIT))
		flags &= ~static_cast<uint32_t>(CLEAR_STENCIL);
	if (flags == 0)
		return;
	VkClearDepthStencilValue value = {depth, stencil};
	if (SameSubresource(state->depth, view))
	{
		if (state->open)
		{
			VkClearAttachment attachment = {};
			attachment.aspectMask = ((flags & CLEAR_DEPTH) ? VK_IMAGE_ASPECT_DEPTH_BIT : 0u) | ((flags & CLEAR_STENCIL) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0u);
			attachment.clearValue.depthStencil = value;
			VkClearRect rect = {};
			rect.rect.extent.width = view->width;
			rect.rect.extent.height = view->height;
			rect.layerCount = 1;
			state->context->device->vk.CmdClearAttachments(state->context->commands[state->context->slot], 1, &attachment, 1, &rect);
		}
		else
		{
			// a second clear before the pass opens adds to the first (each aspect keeps its latest value)
			if (flags & CLEAR_DEPTH)
				state->depthValue.depth = depth;
			if (flags & CLEAR_STENCIL)
				state->depthValue.stencil = stencil;
			state->clearDepthFlags |= flags;
		}
		return;
	}
	EndPass(state);
	const bool noColor = false;
	VkClearColorValue unused = {};
	BeginRendering(state, nullptr, 0, view, &noColor, &unused, flags, value);
	state->context->device->vk.CmdEndRendering(state->context->commands[state->context->slot]);
}

VkCommandBuffer PrepareDraw(PassState *state, PassFormats *formats)
{
	if (!Recording(state))
		return VK_NULL_HANDLE;
	// the bound textures readable: a mip that is a target of the open pass can't be (Direct3D unbinds it)
	Barriers barriers;
	barriers.count = 0;
	for (uint32_t slot = 0; slot < PASS_SHADER_RESOURCES; ++slot)
	{
		Image *const texture = state->textures[slot];
		if (texture == nullptr)
			continue;
		Image *const owner = Owner(texture);
		if (!IsTarget(owner))
			continue;  // a texture: in its resting layout since its upload
		const uint32_t first = texture->baseMip, last = texture->baseMip + texture->desc.mips;
		bool conflict = false;
		for (uint32_t i = 0; i < state->colorCount && !conflict; ++i)
			conflict = state->colors[i] != nullptr && state->colors[i]->image == owner && state->colors[i]->mip >= first && state->colors[i]->mip < last;
		if (state->depth != nullptr && state->depth->image == owner && state->depth->mip >= first && state->depth->mip < last)
			conflict = true;
		if (conflict)
		{
			++state->conflicts;
			state->textures[slot] = nullptr;
			continue;
		}
		for (uint32_t mip = first; mip < last && mip < IMAGE_MAX_MIPS; ++mip)
			Move(state, &barriers, owner, mip, SampledLayout(owner));
	}
	if (barriers.count != 0)
	{
		// layouts change outside a pass: the open one ends and reopens over what it drew
		if (state->open)
			EndPass(state);
		Record(state, &barriers);
	}
	if (!state->open)
	{
		BeginRendering(state, state->colors, state->colorCount, state->depth, state->clearColor, state->colorValue,
			state->clearDepthFlags, state->depthValue);
		memset(state->clearColor, 0, sizeof(state->clearColor));
		state->clearDepthFlags = 0;
		state->open = true;
	}
	if (formats != nullptr)
	{
		memset(formats, 0, sizeof(*formats));
		formats->colorCount = state->colorCount;
		formats->samples = VK_SAMPLE_COUNT_1_BIT;
		for (uint32_t i = 0; i < state->colorCount; ++i)
		{
			if (state->colors[i] == nullptr)
				continue;
			formats->colors[i] = state->colors[i]->format;
			formats->samples = static_cast<VkSampleCountFlagBits>(state->colors[i]->samples);
		}
		if (state->depth != nullptr)
		{
			formats->depth = state->depth->format;
			formats->stencil = (state->depth->aspect & VK_IMAGE_ASPECT_STENCIL_BIT) ? state->depth->format : VK_FORMAT_UNDEFINED;
			formats->samples = static_cast<VkSampleCountFlagBits>(state->depth->samples);
		}
	}
	return state->context->commands[state->context->slot];
}

namespace {

// Where a copy's mips are: a target's are tracked per mip by the passes (Move); any other image is in one resting
// layout (vk_resources.cpp's, shader-read when sampled) and is tracked here per mip until the copy puts it back.
struct CopyLayouts
{
	Image *owner;
	bool target;
	VkImageLayout mips[IMAGE_MAX_MIPS];
};

VkImageLayout ImageResting(const Image *owner)
{
	return (owner->desc.usage & IMAGE_SAMPLED) ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL;
}

void BeginCopyLayouts(CopyLayouts *layouts, Image *owner)
{
	layouts->owner = owner;
	layouts->target = IsTarget(owner);
	// an image in the upload batch being recorded is in its resting layout by the time the frame runs (the batch is
	// submitted ahead of it)
	const VkImageLayout layout = owner->pending ? ImageResting(owner) : owner->layout;
	for (uint32_t mip = 0; mip < IMAGE_MAX_MIPS; ++mip)
		layouts->mips[mip] = layout;
}

// One mip to `to`.
void CopyMove(PassState *state, Barriers *barriers, CopyLayouts *layouts, uint32_t mip, VkImageLayout to)
{
	if (layouts->target)
	{
		Move(state, barriers, layouts->owner, mip, to);
		return;
	}
	if (layouts->mips[mip] != to)
		AddBarrier(barriers, layouts->owner, mip, layouts->mips[mip], to);
	layouts->mips[mip] = to;
}

void EndCopyLayouts(Barriers *barriers, CopyLayouts *layouts)
{
	if (layouts->target)
		return;
	const VkImageLayout resting = ImageResting(layouts->owner);
	for (uint32_t mip = 0; mip < layouts->owner->desc.mips && mip < IMAGE_MAX_MIPS; ++mip)
		if (layouts->mips[mip] != resting)
			AddBarrier(barriers, layouts->owner, mip, layouts->mips[mip], resting);
	if (!layouts->owner->pending)  // the batch puts a pending image in its resting layout itself
		layouts->owner->layout = resting;
}

// The open pass ended and the commands to record into, or null when nothing is being recorded.
VkCommandBuffer CopyCommands(PassState *state)
{
	if (!Recording(state))
		return VK_NULL_HANDLE;
	EndPass(state);
	CommandContext *context = state->context;
	return context->commands[context->slot];
}

uint32_t MipSize(uint32_t size, uint32_t mip)
{
	const uint32_t s = size >> mip;
	return s != 0 ? s : 1;
}

VkImageSubresourceLayers Layers(const Image *owner, uint32_t mip)
{
	VkImageSubresourceLayers layers = {};
	layers.aspectMask = owner->aspect;
	layers.mipLevel = mip;
	layers.layerCount = owner->layers;
	return layers;
}

}  // namespace

void CopyStagingToImage(PassState *state, StagingTexture *source, Image *destination)
{
	if (source == nullptr || destination == nullptr)
		return;
	Image *const owner = Owner(destination);
	const uint32_t depth = owner->desc.type == IMAGE_3D ? owner->desc.depth : 1;
	if (owner->desc.width != source->width || owner->desc.height != source->height || depth != source->depth ||
	    owner->info.depth)
		return;
	const VkCommandBuffer commands = CopyCommands(state);
	if (commands == VK_NULL_HANDLE)
		return;
	const Device *device = state->context->device;
	Barriers barriers = {};
	CopyLayouts layouts;
	BeginCopyLayouts(&layouts, owner);
	CopyMove(state, &barriers, &layouts, 0, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	Record(state, &barriers);
	VkBufferImageCopy region = {};
	// the staging texture's pitches, in texels (its rows and slices are those of the format's blocks)
	const uint32_t block = owner->info.blockSize != 0 ? owner->info.blockSize : 1;
	region.bufferRowLength = source->rowPitch / owner->info.bytesPerBlock * block;
	region.bufferImageHeight = source->depthPitch / source->rowPitch * block;
	region.imageSubresource = Layers(owner, 0);
	region.imageExtent = {source->width, source->height, source->depth};
	device->vk.CmdCopyBufferToImage(commands, source->buffer.handle, owner->handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
	EndCopyLayouts(&barriers, &layouts);
	Record(state, &barriers);
}

void RecordDynamicUploads(PassState *state, TextureStore *textures)
{
	if (state->deferred || !Recording(state))
		return;
	DynamicUpload uploads[DYNAMIC_TEXTURE_POOL_SIZE];
	const uint32_t count = TakeDynamicUploads(textures, uploads, DYNAMIC_TEXTURE_POOL_SIZE);
	for (uint32_t i = 0; i < count; ++i)
		CopyStagingToImage(state, uploads[i].source, uploads[i].image);
}

void CopyImageToStaging(PassState *state, StagingTexture *destination, Image *source)
{
	if (source == nullptr || destination == nullptr || !destination->readback)
		return;
	Image *const from = Owner(source);
	if (from->desc.width != destination->width || from->desc.height != destination->height || from->desc.samples != 1 ||
	    from->info.depth || from->info.bytesPerBlock * destination->width != destination->rowPitch)
		return;
	const VkCommandBuffer commands = CopyCommands(state);
	if (commands == VK_NULL_HANDLE)
		return;
	Barriers barriers = {};
	CopyLayouts layouts;
	BeginCopyLayouts(&layouts, from);
	CopyMove(state, &barriers, &layouts, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	Record(state, &barriers);
	VkBufferImageCopy region = {};
	region.imageSubresource = Layers(from, 0);
	region.imageSubresource.layerCount = 1;
	region.imageExtent = {destination->width, destination->height, 1};
	const Device *device = state->context->device;
	device->vk.CmdCopyImageToBuffer(commands, from->handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination->buffer.handle, 1, &region);
	EndCopyLayouts(&barriers, &layouts);
	Record(state, &barriers);
	// the copy's writes made visible to the host once the frame has finished (the fence wait does the rest)
	VkMemoryBarrier2 host = {};
	host.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
	host.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
	host.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
	host.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT;
	host.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
	VkDependencyInfo dependency = {};
	dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	dependency.memoryBarrierCount = 1;
	dependency.pMemoryBarriers = &host;
	device->vk.CmdPipelineBarrier2(commands, &dependency);
}

void CopyImage(PassState *state, Image *destination, Image *source)
{
	if (source == nullptr || destination == nullptr)
		return;
	Image *const to = Owner(destination), *const from = Owner(source);
	if (to == from || to->desc.width != from->desc.width || to->desc.height != from->desc.height ||
	    to->desc.depth != from->desc.depth || to->desc.mips != from->desc.mips || to->desc.samples != from->desc.samples ||
	    to->layers != from->layers || to->aspect != from->aspect)
		return;
	const VkCommandBuffer commands = CopyCommands(state);
	if (commands == VK_NULL_HANDLE)
		return;
	Barriers barriers = {};
	CopyLayouts toLayouts, fromLayouts;
	BeginCopyLayouts(&toLayouts, to);
	BeginCopyLayouts(&fromLayouts, from);
	const uint32_t mips = to->desc.mips < IMAGE_MAX_MIPS ? to->desc.mips : IMAGE_MAX_MIPS;
	VkImageCopy regions[IMAGE_MAX_MIPS];
	for (uint32_t mip = 0; mip < mips; ++mip)
	{
		CopyMove(state, &barriers, &fromLayouts, mip, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
		CopyMove(state, &barriers, &toLayouts, mip, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		VkImageCopy &region = regions[mip];
		memset(&region, 0, sizeof(region));
		region.srcSubresource = Layers(from, mip);
		region.dstSubresource = Layers(to, mip);
		region.extent = {MipSize(to->desc.width, mip), MipSize(to->desc.height, mip),
		                 to->desc.type == IMAGE_3D ? MipSize(to->desc.depth, mip) : 1};
		if (barriers.count + 2 > MAX_BARRIERS)
			Record(state, &barriers);
	}
	Record(state, &barriers);
	state->context->device->vk.CmdCopyImage(commands, from->handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to->handle,
	                                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, mips, regions);
	EndCopyLayouts(&barriers, &toLayouts);
	EndCopyLayouts(&barriers, &fromLayouts);
	Record(state, &barriers);
}

void CopyFirstMip(PassState *state, Image *destination, Image *source)
{
	if (source == nullptr || destination == nullptr)
		return;
	Image *const to = Owner(destination), *const from = Owner(source);
	const uint32_t toMip = 0, fromMip = 0;  // the resources' subresource 0, whatever mips the views see
	if (to == from || to->desc.samples != from->desc.samples || to->aspect != from->aspect || to->layers != from->layers)
		return;
	const VkCommandBuffer commands = CopyCommands(state);
	if (commands == VK_NULL_HANDLE)
		return;
	Barriers barriers = {};
	CopyLayouts toLayouts, fromLayouts;
	BeginCopyLayouts(&toLayouts, to);
	BeginCopyLayouts(&fromLayouts, from);
	CopyMove(state, &barriers, &fromLayouts, fromMip, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	CopyMove(state, &barriers, &toLayouts, toMip, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	Record(state, &barriers);
	VkImageCopy region = {};
	region.srcSubresource = Layers(from, fromMip);
	region.dstSubresource = Layers(to, toMip);
	const uint32_t width = MipSize(from->desc.width, fromMip), height = MipSize(from->desc.height, fromMip);
	const uint32_t toWidth = MipSize(to->desc.width, toMip), toHeight = MipSize(to->desc.height, toMip);
	region.extent = {width < toWidth ? width : toWidth, height < toHeight ? height : toHeight, 1};
	state->context->device->vk.CmdCopyImage(commands, from->handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to->handle,
	                                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
	EndCopyLayouts(&barriers, &toLayouts);
	EndCopyLayouts(&barriers, &fromLayouts);
	Record(state, &barriers);
}

void ResolveImage(PassState *state, Image *destination, Image *source)
{
	if (source == nullptr || destination == nullptr)
		return;
	Image *const to = Owner(destination), *const from = Owner(source);
	if (from->desc.samples <= 1 || to->desc.samples != 1 || to->desc.width != from->desc.width ||
	    to->desc.height != from->desc.height || from->info.depth || to->info.depth)
		return;
	const VkCommandBuffer commands = CopyCommands(state);
	if (commands == VK_NULL_HANDLE)
		return;
	Barriers barriers = {};
	CopyLayouts toLayouts, fromLayouts;
	BeginCopyLayouts(&toLayouts, to);
	BeginCopyLayouts(&fromLayouts, from);
	CopyMove(state, &barriers, &fromLayouts, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	CopyMove(state, &barriers, &toLayouts, 0, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	Record(state, &barriers);
	VkImageResolve region = {};
	region.srcSubresource = Layers(from, 0);
	region.srcSubresource.layerCount = 1;
	region.dstSubresource = Layers(to, 0);
	region.dstSubresource.layerCount = 1;
	region.extent = {to->desc.width, to->desc.height, 1};
	state->context->device->vk.CmdResolveImage(commands, from->handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to->handle,
	                                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
	EndCopyLayouts(&barriers, &toLayouts);
	EndCopyLayouts(&barriers, &fromLayouts);
	Record(state, &barriers);
}

void CopyBackBuffer(PassState *state, Image *destination)
{
	if (destination == nullptr || state->deferred)
		return;
	Image *const to = Owner(destination);
	const Device *device = state->context->device;
	const Swapchain &swapchain = device->swapchain;
	if (!(swapchain.usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) || swapchain.handle == VK_NULL_HANDLE ||
	    to->desc.width != swapchain.extent.width || to->desc.height != swapchain.extent.height ||
	    to->desc.samples != 1 || to->info.depth)
		return;
	const VkCommandBuffer commands = CopyCommands(state);
	if (commands == VK_NULL_HANDLE)
		return;
	const VkImage back = swapchain.images[device->imageIndex];
	Barriers barriers = {};
	CopyLayouts layouts;
	BeginCopyLayouts(&layouts, to);
	CopyMove(state, &barriers, &layouts, 0, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	VkImageMemoryBarrier2 &barrier = barriers.items[barriers.count++];
	memset(&barrier, 0, sizeof(barrier));
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
	StageAccess(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, &barrier.srcStageMask, &barrier.srcAccessMask);
	StageAccess(VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, &barrier.dstStageMask, &barrier.dstAccessMask);
	barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = back;
	barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	barrier.subresourceRange.levelCount = 1;
	barrier.subresourceRange.layerCount = 1;
	const VkImageMemoryBarrier2 toAttachment = [&] {
		VkImageMemoryBarrier2 b = barrier;
		b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
		b.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		StageAccess(VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, &b.srcStageMask, &b.srcAccessMask);
		StageAccess(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, &b.dstStageMask, &b.dstAccessMask);
		return b;
	}();
	Record(state, &barriers);
	VkImageBlit blit = {};
	blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	blit.srcSubresource.layerCount = 1;
	blit.srcOffsets[1] = {int32_t(swapchain.extent.width), int32_t(swapchain.extent.height), 1};
	blit.dstSubresource = Layers(to, 0);
	blit.dstOffsets[1] = blit.srcOffsets[1];
	device->vk.CmdBlitImage(commands, back, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to->handle,
	                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);
	barriers.items[barriers.count++] = toAttachment;
	EndCopyLayouts(&barriers, &layouts);
	Record(state, &barriers);
}

void GenerateMips(PassState *state, Image *view)
{
	if (view == nullptr)
		return;
	Image *const owner = Owner(view);
	const uint32_t first = view->baseMip;
	const uint32_t last = view->owner != nullptr ? first + view->desc.mips : owner->desc.mips;
	if (owner->desc.samples != 1 || owner->info.depth || owner->desc.type == IMAGE_3D || last <= first + 1)
		return;
	const VkCommandBuffer commands = CopyCommands(state);
	if (commands == VK_NULL_HANDLE)
		return;
	const Device *device = state->context->device;
	Barriers barriers = {};
	CopyLayouts layouts;
	BeginCopyLayouts(&layouts, owner);
	for (uint32_t mip = first + 1; mip < last && mip < IMAGE_MAX_MIPS; ++mip)
	{
		CopyMove(state, &barriers, &layouts, mip - 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
		CopyMove(state, &barriers, &layouts, mip, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		Record(state, &barriers);
		VkImageBlit blit = {};
		blit.srcSubresource = Layers(owner, mip - 1);
		blit.srcOffsets[1] = {int32_t(MipSize(owner->desc.width, mip - 1)), int32_t(MipSize(owner->desc.height, mip - 1)), 1};
		blit.dstSubresource = Layers(owner, mip);
		blit.dstOffsets[1] = {int32_t(MipSize(owner->desc.width, mip)), int32_t(MipSize(owner->desc.height, mip)), 1};
		device->vk.CmdBlitImage(commands, owner->handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, owner->handle,
		                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
	}
	EndCopyLayouts(&barriers, &layouts);
	Record(state, &barriers);
}

bool FinishCommandList(PassState *worker)
{
	if (!Recording(worker) || !worker->deferred)
		return false;
	EndPass(worker);
	if (!EndContext(worker->context))
		return false;
	worker->finished = true;
	// the bound state back to its defaults (the layouts stay for ExecuteCommandList)
	CommandContext *context = worker->context;
	const uint32_t localCount = worker->localCount, overflow = worker->localOverflow, passes = worker->passes;
	const DrawStats stats = worker->stats;
	LocalLayout local[PASS_LOCAL_LAYOUTS];
	memcpy(local, worker->local, sizeof(LocalLayout) * localCount);
	InitPassState(worker, context);
	memcpy(worker->local, local, sizeof(LocalLayout) * localCount);
	worker->localCount = localCount;
	worker->localOverflow = overflow;
	worker->passes = passes;
	worker->stats = stats;
	worker->finished = true;
	return true;
}

void ExecuteCommandList(PassState *immediate, PassState *worker)
{
	if (!Recording(immediate) || worker == nullptr || !worker->finished)
		return;
	EndPass(immediate);
	Barriers barriers;
	barriers.count = 0;
	for (uint32_t i = 0; i < worker->localCount; ++i)
	{
		const LocalLayout &local = worker->local[i];
		VkImageLayout &now = local.owner->mipLayouts[local.mip];
		if (now != local.first)
		{
			if (barriers.count == MAX_BARRIERS)
				Record(immediate, &barriers);
			AddBarrier(&barriers, local.owner, local.mip, now, local.first);
		}
		now = local.current;  // where the worker's commands leave it
	}
	Record(immediate, &barriers);
	const VkCommandBuffer secondary = worker->context->commands[worker->context->slot];
	immediate->context->device->vk.CmdExecuteCommands(immediate->context->commands[immediate->context->slot], 1, &secondary);
	// the immediate's own pipeline binding is gone after a secondary runs
	immediate->boundCommands = VK_NULL_HANDLE;
	immediate->stats.Add(worker->stats);
	worker->stats = {};
	worker->finished = false;
	worker->localCount = 0;
	worker->localOverflow = 0;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
