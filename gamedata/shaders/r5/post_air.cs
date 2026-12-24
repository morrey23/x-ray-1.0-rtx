// DX12: lays the light in the air over the frame, before anything else is done to it.
#include "r5\post.h"

static const float	WHITE	= 1.7 * 1.7;	// fWhiteIntensitySQR of tonemap() in common_functions.h

float3 from_screen(float3 y)
{
	const float3 a	= 1 - y;
	return WHITE * 0.5 * (sqrt(a * a + 4 * y / WHITE) - a);
}

float3 to_screen(float3 x)
{
	return x * (1 + x / WHITE) / (1 + x);
}

// Out of the four nearest pixels of the small picture, those that look as far as this one.
float3 get_air(int2 pixel)
{
	float2 small;
	air.GetDimensions(small.x, small.y);
	const float3 p		= get_world(pixel, depth[pixel]);
	const float far		= min(length(p - eye), AIR_RANGE);
	const float2 at		= (pixel + 0.5) / size * small - 0.5;
	const int2 first	= int2(floor(at));
	const float2 f		= at - first;
	float4 sum	= 0;
	for (uint i = 0; i < 4; ++i)
	{
		const int2 corner	= int2(i & 1, i >> 1);
		const float4 near	= air[clamp(first + corner, 0, int2(small) - 1)];
		const float2 part	= lerp(1 - f, f, corner);
		sum	+= float4(near.rgb, 1) * (part.x * part.y + 0.001) * (0.001 + saturate(1.1 - abs(near.a - far) / (0.1 * far + 0.1)));
	}
	return sum.rgb / sum.w;
}

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= uint2(size)))
		return;
	float3 color	= drawn[id.xy].rgb;
	if (has_air)
		color	= to_screen(from_screen(color) + get_air(id.xy) * exposure[uint2(0, 0)]);
	rough_out[id.xy]	= float4(color, 1);
}
