// enhanced/include/enhanced/gfx_vk/vk_shader.h: the engine's shaders and vertex declarations (docs/vulkan-renderer.md,
// "Shaders", and the MaterialVertexShader / MaterialPixelShader / MaterialVertexDeclaration rows of "One place per
// engine object").
//
// A zone's shader (MaterialVertexShader / MaterialPixelShader loadDef: shader model 4 bytecode) is compiled to SPIR-V
// when the zone loads it, where the Direct3D build calls CreateVertexShader / CreatePixelShader, with the pipeline
// layout's bindings (PipelineShaderBindings). The compiler's register numbering is kept: input register n is
// location n, output register n is location n.
//
// A vertex declaration is matched the way D3D11's CreateInputLayout matches one: each input element names a semantic
// (POSITION, TEXCOORD1...) that the vertex shader's input signature (its ISGN chunk) places in a register, so the
// element's attribute goes to that register's location. Elements the shader doesn't read are left out; a shader
// input no element supplies makes the declaration fail, as CreateInputLayout does. Strides are not part of a
// declaration in either API: the pipelines take them as dynamic state from the bound vertex buffers.
//
// Shaders and layouts come from fixed pools; compiling uses one arena under the store's lock (the engine loads zones
// on several threads). Freestanding: no C++ library, no allocation beyond the arena the caller gives.
#pragma once
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/vk_pipeline.h"

namespace gfx {

struct Shader;
struct ShaderStore;
struct VertexElement;

enum : uint32_t { SHADER_POOL_SIZE = 16384, LAYOUT_POOL_SIZE = 16384, SIGNATURE_MAX = 32 };

// One element of a shader's input signature (ISGN).
struct SignatureElement
{
	char name[24];           // the semantic, as the shader names it
	uint32_t index;          // the semantic index
	uint32_t systemValue;    // 0 for an ordinary input; SV_VertexID and the like are not supplied by the declaration
	uint32_t reg;            // the input register: the attribute's location
	uint32_t componentType;  // 1 unsigned, 2 signed, 3 float
	uint8_t mask;
};

// The API's part: the shader made from its bytecode (`info` and the handles), and the handles' end.
bool CompileEngineShader(ShaderStore *store, const void *dxbc, size_t size, ShaderStage stage, Shader *shader);
void DestroyEngineShader(Device *device, Shader *shader);
// One attribute of a layout: a shader input fed from a declaration's element. False for a format it can't have.
bool AddVertexAttribute(VertexLayout *layout, const SignatureElement &input, const VertexElement &element);

// Reads a DXBC container's input signature. False when the container has none or is malformed.
bool ReadInputSignature(const void *dxbc, size_t size, SignatureElement *elements, uint32_t max, uint32_t *count);

struct Shader
{
	uint64_t id;               // never given to another shader (PoolId): a pipeline is known by it, not by a handle or address
	ShaderHandle module;
	ShaderHandle modelModule;  // optional vertex variant, indexed by InstanceIndex
	ShaderInterface info;
	uint32_t inputCount;                       // vertex shaders: the input signature
	SignatureElement inputs[SIGNATURE_MAX];
};

// One input element as the engine describes it (D3D11_INPUT_ELEMENT_DESC's fields that matter).
struct VertexElement
{
	const char *semantic;
	uint32_t semanticIndex;
	uint32_t dxgiFormat;
	uint32_t slot;    // the vertex buffer
	uint32_t offset;  // within a vertex
};

struct ShaderStore
{
	Device *device;
	Arena arena;               // the compiler's memory, reused for every shader
	volatile int lock;
	Shader shaders[SHADER_POOL_SIZE];
	uint32_t freeShaders[SHADER_POOL_SIZE];
	uint32_t freeShaderCount;
	VertexLayout layouts[LAYOUT_POOL_SIZE];
	uint32_t freeLayouts[LAYOUT_POOL_SIZE];
	uint32_t freeLayoutCount;
	uint32_t failures;         // shaders that could not be compiled
	uint64_t lastId;           // counts the ids given (PoolId)
	uint32_t releases;         // shaders and layouts released, and how many of them the pipelines were last swept for
	uint32_t swept;
	uint32_t releaseFrame;     // the frame being recorded at the last release
};

// `arena`/`arenaSize`: memory for the compiler (16 MiB holds any of the game's shaders).
void InitShaderStore(ShaderStore *store, Device *device, void *arena, size_t arenaSize);
// Destroys every shader module still alive.
void DestroyShaderStore(ShaderStore *store);

// Compiles a zone's shader and makes its module. Null, with a message naming what the compiler stopped at, when it
// can't be compiled or is not the stage expected.
Shader *CreateEngineShader(ShaderStore *store, const void *dxbc, size_t size, ShaderStage stage);
// The shader itself may go at once: pipelines made from it keep their own copy. The pipelines go with
// CollectReleasedPipelines.
void ReleaseEngineShader(ShaderStore *store, Shader *shader);

// The attribute table for `elements` against the vertex shader, or false where CreateInputLayout would fail (a shader
// input no element supplies, a format with no Vulkan vertex form).
bool BuildVertexLayout(const VertexElement *elements, uint32_t count, const Shader *vertexShader, VertexLayout *layout);
// The same into a pooled table: null on failure or when the pool is empty.
VertexLayout *CreateEngineVertexLayout(ShaderStore *store, const VertexElement *elements, uint32_t count, const Shader *vertexShader);
void ReleaseEngineVertexLayout(ShaderStore *store, VertexLayout *layout);

// An id for the object in `slot` of a pool: the slot below, a count that never repeats above. So whether the object an id
// was given to is still there is one look at its slot.
enum : uint32_t { POOL_ID_SLOT_BITS = 14 };
static_assert(SHADER_POOL_SIZE == 1u << POOL_ID_SLOT_BITS && LAYOUT_POOL_SIZE == 1u << POOL_ID_SLOT_BITS, "a slot fits its id");
// The pipeline of a vertex shader's instanced variant has the shader's id with this
enum : uint64_t { MODEL_VARIANT_ID = 1ull << 63 };

// Destroys the pipelines of shaders and layouts that have been released, once the GPU has finished every frame that could
// have drawn with them (all up to `finished`). Called once a frame: it looks through the table only after a release,
// two frames after the last of them, so a map that unloads costs one sweep. How many went.
uint32_t CollectReleasedPipelines(PipelineTable *table, ShaderStore *store, uint32_t finished);

}  // namespace gfx
#endif  // T6_EXPLICIT
