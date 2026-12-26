// tests/d3d12/shader_probe.cpp: does Direct3D 12 take the game's shaders as they are? Every shader of the test zones
// (shader model 4 DXBC, tools/shaders/extract.py) goes into a graphics pipeline made with the Direct3D 12 renderer's
// root signature: vertex shaders alone (a depth-only pass), pixel shaders with a vertex shader whose outputs feed them.
// The Vulkan renderer compiles them to SPIR-V instead; Direct3D 12 has no documentation that promises shader model 4,
// so this is checked against the real runtime (WARP on a Windows runner, .github/workflows/d3d12-renderer.yml).
//
//     shader_probe <folder of .dxbc> [--warp]
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Element
{
	std::string name;
	uint32_t index, systemValue, type, reg;
	uint8_t mask;
};

struct Shader
{
	std::string name;
	std::vector<uint8_t> code;
	std::vector<Element> inputs, outputs;
};

uint32_t Word(const uint8_t *p)
{
	uint32_t value;
	memcpy(&value, p, 4);
	return value;
}

std::vector<Element> Signature(const std::vector<uint8_t> &code, const char *tag)
{
	std::vector<Element> elements;
	const uint32_t chunks = Word(&code[28]);
	for (uint32_t c = 0; c < chunks; ++c)
	{
		const uint32_t offset = Word(&code[32 + 4 * c]);
		if (memcmp(&code[offset], tag, 4))
			continue;
		const uint8_t *chunk = &code[offset + 8];
		const uint32_t count = Word(chunk);
		for (uint32_t e = 0; e < count; ++e)
		{
			const uint8_t *row = chunk + 8 + 24 * e;
			elements.push_back({reinterpret_cast<const char *>(chunk) + Word(row), Word(row + 4), Word(row + 8), Word(row + 12), Word(row + 16), row[20]});
		}
	}
	return elements;
}

bool Feeds(const Shader &vertex, const Shader &pixel)
{
	for (const Element &in : pixel.inputs)
	{
		if (!_stricmp(in.name.c_str(), "SV_IsFrontFace"))
			continue;
		bool found = false;
		for (const Element &out : vertex.outputs)
			found |= out.index == in.index && out.reg == in.reg && !_stricmp(out.name.c_str(), in.name.c_str()) && (out.mask & in.mask) == in.mask;
		if (!found)
			return false;
	}
	return true;
}

ID3D12RootSignature *MakeRootSignature(ID3D12Device *device)
{
	// b0-b3 as root constant buffer views, t0-t15 and s0-s15 as tables
	D3D12_ROOT_PARAMETER parameters[6] = {};
	for (UINT i = 0; i < 4; ++i)
	{
		parameters[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
		parameters[i].Descriptor.ShaderRegister = i;
	}
	const D3D12_DESCRIPTOR_RANGE textures = {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 16, 0, 0, 0};
	const D3D12_DESCRIPTOR_RANGE samplers = {D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 16, 0, 0, 0};
	const D3D12_DESCRIPTOR_RANGE *ranges[2] = {&textures, &samplers};
	for (UINT i = 0; i < 2; ++i)
	{
		parameters[4 + i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		parameters[4 + i].DescriptorTable = {1, ranges[i]};
		parameters[4 + i].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	}
	const D3D12_ROOT_SIGNATURE_DESC desc = {6, parameters, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
	ID3DBlob *blob = nullptr, *errors = nullptr;
	ID3D12RootSignature *root = nullptr;
	if (FAILED(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors)) ||
	    FAILED(device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), __uuidof(ID3D12RootSignature), reinterpret_cast<void **>(&root))))
		return nullptr;
	return root;
}

HRESULT MakePipeline(ID3D12Device *device, ID3D12RootSignature *root, const Shader &vertex, const Shader *pixel)
{
	std::vector<D3D12_INPUT_ELEMENT_DESC> layout;
	for (const Element &in : vertex.inputs)
	{
		if (in.systemValue)
			continue;
		const DXGI_FORMAT format = in.type == 3 ? DXGI_FORMAT_R32G32B32A32_FLOAT : in.type == 1 ? DXGI_FORMAT_R32G32B32A32_UINT : DXGI_FORMAT_R32G32B32A32_SINT;
		layout.push_back({in.name.c_str(), in.index, format, 0, static_cast<UINT>(16 * layout.size()), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0});
	}
	D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
	desc.pRootSignature = root;
	desc.VS = {vertex.code.data(), vertex.code.size()};
	desc.SampleMask = ~0u;
	desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	desc.RasterizerState.DepthClipEnable = TRUE;
	for (D3D12_RENDER_TARGET_BLEND_DESC &target : desc.BlendState.RenderTarget)
	{
		target.SrcBlend = target.SrcBlendAlpha = D3D12_BLEND_ONE;
		target.DestBlend = target.DestBlendAlpha = D3D12_BLEND_ZERO;
		target.BlendOp = target.BlendOpAlpha = D3D12_BLEND_OP_ADD;
		target.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
	}
	desc.InputLayout = {layout.data(), static_cast<UINT>(layout.size())};
	desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	desc.SampleDesc.Count = 1;
	if (pixel)
	{
		desc.PS = {pixel->code.data(), pixel->code.size()};
		for (const Element &out : pixel->outputs)
			if (!_stricmp(out.name.c_str(), "SV_Target"))
				desc.NumRenderTargets = std::max<UINT>(desc.NumRenderTargets, out.index + 1);
		for (UINT i = 0; i < desc.NumRenderTargets; ++i)
			desc.RTVFormats[i] = DXGI_FORMAT_R16G16B16A16_FLOAT;
	}
	else
	{
		desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
		desc.DepthStencilState.DepthEnable = TRUE;
		desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
		desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
	}
	ID3D12PipelineState *pipeline = nullptr;
	const HRESULT result = device->CreateGraphicsPipelineState(&desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void **>(&pipeline));
	if (pipeline)
		pipeline->Release();
	return result;
}

}  // namespace

int main(int argc, char **argv)
{
	if (argc < 2)
		return 2;
	std::vector<Shader> vertexShaders, pixelShaders;
	const std::string folder = argv[1];
	WIN32_FIND_DATAA found;
	const HANDLE search = FindFirstFileA((folder + "\\*.dxbc").c_str(), &found);
	if (search == INVALID_HANDLE_VALUE)
		return printf("no shaders in %s\n", argv[1]), 2;
	do
	{
		Shader shader;
		shader.name = found.cFileName;
		shader.code.resize(found.nFileSizeLow);
		FILE *file = fopen((folder + "\\" + shader.name).c_str(), "rb");
		if (!file || fread(shader.code.data(), 1, shader.code.size(), file) != shader.code.size())
			return printf("can't read %s\n", found.cFileName), 2;
		fclose(file);
		shader.inputs = Signature(shader.code, "ISGN");
		shader.outputs = Signature(shader.code, "OSGN");
		(shader.name[0] == 'v' ? vertexShaders : pixelShaders).push_back(shader);
	} while (FindNextFileA(search, &found));

	IDXGIAdapter *adapter = nullptr;
	if (argc > 2 && !strcmp(argv[2], "--warp"))
	{
		IDXGIFactory4 *factory = nullptr;
		if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory4), reinterpret_cast<void **>(&factory))) ||
		    FAILED(factory->EnumWarpAdapter(__uuidof(IDXGIAdapter), reinterpret_cast<void **>(&adapter))))
			return printf("no WARP adapter\n"), 1;
	}
	ID3D12Device *device = nullptr;
	HRESULT result = D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void **>(&device));
	if (FAILED(result))
		return printf("D3D12CreateDevice: %08lx\n", static_cast<unsigned long>(result)), 1;
	ID3D12RootSignature *root = MakeRootSignature(device);
	if (!root)
		return printf("the root signature was refused\n"), 1;

	unsigned made = 0, refused = 0, unfed = 0;
	const auto count = [&](HRESULT made_, const Shader &vertex, const Shader *pixel) {
		if (SUCCEEDED(made_))
			++made;
		else if (++refused <= 20)
			printf("refused %08lx: %s %s\n", static_cast<unsigned long>(made_), vertex.name.c_str(), pixel ? pixel->name.c_str() : "");
	};
	for (const Shader &vertex : vertexShaders)
		count(MakePipeline(device, root, vertex, nullptr), vertex, nullptr);
	for (const Shader &pixel : pixelShaders)
	{
		const auto vertex = std::find_if(vertexShaders.begin(), vertexShaders.end(), [&](const Shader &v) { return Feeds(v, pixel); });
		if (vertex == vertexShaders.end())
		{
			++unfed;
			continue;
		}
		count(MakePipeline(device, root, *vertex, &pixel), *vertex, &pixel);
	}
	printf("%zu vertex and %zu pixel shaders: %u pipelines made, %u refused, %u pixel shaders no vertex shader feeds\n",
	       vertexShaders.size(), pixelShaders.size(), made, refused, unfed);
	return refused || unfed || !made;
}
