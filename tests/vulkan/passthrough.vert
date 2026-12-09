// tests/vulkan/passthrough.vert: the vertex shader tests/vulkan/shader_runner.cpp draws pixel shaders with. One triangle
// covering the target; every pixel shader input register gets the case's constant value; the position has w = 2, so a
// pixel shader that reads its position sees (x + .5, y + .5, .5, 2): w, not 1 / w.
#version 450
layout(set = 2, binding = 0) uniform Inputs { vec4 value[16]; } inputs;
layout(location = 0) out vec4 v0;
layout(location = 1) out vec4 v1;
layout(location = 2) out vec4 v2;
layout(location = 3) out vec4 v3;
layout(location = 4) out vec4 v4;
layout(location = 5) out vec4 v5;
layout(location = 6) out vec4 v6;
layout(location = 7) out vec4 v7;
layout(location = 8) out vec4 v8;
layout(location = 9) out vec4 v9;
layout(location = 10) out vec4 v10;
layout(location = 11) out vec4 v11;
layout(location = 12) out vec4 v12;
layout(location = 13) out vec4 v13;
layout(location = 14) out vec4 v14;
layout(location = 15) out vec4 v15;
void main()
{
	vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
	gl_Position = vec4((corner * 2.0 - 1.0) * 2.0, 1.0, 2.0);
	v0 = inputs.value[0]; v1 = inputs.value[1]; v2 = inputs.value[2]; v3 = inputs.value[3];
	v4 = inputs.value[4]; v5 = inputs.value[5]; v6 = inputs.value[6]; v7 = inputs.value[7];
	v8 = inputs.value[8]; v9 = inputs.value[9]; v10 = inputs.value[10]; v11 = inputs.value[11];
	v12 = inputs.value[12]; v13 = inputs.value[13]; v14 = inputs.value[14]; v15 = inputs.value[15];
}
