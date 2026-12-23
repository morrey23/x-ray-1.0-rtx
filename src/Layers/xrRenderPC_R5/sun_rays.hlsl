// DX12: rays to the sun from every pixel of the frame, each to its own place on the disc of the sun.
// First one from every pixel. Then (MORE) the others, only where the first ones do not agree: there is the edge of a shadow.
#include "rays.hlsli"

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= extent))
		return;
	const uint2 pixel	= id.xy;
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
	const float3 origin	= get_origin(p, get_normal(p, pixel, size));
	const float turn	= get_noise(pixel) * 6.2831853;
	const uint start	= uint(get_noise(pixel.yx + 17) * RAYS);
	for (uint n = uint(traced); n < rays; ++n)
	{
		// when half of the rays agree, the rest are not needed
		if (n == RAYS / 2 && (hidden == 0 || hidden == n))
			break;
		const float hit	= trace(origin, normalize(source + get_place(start + n, turn, source) * source_size), range);
		++traced;
		hidden		+= hit > 0;
		penumbra	+= source_size * hit;
	}

	const float2 result	= float2(hidden / traced, hidden > 0 ? penumbra / hidden : 0);
#ifdef MORE
	between_b_out[pixel]	= result;
#else
	between_a_out[pixel]	= result;
#endif
}
