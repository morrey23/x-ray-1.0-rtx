// DX12: takes the grain out of the shadow. Two passes, across the penumbra and no wider, never over the edge of a surface.
#include "rays.hlsli"

#ifdef SECOND_PASS
#	define source	smooth
#else
#	define source	raw
#endif

static const float	MAX_RADIUS	= 24;	// pixels

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const float2 size	= get_size();
	if (any(id.xy >= uint2(size)))
		return;
	const float2 centre	= source[id.xy];
	float2 result		= centre;

	if (sun_size > 0 && depth[id.xy] < 1)
	{
		const float3 p		= get_position(id.xy, size);
		const float3 normal	= get_normal(p, id.xy, size);
		const float pixel	= pixel_size * length(eye - p);

		// how far the blockers around are: a lit pixel beside the shadow knows nothing of its own
		float blocker = centre.y, found = centre.y > 0;
		for (uint i = 0; i < 8; ++i)
		{
			float2 way;
			sincos(i * 0.7853982, way.y, way.x);
			const float near	= source[clamp(int2(id.xy + way * (i & 1 ? MAX_RADIUS * 0.75 : MAX_RADIUS * 0.3)), 0, int2(size) - 1)].y;
			blocker		+= near;
			found		+= near > 0;
		}

		if (found > 0)
		{
			// half of the penumbra, in the world and in pixels
			const float width	= sun_size * blocker / found;
			const float radius	= clamp(width / pixel, 1, MAX_RADIUS);
#ifdef SECOND_PASS
			const float step	= max(radius / 6, 1);
#else
			const float step	= max(radius / 2, 1);
#endif
			// what lies off the plane of this pixel by more than this is another surface
			const float thickness	= 0.02 + pixel * step;

			float weight = 1;
			for (int y = -2; y <= 2; ++y)
				for (int x = -2; x <= 2; ++x)
				{
					if (!x && !y)
						continue;
					const int2 other	= int2(round(id.xy + float2(x, y) * step));
					if (any(other < 0) || any(other >= int2(size)))
						continue;
					// by the distance in the world: on the ground seen aslant a pixel upwards is many times further than one sideways
					const float3 way	= get_position(other, size) - p;
					const float off		= abs(dot(way, normal)) / thickness;
					const float w		= exp(-2 * dot(way, way) / (width * width)) * saturate(1 - off);
					result		+= source[other] * w;
					weight		+= w;
				}
			result		/= weight;
		}
	}

#ifdef SECOND_PASS
	shadow_out[id.xy]	= result.x;
#else
	smooth_out[id.xy]	= float2(result.x, centre.y);
#endif
}
