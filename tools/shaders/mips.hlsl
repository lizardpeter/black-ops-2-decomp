// tools/shaders/mips.hlsl: one mip of a texture from the one before it, which Direct3D 11 does itself (GenerateMips) and
// Direct3D 12 leaves to the program (enhanced/gfx_dx12/dx_pass.cpp). A triangle over the smaller mip, each pixel the
// larger one filtered at its middle: the 2x2 box for even sizes, as Direct3D 11's drivers do it.
// Compiled into enhanced/include/enhanced/gfx_dx12/mips_dxbc.h by tools/shaders/compile_d3d12.py.
Texture2D source : register(t0);
SamplerState filtered : register(s0);

void vs_main(uint id : SV_VertexID, out float4 position : SV_Position, out float2 at : TEXCOORD0)
{
	at = float2(id == 1 ? 2.0 : 0.0, id == 2 ? 2.0 : 0.0);
	position = float4(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0, 0.0, 1.0);
}

float4 ps_main(float4 position : SV_Position, float2 at : TEXCOORD0) : SV_Target
{
	return source.Sample(filtered, at);
}
