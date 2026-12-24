// DX12: the light in the air. On the way from the eye to what it sees a few places are taken, and rays ask there for the sun and for
// one of the lamps: where they shine, the haze glows. One pixel for sixteen of the frame, air_gather makes a calm picture of them.
#include "r5\found.h"

static const uint	STEPS	= 6;
static const float	LAMPS	= 5;	// near a lamp the haze is seen better than the one between the trees

// How much of the light goes on in this direction, 1 would be the same to all sides: haze throws most of it forward.
float get_phase(float cosine)
{
	const float g	= 0.5;
	return lerp(1, (1 - g * g) / pow(max(1 + g * g - 2 * g * cosine, 0.01), 1.5), 0.65);
}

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
			light	+= sun_color * get_phase(dot(way, to_sun)) * left;

		// one of the lamps, the brighter it is here, the more often; then it stands for all of them
		float3 chosen	= 0;
		float3 to		= 0;
		float sum		= 0;
		for (uint k = 0; k < lamp_count; ++k)
		{
			const lamp l	= lamps[k];
			const float3 path	= l.position - at;
			const float squared	= dot(path, path);
			const float3 side	= path / sqrt(max(squared, 0.0001));
			if (squared >= l.range * l.range || dot(-side, l.axis) < l.cone)
				continue;
			const float3 c	= l.color * (1 - squared / (l.range * l.range)) * get_phase(dot(way, side));
			const float w	= dot(c, 0.3333);
			sum	+= w;
			if (get_random().x * sum < w)
			{
				chosen	= c / max(w, 0.00001);
				to		= path;
			}
		}
		const float distance	= length(to);
		if (sum > 0 && (distance < 0.1 || !is_hidden(at, to / distance, distance - 0.1)))
			light	+= chosen * sum * LAMPS * left;
	}
	air_out[id.xy]	= float4(light * 0.25 * haze * far / STEPS, far);
}
