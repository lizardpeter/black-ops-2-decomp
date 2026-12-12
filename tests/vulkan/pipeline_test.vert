#version 450
// tests/vulkan/device_runner.cpp's pipeline test: bound as the game's compiled shaders are (vk_pipeline.h): constant
// buffers in set 0 from binding 0, textures in set 0 from binding 4, samplers in set 1.
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texcoord;
layout(set = 0, binding = 0) uniform Placement { vec4 offset; } cb0;  // xy moves the quad, z is its depth
layout(location = 0) out vec2 uv;
void main()
{
	uv = texcoord;
	gl_Position = vec4(position + cb0.offset.xy, cb0.offset.z, 1.0);
}
