#version 450
// tests/vulkan/device_runner.cpp's pipeline test (see pipeline_test.vert).
layout(location = 0) in vec2 uv;
layout(set = 0, binding = 1) uniform Tint { vec4 tint; } cb1;
layout(set = 0, binding = 4) uniform texture2D t0;
layout(set = 1, binding = 0) uniform sampler s0;
layout(location = 0) out vec4 color;
void main()
{
	color = texture(sampler2D(t0, s0), uv) * cb1.tint;
}
