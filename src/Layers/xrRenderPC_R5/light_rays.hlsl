// DX12: rays to a lamp from the part of the frame that it may light, each to its own place on the lamp.
// As with the sun: first one from every pixel, then (MORE) the others at the edges.
#include "rays.hlsli"

static const float	HOUSING	= 0.1;	// what is nearer to the lamp than this casts no shadow, as with its shadow map: SMAP_near_plane

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= extent))
		return;
	const uint2 pixel	= corner + id.xy;
#ifdef MORE
	const float2 known	= between_a[pixel];
	between_b_out[pixel]	= known;
	float width;
	if (source_size <= 0 || depth[pixel] >= 1 || !is_edge(between_a, pixel, width))
		return;
	float hidden = known.x, penumbra = known.y, traced = 1;
	const uint rays		= RAYS;
#else
	between_a_out[pixel]	= 0;
	if (depth[pixel] >= 1)	// sky
		return;
	float hidden = 0, penumbra = 0, traced = 0;
	const uint rays		= 1;
#endif

	const float2 size	= get_size();
	const float3 p		= get_position(pixel, size);
	float3 way			= source - p;
	const float distance	= length(way);
	way					/= distance;
	if (distance >= range || dot(way, axis) > -cone)
		return;

	const float3 normal	= get_normal(p, pixel, size);
	if (dot(way, normal) <= 0)	// its back is turned to the lamp
	{
#ifndef MORE
		between_a_out[pixel]	= float2(1, 0);
#endif
		return;
	}
	const float3 origin	= get_origin(p, normal);
	const float turn	= get_noise(pixel) * 6.2831853;
	const uint start	= uint(get_noise(pixel.yx + 17) * RAYS);
	for (uint n = uint(traced); n < rays; ++n)
	{
		// when half of the rays agree, the rest are not needed
		if (n == RAYS / 2 && (hidden == 0 || hidden == n))
			break;
		const float3 to	= source + get_place(start + n, turn, way) * source_size - origin;
		const float far	= length(to);
		const float hit	= far > HOUSING ? trace(origin, to / far, far - HOUSING) : 0;
		++traced;
		hidden		+= hit > 0;
		penumbra	+= source_size * hit / (far - hit);
	}

	const float2 result	= float2(hidden / traced, hidden > 0 ? penumbra / hidden : 0);
#ifdef MORE
	between_b_out[pixel]	= result;
#else
	between_a_out[pixel]	= result;
#endif
}
