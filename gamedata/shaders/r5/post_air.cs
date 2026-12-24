// DX12: lays the light in the air over the frame, before anything else is done to it.
#include "r5\post.h"

static const float	WHITE	= 1.7 * 1.7;	// fWhiteIntensitySQR of tonemap() in common_functions.h
static const float	BRIGHTEST	= 8;		// a single pixel with more would shine on in the frames that follow

float3 from_screen(float3 y)
{
	const float3 a	= 1 - y;
	return WHITE * 0.5 * (sqrt(a * a + 4 * y / WHITE) - a);
}

float3 to_screen(float3 x)
{
	return x * (1 + x / WHITE) / (1 + x);
}

// Out of the nearest pixels of the small picture, those that look as far as this one: a leaf and the sky behind it are not in the
// same air.
float3 get_air(int2 pixel)
{
	float2 small;
	air.GetDimensions(small.x, small.y);
	const float3 p		= get_world(pixel, depth[pixel]);
	const float far		= min(length(p - eye), AIR_RANGE);
	const float2 at		= (pixel + 0.5) / size * small - 0.5;
	const int2 middle	= int2(round(at));
	float4 sum	= 0;
	for (int y = -1; y <= 1; ++y)
		for (int x = -1; x <= 1; ++x)
		{
			const int2 other	= middle + int2(x, y);
			const float2 away	= other - at;
			const float4 near	= air[clamp(other, 0, int2(small) - 1)];
			const float unlike	= abs(near.a - far) / (0.1 * far + 0.1);
			sum	+= float4(near.rgb, 1) * exp(-1.5 * dot(away, away)) / (0.05 + unlike * unlike);
		}
	return sum.rgb / sum.w;
}

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= uint2(size)))
		return;
	// the shifted viewport leaves the last column and the last row empty
	const uint2 from	= is_smooth ? min(id.xy, uint2(size) - 2) : id.xy;
	float3 color	= min(drawn[from].rgb, BRIGHTEST);
	if (has_air)
		color	= to_screen(from_screen(color) + get_air(from) * exposure[uint2(0, 0)]);
	rough_out[id.xy]	= float4(color, 1);
	history_distance_out[id.xy]	= length(get_world(id.xy, depth[id.xy]) - eye);
}
