// enhanced/gfx_dx12/dx_pipeline.cpp: samplers, the root signature, state bits, shaders and pipelines (dx_pipeline.h).
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_pipeline.h"
#include "enhanced/gfx_vk/vk_shader.h"

#ifdef T6_STORE
#include "enhanced/frame_timing.h"
#endif
#include "../simd_draw.h"
#include <string.h>

namespace gfx {
namespace {

uint32_t Read32(const uint8_t *p)
{
	uint32_t value;
	memcpy(&value, p, sizeof(value));
	return value;
}

void Message(const Device *device, const char *text)
{
	if (device->host.message != nullptr)
		device->host.message(text);
}

// What a pipeline needs to know of a shader: what it declares.
bool ReadDeclarations(const uint8_t *dxbc, size_t size, ShaderInterface *info)
{
	memset(info, 0, sizeof(*info));
	if (size < 36 || memcmp(dxbc, "DXBC", 4) != 0 || Read32(dxbc + 24) > size)
		return false;
	size = Read32(dxbc + 24);
	const uint32_t chunks = Read32(dxbc + 28);
	for (uint32_t c = 0; c < chunks && 36 + static_cast<size_t>(c) * 4 <= size; ++c)
	{
		const size_t at = Read32(dxbc + 32 + c * 4);
		if (at + 8 > size || memcmp(dxbc + at, "SHDR", 4) != 0)
			continue;
		const size_t length = Read32(dxbc + at + 4);
		if (length < 8 || length > size - at - 8)
			return false;
		const uint8_t *code = dxbc + at + 8;
		const uint32_t words = static_cast<uint32_t>(length / 4);
		const uint32_t program = Read32(code) >> 16;
		if (program > 1)
			return false;
		info->stage = program == 1 ? SHADER_STAGE_VERTEX : SHADER_STAGE_PIXEL;
		for (uint32_t w = 2; w < words;)
		{
			const uint32_t token = Read32(code + w * 4), opcode = token & 0x7FF;
			const uint32_t count = opcode == 53 /* custom data */ ? (w + 1 < words ? Read32(code + (w + 1) * 4) : 0) : (token >> 24) & 0x7F;
			if (count == 0 || count > words - w)
				return false;
			if (opcode == 88 && count == 4)  // dcl_resource
			{
				const uint32_t reg = Read32(code + (w + 2) * 4);
				if (reg < 32)
				{
					info->textures |= 1u << reg;
					info->textureDim[reg] = static_cast<uint8_t>((token >> 11) & 0x1F);
				}
			}
			else if (opcode == 89 && count == 4)  // dcl_constantbuffer
			{
				const uint32_t reg = Read32(code + (w + 2) * 4);
				if (reg < 14)
					info->constantBufferVec4s[reg] = static_cast<uint16_t>(Read32(code + (w + 3) * 4));
			}
			w += count;
		}
		return true;
	}
	return false;
}

bool CreatePipeline(const PipelineLayout *root, const PipelineDesc *desc, const ShaderCode *vertex, const ShaderCode *pixel,
	const VertexLayout *layout, ID3D12PipelineState **pipeline)
{
	D3D12_INPUT_ELEMENT_DESC elements[PIPELINE_MAX_VERTEX_ATTRIBUTES] = {};
	for (uint32_t i = 0; i < layout->attributeCount; ++i)
	{
		const VertexAttribute &attribute = layout->attributes[i];
		elements[i] = {attribute.name, attribute.index, attribute.format, attribute.slot, attribute.offset,
			D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};
	}
	D3D12_GRAPHICS_PIPELINE_STATE_DESC info = {};
	info.pRootSignature = root->handle;
	info.VS = {vertex->code, vertex->size};
	if (pixel != nullptr)
		info.PS = {pixel->code, pixel->size};
	info.SampleMask = UINT32_MAX;
	DescribeState(desc->stateBits0, desc->stateBits1, static_cast<uint8_t>(desc->stencilWriteMask), &info.BlendState,
		&info.RasterizerState, &info.DepthStencilState);
	info.RasterizerState.DepthBias = desc->depthBias;
	info.RasterizerState.SlopeScaledDepthBias = desc->depthBiasSlope;
	info.InputLayout = {elements, layout->attributeCount};
	info.PrimitiveTopologyType = static_cast<D3D12_PRIMITIVE_TOPOLOGY_TYPE>(desc->topology);
	info.NumRenderTargets = desc->pass.colorCount;
	for (uint32_t i = 0; i < desc->pass.colorCount; ++i)
		info.RTVFormats[i] = desc->pass.colors[i];
	info.DSVFormat = desc->pass.depth;
	if (desc->pass.depth == DXGI_FORMAT_UNKNOWN)
		info.DepthStencilState.DepthEnable = info.DepthStencilState.StencilEnable = FALSE;
	info.SampleDesc.Count = desc->pass.samples;
	const HRESULT result = root->device->handle->CreateGraphicsPipelineState(&info, __uuidof(ID3D12PipelineState), reinterpret_cast<void **>(pipeline));
	if (FAILED(result))
		Message(root->device, "Direct3D 12: a pipeline could not be made");
	return SUCCEEDED(result);
}

}  // namespace

void DescribeSampler(uint32_t quality, uint32_t samplerState, D3D12_SAMPLER_DESC *info)
{
	if (quality >= SAMPLER_QUALITIES)
		quality = SAMPLER_QUALITIES - 1;
	memset(info, 0, sizeof(*info));
	info->Filter = static_cast<D3D12_FILTER>(SamplerFilter(quality, samplerState));
	const D3D12_TEXTURE_ADDRESS_MODE address[2] = {D3D12_TEXTURE_ADDRESS_MODE_WRAP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP};
	info->AddressU = address[(samplerState >> 5) & 1];
	info->AddressV = address[(samplerState >> 6) & 1];
	info->AddressW = address[(samplerState >> 7) & 1];
	info->MaxAnisotropy = info->Filter & FILTER_ANISOTROPIC ? 1u << quality : 1u;
	// the shadow maps' comparison, the engine's depth being reversed
	info->ComparisonFunc = info->Filter & FILTER_COMPARISON ? D3D12_COMPARISON_FUNC_GREATER : D3D12_COMPARISON_FUNC_NEVER;
	info->MaxLOD = D3D12_FLOAT32_MAX;
}

bool CreateSamplers(SamplerTable *table, Device *device)
{
	memset(table, 0, sizeof(*table));
	table->device = device;
	for (uint32_t quality = 0; quality < SAMPLER_QUALITIES; ++quality)
		for (uint32_t state = 0; state < SAMPLER_STATES; ++state)
		{
			D3D12_SAMPLER_DESC info;
			DescribeSampler(quality, state, &info);
			uint32_t found = 0;
			while (found < table->uniqueCount && memcmp(&table->uniqueInfo[found], &info, sizeof(info)) != 0)
				++found;
			if (found == table->uniqueCount)
			{
				const ViewHandle view = found < SAMPLER_MAX_UNIQUE ? TakeDescriptor(device, DESCRIPTOR_SAMPLER) : 0;
				if (view == 0)
				{
					DestroySamplers(table);
					return false;
				}
				device->handle->CreateSampler(&info, CpuDescriptor(device, view));
				table->unique[found] = view;
				table->uniqueInfo[found] = info;
				++table->uniqueCount;
			}
			table->byState[quality][state] = static_cast<uint8_t>(found);
		}
	return true;
}

void DestroySamplers(SamplerTable *table)
{
	for (uint32_t i = 0; i < table->uniqueCount; ++i)
		ReturnDescriptor(table->device, table->unique[i]);
	memset(table, 0, sizeof(*table));
}

bool CreatePipelineLayout(PipelineLayout *layout, Device *device, const SamplerTable *samplers, CameraLatch *latch)
{
	memset(layout, 0, sizeof(*layout));
	layout->device = device;
	layout->samplers = samplers;
	layout->latch = latch;
	D3D12_ROOT_PARAMETER parameters[ROOT_PARAMETERS] = {};
	D3D12_DESCRIPTOR_RANGE ranges[PIPELINE_TEXTURES + PIPELINE_SAMPLERS] = {};
	for (uint32_t i = 0; i < ROOT_TEXTURES; ++i)
	{
		parameters[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
		parameters[i].Descriptor.ShaderRegister = i < ROOT_CONSTANTS ? i % 2 : i - ROOT_CONSTANTS + 2;
		parameters[i].ShaderVisibility = i < ROOT_PIXEL_CONSTANTS ? D3D12_SHADER_VISIBILITY_VERTEX
			: i < ROOT_CONSTANTS ? D3D12_SHADER_VISIBILITY_PIXEL : D3D12_SHADER_VISIBILITY_ALL;
	}
	for (uint32_t i = 0; i < PIPELINE_TEXTURES + PIPELINE_SAMPLERS; ++i)
	{
		const bool texture = i < PIPELINE_TEXTURES;
		ranges[i].RangeType = texture ? D3D12_DESCRIPTOR_RANGE_TYPE_SRV : D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;
		ranges[i].NumDescriptors = 1;
		ranges[i].BaseShaderRegister = texture ? i : i - PIPELINE_TEXTURES;
		D3D12_ROOT_PARAMETER &parameter = parameters[ROOT_TEXTURES + i];
		parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		parameter.DescriptorTable = {1, &ranges[i]};
		parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	}
	D3D12_ROOT_SIGNATURE_DESC desc = {};
	desc.NumParameters = ROOT_PARAMETERS;
	desc.pParameters = parameters;
	desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
	ID3DBlob *blob = nullptr, *errors = nullptr;
	const bool made = SUCCEEDED(device->host.serializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors)) &&
		SUCCEEDED(device->handle->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), __uuidof(ID3D12RootSignature),
			reinterpret_cast<void **>(&layout->handle)));
	Release(errors);
	Release(blob);
	if (!made)
		return false;
	// what an unbound register reads: a view of nothing, which gives zeros, of the kind the shader declares
	const D3D12_SRV_DIMENSION dimensions[7] = {D3D12_SRV_DIMENSION_TEXTURE2D, D3D12_SRV_DIMENSION_TEXTURE2D, D3D12_SRV_DIMENSION_TEXTURE2D,
		D3D12_SRV_DIMENSION_TEXTURE2D, D3D12_SRV_DIMENSION_TEXTURE2DMS, D3D12_SRV_DIMENSION_TEXTURE3D, D3D12_SRV_DIMENSION_TEXTURECUBE};
	for (uint32_t i = 0; i < 7; ++i)
	{
		D3D12_SHADER_RESOURCE_VIEW_DESC view = {};
		view.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		view.ViewDimension = dimensions[i];
		view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		if (dimensions[i] != D3D12_SRV_DIMENSION_TEXTURE2DMS)
			view.Texture2D.MipLevels = 1;  // (the same place in each kind's part)
		layout->empty[i] = TakeDescriptor(device, DESCRIPTOR_TEXTURE);
		if (layout->empty[i] == 0)
			return false;
		device->handle->CreateShaderResourceView(nullptr, &view, CpuDescriptor(device, layout->empty[i]));
	}
	MipMaker &mips = layout->mips;
	for (ViewHandle &view : mips.views)
		view = TakeDescriptor(device, DESCRIPTOR_TEXTURE);
	mips.target = TakeDescriptor(device, DESCRIPTOR_COLOR);
	mips.sampler = TakeDescriptor(device, DESCRIPTOR_SAMPLER);
	if (mips.views[MIP_VIEWS - 1] == 0 || mips.target == 0 || mips.sampler == 0)
		return false;
	D3D12_SAMPLER_DESC linear = {};
	linear.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
	linear.AddressU = linear.AddressV = linear.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	linear.MaxAnisotropy = 1;
	linear.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
	linear.MaxLOD = D3D12_FLOAT32_MAX;
	device->handle->CreateSampler(&linear, CpuDescriptor(device, mips.sampler));
	return true;
}

void DestroyPipelineLayout(PipelineLayout *layout)
{
	if (layout->device == nullptr)
		return;
	for (const ViewHandle view : layout->empty)
		ReturnDescriptor(layout->device, view);
	for (const ViewHandle view : layout->mips.views)
		ReturnDescriptor(layout->device, view);
	ReturnDescriptor(layout->device, layout->mips.target);
	ReturnDescriptor(layout->device, layout->mips.sampler);
	for (auto &entry : layout->mips.pipelines)
		Release(entry.pipeline);
	Release(layout->handle);
	memset(layout, 0, sizeof(*layout));
}

void DescribeState(uint32_t bits0, uint32_t bits1, uint8_t stencilWriteMask, D3D12_BLEND_DESC *blend, D3D12_RASTERIZER_DESC *raster,
	D3D12_DEPTH_STENCIL_DESC *depth)
{
	memset(blend, 0, sizeof(*blend));
	memset(raster, 0, sizeof(*raster));
	memset(depth, 0, sizeof(*depth));
	// Load_CreateStateBits: bit 31 wireframe, cull from bits 14-15; the depth bias is the caller's
	raster->FillMode = bits0 >> 31 ? D3D12_FILL_MODE_WIREFRAME : D3D12_FILL_MODE_SOLID;
	raster->CullMode = static_cast<D3D12_CULL_MODE>(CULL_TABLE[(bits0 >> 14) & 3]);
	raster->DepthClipEnable = TRUE;
	// R_HW_CreateBlendState: blending on when the colour op (bits 8-10) is not 0; write RGB with bit 27, A with bit 28
	D3D12_RENDER_TARGET_BLEND_DESC &target = blend->RenderTarget[0];
	target.SrcBlend = target.SrcBlendAlpha = D3D12_BLEND_ONE;
	target.DestBlend = target.DestBlendAlpha = D3D12_BLEND_ZERO;
	target.BlendOp = target.BlendOpAlpha = D3D12_BLEND_OP_ADD;
	target.LogicOp = D3D12_LOGIC_OP_NOOP;
	target.RenderTargetWriteMask = static_cast<UINT8>(((bits0 & 0x08000000u) ? 7u : 0u) | ((bits0 >> 25) & 8u));
	if (bits0 & 0x700)
	{
		const uint8_t source = BLEND_TABLE[bits0 & 0xF], destination = BLEND_TABLE[(bits0 >> 4) & 0xF], op = BLEND_OP_TABLE[(bits0 >> 8) & 7];
		const uint8_t sourceAlpha = BLEND_TABLE[(bits0 >> 16) & 0xF], destinationAlpha = BLEND_TABLE[(bits0 >> 20) & 0xF],
			opAlpha = BLEND_OP_TABLE[(bits0 >> 24) & 7];
		// an alpha factor may not be a colour one
		const auto colour = [](uint8_t factor) { return factor == 3 || factor == 4 || factor == 9 || factor == 10; };
		if (source && destination && op && sourceAlpha && destinationAlpha && opAlpha && !colour(sourceAlpha) && !colour(destinationAlpha))
		{
			target.BlendEnable = TRUE;
			target.SrcBlend = static_cast<D3D12_BLEND>(source);
			target.DestBlend = static_cast<D3D12_BLEND>(destination);
			target.BlendOp = static_cast<D3D12_BLEND_OP>(op);
			target.SrcBlendAlpha = static_cast<D3D12_BLEND>(sourceAlpha);
			target.DestBlendAlpha = static_cast<D3D12_BLEND>(destinationAlpha);
			target.BlendOpAlpha = static_cast<D3D12_BLEND_OP>(opAlpha);
		}
		else
			target.RenderTargetWriteMask = 0xF;  // CreateBlendState fails: Direct3D 11's default state, which draws everything
	}
	// R_HW_CreateDepthStencilState
	depth->DepthEnable = ((bits1 >> 1) & 1) == 0;
	depth->DepthWriteMask = depth->DepthEnable && (bits1 & 1) ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
	depth->DepthFunc = static_cast<D3D12_COMPARISON_FUNC>(DEPTH_TEST_TABLE[(bits1 >> 2) & 3]);
	depth->StencilReadMask = 0xFF;
	depth->StencilWriteMask = stencilWriteMask;
	const auto side = [](uint32_t bits, uint32_t shift) {
		D3D12_DEPTH_STENCILOP_DESC ops;
		ops.StencilPassOp = static_cast<D3D12_STENCIL_OP>(STENCIL_OP_TABLE[(bits >> shift) & 7]);
		ops.StencilFailOp = static_cast<D3D12_STENCIL_OP>(STENCIL_OP_TABLE[(bits >> (shift + 3)) & 7]);
		ops.StencilDepthFailOp = static_cast<D3D12_STENCIL_OP>(STENCIL_OP_TABLE[(bits >> (shift + 6)) & 7]);
		ops.StencilFunc = static_cast<D3D12_COMPARISON_FUNC>(STENCIL_FUNC_TABLE[(bits >> (shift + 9)) & 7]);
		return ops;
	};
	if (bits1 & 0xC0)
	{
		const bool front = (bits1 & 0x40) != 0;
		depth->StencilEnable = front;  // a back-face-only stencil leaves stencil off
		uint32_t bits = front ? bits1 : (bits1 & 0x7F);
		if ((bits & 0x80) == 0)
		{
			// one-sided: the back face takes the front face's operations
			bits &= 0xFFFFF;
			bits |= (bits & 0xFFFFFF00u) << 12;
		}
		depth->FrontFace = side(bits, 8);
		depth->BackFace = side(bits, 20);
	}
	else
		depth->FrontFace = depth->BackFace = {D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_COMPARISON_FUNC_ALWAYS};
}

bool CompileEngineShader(ShaderStore *store, const void *dxbc, size_t size, ShaderStage stage, Shader *shader)
{
	if (!ReadDeclarations(static_cast<const uint8_t *>(dxbc), size, &shader->info))
	{
		Message(store->device, "Direct3D 12: a shader is not shader model 4 code");
		return false;
	}
	if (shader->info.stage != stage)
	{
		Message(store->device, "a shader is not the stage it was loaded as");
		return false;
	}
	ShaderCode *const code = static_cast<ShaderCode *>(HeapAlloc(GetProcessHeap(), 0, sizeof(ShaderCode) + size));
	if (code == nullptr)
		return false;
	code->size = size;
	memcpy(code->code, dxbc, size);
	shader->module = code;
	return true;
}

void DestroyEngineShader(Device *, Shader *shader)
{
	if (shader->module != nullptr)
		HeapFree(GetProcessHeap(), 0, shader->module);
}

bool AddVertexAttribute(VertexLayout *layout, const SignatureElement &input, const VertexElement &element)
{
	FormatInfo format;
	if (!DescribeDxgiFormat(element.dxgiFormat, &format) || format.blockSize != 1 || format.depth)
		return false;
	VertexAttribute &attribute = layout->attributes[layout->attributeCount++];
	memcpy(attribute.name, input.name, sizeof(attribute.name));
	attribute.index = input.index;
	attribute.format = static_cast<DXGI_FORMAT>(element.dxgiFormat);
	attribute.slot = element.slot;
	attribute.offset = element.offset;
	return true;
}

bool CreatePipelineCache(PipelineCache *cache, Device *device, const void *, size_t)
{
	cache->device = device;  // the driver keeps its own on disk
	return true;
}

void DestroyPipelineCache(PipelineCache *cache)
{
	cache->device = nullptr;
}

bool GetPipelineCacheData(const PipelineCache *, void *, size_t *size)
{
	*size = 0;
	return false;
}

void InitPipelineTable(PipelineTable *table, PipelineCache *cache, PipelineLayout *layout)
{
	memset(table, 0, sizeof(*table));
	table->cache = cache;
	table->layout = layout;
}

void DestroyPipelineTable(PipelineTable *table)
{
	if (table->layout == nullptr)
		return;
	for (PipelineEntry &entry : table->entries)
		Release(entry.pipeline);
	memset(table, 0, sizeof(*table));
}

// The description's bytes that select the pipeline: all plain values, the padding zeroed by whoever fills it.
uint64_t HashDesc(const PipelineDesc *desc)
{
	return PipelineBucketKey(*desc);
}

void DestroyTablePipeline(PipelineTable *, PipelineEntry *entry)
{
	Release(entry->pipeline);
}

ID3D12PipelineState *GetPipeline(PipelineTable *table, const PipelineDesc *desc, const ShaderCode *vertex, const ShaderCode *pixel, const VertexLayout *layout)
{
	Lock lock(&table->lock);
	uint32_t index = static_cast<uint32_t>(HashDesc(desc)) & (PIPELINE_TABLE_SIZE - 1);
	for (uint32_t probe = 0; probe < PIPELINE_TABLE_SIZE; ++probe, index = (index + 1) & (PIPELINE_TABLE_SIZE - 1))
	{
		PipelineEntry &entry = table->entries[index];
		if (entry.pipeline != nullptr || entry.failed)
		{
			if (memcmp(&entry.desc, desc, sizeof(*desc)) == 0)
				return entry.pipeline;
			continue;
		}
		if (table->count >= PIPELINE_TABLE_SIZE - PIPELINE_TABLE_SIZE / 8)
			return nullptr;
		entry.desc = *desc;
#ifdef T6_STORE
		const long long createStart = FrameTiming_Now();
#endif
		const bool created = CreatePipeline(table->layout, desc, vertex, pixel, layout, &entry.pipeline);
#ifdef T6_STORE
		if (createStart)
			FrameTiming_RecordLoad(LOAD_TIMING_PIPELINE, createStart);
#endif
		if (!created)
		{
			entry.pipeline = nullptr;
			entry.failed = true;
			++table->failures;
		}
		++table->count;
		return entry.pipeline;
	}
	return nullptr;
}

}  // namespace gfx
#endif  // T6_D3D12
