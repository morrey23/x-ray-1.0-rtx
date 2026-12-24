// DX12: the light in the air. On the way from the eye to what it sees a few places are taken, and rays ask there for the sun and for
// one of the lamps: where they shine, the haze glows. One pixel for sixteen of the frame, air_gather makes a calm picture of them.
#include "r5\found.h"

static const uint	STEPS	= 4;
static const float	LAMPS	= 0.45;	// they shine where the eye is used to the dark, and would drown all in their fog

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= extent))
		return;
	const float2 size	= get_size();
	const int2 pixel	= get_air_pixel(id.xy, size);
	const float3 p		= get_position(pixel, size);
	const float3 way	= normalize(p - eye);
	const float far		= get_air_way(p, depth[pixel]);
	seed				= uint3(id.xy, frame);

	float3 light		= 0;
	const float start	= frac(get_noise(id.xy) + frame % 64 * 0.61803399);
	for (uint i = 0; i < STEPS; ++i)
	{
		const float t		= far * (i + start) / STEPS;
		const float3 at		= eye + way * t;
		const float left	= exp(-haze * t);	// comes through to the eye
		if (any(sun_color > 0) && !is_hidden(at, to_sun, FAR))
			light	+= sun_color * get_phase(dot(way, to_sun)) * left * get_clear(at, to_sun, FAR);

		light	+= get_lamps(at, 0, way) * left * LAMPS;
	}
	air_out[id.xy]	= float4(light * 0.25 * haze * far / STEPS, far);
}
