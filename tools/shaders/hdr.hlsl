// tools/shaders/hdr.hlsl: the HDR picture's own shaders (P0194, docs/hdr.md), for every renderer.
// Compiled into enhanced/include/enhanced/hdr_dxbc.h by tools/shaders/compile_d3d12.py.
//
// The scene's targets hold sqrt(light / 4): light up to four times the display's white. The game's last pass over the
// scene (bloom_apply, bloom_apply_hq) adds the bloom, takes the square root, squeezes everything past 0.75 in under 1,
// and grades the result through the map's lookup table. apply_ps and apply_hq_ps are those two with the squeeze taken
// back after the grading, so what was brighter than white stays so. Below 0.75 they give the game's own colours.
// present_ps then turns the finished frame (scene and HUD, still square roots) into the HDR10 signal.

Texture2D<float4> scene : register(t0);
Texture2D<float4> bloom : register(t1);
Texture2D<float4> grading : register(t2);
SamplerState bloomSampler : register(s0);
SamplerState gradingSampler : register(s1);
SamplerState sceneSampler : register(s2);

cbuffer Constants : register(b0)
{
	// present_ps and sdr_ps: white in nits, the display's peak in nits, what the brightness setting adds
	float4 display : packoffset(c0);
	// apply_hq_ps: the bloom's size and its inverse, where the game's shader has it
	float4 bloomSize : packoffset(c120);
};

float3 Grade(float3 color)
{
	const float slice = color.b * 31.0;
	const float2 at = float2(color.r * 31.0 + 0.5 + floor(slice) * 32.0, color.g * 0.96875 + 0.015625);
	const float3 low = grading.Sample(gradingSampler, float2(at.x / 1024.0, at.y)).rgb;
	const float3 high = grading.Sample(gradingSampler, float2((at.x + 32.0) / 1024.0, at.y)).rgb;
	return lerp(low, high, frac(slice));
}

float4 Apply(float3 stored, float3 glow)
{
	const float3 color = sqrt(stored * stored * 4.0 + glow);
	const float3 squeezed = color > 0.75 ? 1.0 - 0.25 * exp2(color * -5.77078009 + 4.32808495) : color;
	const float3 graded = Grade(squeezed);
	// the alpha is the brightness FXAA looks for edges in: the game's own
	return float4(color > 0.75 ? graded * (color / squeezed) : graded, dot(graded, float3(0.299, 0.587, 0.114)));
}

float4 apply_ps(float4 position : SV_Position, float2 at : TEXCOORD0) : SV_Target
{
	return Apply(scene.Sample(sceneSampler, at).rgb, bloom.Sample(bloomSampler, at).rgb);
}

// The bloom by a cubic B-spline from four bilinear reads, as bloom_apply_hq
float4 apply_hq_ps(float4 position : SV_Position, float2 at : TEXCOORD0) : SV_Target
{
	const float2 texel = at * bloomSize.xy - 0.5;
	const float2 corner = floor(texel);
	const float2 f = texel - corner, f2 = f * f, f3 = f2 * f;
	const float2 w1 = 0.5 * f3 - f2 + 2.0 / 3.0, w3 = f3 / 6.0;
	const float2 high = -f3 / 3.0 + 0.5 * f2 + 0.5 * f + 1.0 / 6.0, low = 1.0 - high;
	const float2 a = (corner - 0.5 + w1 / low) * bloomSize.zw, b = (corner + 1.5 + w3 / high) * bloomSize.zw;
	const float3 left = bloom.Sample(bloomSampler, a).rgb * low.y + bloom.Sample(bloomSampler, float2(a.x, b.y)).rgb * high.y;
	const float3 right = bloom.Sample(bloomSampler, float2(b.x, a.y)).rgb * low.y + bloom.Sample(bloomSampler, b).rgb * high.y;
	return Apply(scene.Sample(sceneSampler, at).rgb, left * low.x + right * high.x);
}

// A triangle over the whole target
float4 screen_vs(uint id : SV_VertexID) : SV_Position
{
	return float4(id == 1 ? 3.0 : -1.0, id == 2 ? -3.0 : 1.0, 0.0, 1.0);
}

float4 present_ps(float4 position : SV_Position) : SV_Target
{
	// the light: the square, after the brightness setting's step, as the game's own ramp for the display has it
	const float3 value = clamp(scene.Load(int3(position.xy, 0)).rgb + display.z, 0.0, 60.0);
	float3 nits = value * value * display.x;
	// what the display can't show rolls off into its peak, from four fifths of it, the colour kept
	const float peak = display.y, knee = peak * 0.8, room = peak - knee;
	const float brightest = max(nits.r, max(nits.g, nits.b));
	if (brightest > knee)
		nits *= (peak - room * exp((knee - brightest) / room)) / brightest;
	// Rec. 709 to Rec. 2020 primaries, then SMPTE ST 2084
	const float3 wide = float3(dot(nits, float3(0.627404, 0.329283, 0.043313)), dot(nits, float3(0.069097, 0.919540, 0.011362)),
	                           dot(nits, float3(0.016391, 0.088013, 0.895595)));
	const float3 y = pow(wide / 10000.0, 0.1593017578125);
	const float3 signal = pow((0.8359375 + 18.8515625 * y) / (1.0 + 18.6875 * y), 78.84375);
	// half a step of noise, so slow gradients don't show the signal's 1024 steps
	const float noise = frac(52.9829189 * frac(dot(position.xy, float2(0.06711056, 0.00583715)))) - 0.5;
	return float4(signal + noise / 1023.0, 1.0);
}

// The frame as an ordinary display would have it, for screenshots
float4 sdr_ps(float4 position : SV_Position) : SV_Target
{
	return float4(saturate(scene.Load(int3(position.xy, 0)).rgb), 1.0);
}
