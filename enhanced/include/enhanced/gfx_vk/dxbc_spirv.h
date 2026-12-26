// enhanced/include/enhanced/gfx_vk/dxbc_spirv.h: the game's compiled shaders (Direct3D shader model 4 bytecode, as stored in the zones'
// MaterialVertexShader / MaterialPixelShader assets) compiled to SPIR-V for the Vulkan renderer (docs/vulkan-renderer.md).
//
// This is an asset conversion done once per shader when a zone loads it, as the D3D11 renderer hands the same bytes
// to CreateVertexShader / CreatePixelShader: no Direct3D call is involved and nothing is converted while drawing.
// A shader whose source has been reconstructed is compiled from that source instead and never reaches this.
//
// Freestanding: no allocation except from the caller's arena, no C++ library.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace gfx {

// A bump allocator the compiler takes all its memory from. Reset `used` to reuse it for the next shader.
struct Arena
{
	uint8_t *base;
	size_t size;
	size_t used;
};

// Where each kind of shader input is bound. Register n of a kind is at `binding + n` in its set.
struct ShaderBindings
{
	uint32_t constantSet, constantBinding;  // cb0..: uniform blocks of float4
	uint32_t textureSet, textureBinding;    // t0..: sampled images
	uint32_t samplerSet, samplerBinding;    // s0..: samplers
	// The late latch (P0165, docs/late-latch.md): a uniform block of CameraLatchMatrices (enhanced/camera_latch.h) in the
	// constants' set. A vertex shader's reads of a camera matrix's rows (CameraRow) are turned by it. NO_CAMERA_BINDING:
	// the shader is compiled as it is.
	uint32_t cameraBinding = 0xFFFFFFFFu;
};

enum : uint32_t { NO_CAMERA_BINDING = 0xFFFFFFFFu };

// The camera matrices that end or start in clip space, where every shader of the game has them: the engine's
// constant buffers have one layout, which the shaders' own reflection data names (tests/vulkan/test_shaders.py checks
// every shader's). The view matrix alone (cb2, worldViewMatrix, inverseViewMatrix) stays the frame's: what is computed with it is in the
// frame's view space until one of these takes it to clip space.
enum CameraRowKind : uint32_t { CAMERA_ROW_NONE, CAMERA_ROW_TO_CLIP, CAMERA_ROW_FROM_CLIP };
struct CameraRowPlace
{
	CameraRowKind kind;
	uint32_t matrix;  // the matrix's first row in its buffer
};
inline CameraRowPlace CameraRow(uint32_t buffer, uint32_t row)
{
	if (buffer == 0 && row >= 32 && row < 40)  // projectionMatrix, viewProjectionMatrix
		return {CAMERA_ROW_TO_CLIP, row & ~3u};
	if (buffer == 0 && row >= 44 && row < 48)  // inverseViewProjectionMatrix
		return {CAMERA_ROW_FROM_CLIP, 44};
	if (buffer == 1 && row >= 4 && row < 8)    // worldViewProjectionMatrix
		return {CAMERA_ROW_TO_CLIP, 4};
	return {CAMERA_ROW_NONE, 0};
}

enum ShaderStage : uint32_t { SHADER_STAGE_VERTEX, SHADER_STAGE_PIXEL };

// The texture dimensions a shader declares (D3D10_SB_RESOURCE_DIMENSION values).
enum ShaderTextureDim : uint8_t { SHADER_TEX_NONE = 0, SHADER_TEX_2D = 3, SHADER_TEX_2DMS = 4, SHADER_TEX_3D = 5, SHADER_TEX_CUBE = 6 };

// Static draws store up to 64 complete cb3 records in one 12 KiB uniform block.
enum : uint32_t { MODEL_ROWS = 12, MODEL_BYTES = MODEL_ROWS * 16, MODEL_BATCH = 64 };
// From one model's record to the next in a batch: an array the shader indexes, or in Direct3D 12 a constant buffer each
#ifdef T6_D3D12
enum : uint32_t { MODEL_RECORD = 256 };
#else
enum : uint32_t { MODEL_RECORD = MODEL_BYTES };
#endif

// What the shader reads and writes: everything pipeline creation needs to know about it.
struct ShaderInterface
{
	ShaderStage stage;
	uint32_t inputRegisters;        // bit n: v<n> is an input at location n (not the pixel shader's position)
	uint32_t outputRegisters;       // bit n: o<n> is written; a vertex shader's position is not counted
	uint8_t inputComponentType[32];  // per input register: 1 unsigned int, 2 signed int, 3 float (D3D component types)
	uint16_t constantBufferVec4s[14];  // per cb register: the float4 count it declares, 0 if unused
	uint8_t textureDim[32];          // per t register: ShaderTextureDim
	uint32_t textures;              // bit n: t<n> is declared
	uint32_t compareTextures;       // bit n: t<n> is sampled with a comparison (its image view must be a depth view)
	uint32_t samplers;              // bit n: s<n> is declared
	uint32_t compareSamplers;       // bit n: s<n> is a comparison sampler
	uint32_t modelRowMask;          // cb3 rows read by instructions, all bits for relative indexing
	bool readsCamera;               // the camera block is declared (ShaderBindings::cameraBinding)
	bool readsFragCoord;
	bool discards;
};

inline bool SupportsModelVariant(const ShaderInterface &info)
{
	return info.stage == SHADER_STAGE_VERTEX && (info.modelRowMask & 15u) != 0 && info.constantBufferVec4s[3] <= MODEL_ROWS;
}

struct ShaderResult
{
	const uint32_t *words;  // in the arena
	uint32_t wordCount;
	const char *error;      // a static string naming what the shader uses that the compiler doesn't handle
	uint32_t errorToken;    // the instruction's offset in the shader, in tokens
	ShaderInterface info;
};

// Compiles one DXBC container (vs_4_0 or ps_4_0). False with result.error set when the container is malformed or uses
// something not handled; nothing is ever approximated.
bool DxbcToSpirv(const void *dxbc, size_t size, const ShaderBindings &bindings, Arena &arena, ShaderResult &result,
                 bool instanceModels = false);

}  // namespace gfx
