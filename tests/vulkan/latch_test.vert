#version 450
// tests/vulkan/device_runner.cpp's late latch test: a quad in clip space read through the camera block, as the compiled
// shaders read the game's matrices (vk_latch.h, enhanced/gfx_vk/dxbc_spirv.cpp CameraRowTurned).
layout(location = 0) in vec2 position;
layout(set = 0, binding = 20, std140) uniform Camera { vec4 clip[4]; vec4 inverseClip[4]; } camera;
void main()
{
	const vec4 p = vec4(position, 0.5, 1.0);
	gl_Position = vec4(dot(p, camera.clip[0]), dot(p, camera.clip[1]), dot(p, camera.clip[2]), dot(p, camera.clip[3]));
}
