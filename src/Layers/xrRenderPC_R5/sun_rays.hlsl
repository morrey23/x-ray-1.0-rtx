// DX12: rays to the sun from every pixel of the frame, each to its own place on the disc of the sun.
#include "rays.hlsli"

static const uint	RAYS	= 8;

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const float2 size	= get_size();
	if (any(id.xy >= uint2(size)))
		return;
	if (depth[id.xy] >= 1)	// sky
	{
		raw_out[id.xy]	= 0;
		return;
	}

	const float3 p		= get_position(id.xy, size);
	const float distance	= length(eye - p);

	// step off the surface, the further the more: the depth gets coarser with distance
	RayDesc ray;
	ray.Origin		= p + get_normal(p, id.xy, size) * (0.01 + distance * 0.0005);
	ray.TMin		= 0.001;
	ray.TMax		= ray_length;

	const float3 side	= normalize(cross(to_sun, abs(to_sun.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
	const float3 up		= cross(side, to_sun);
	const float turn	= get_noise(id.xy) * 6.2831853;
	const uint rays		= sun_size > 0 ? RAYS : 1;

	float hidden = 0, blocker = 0;
	for (uint i = 0; i < rays; ++i)
	{
		// a spiral covers the disc evenly
		const float radius	= sun_size * sqrt((i + 0.5) / rays);
		float2 on_disc;
		sincos(i * 2.3999632 + turn, on_disc.y, on_disc.x);
		ray.Direction	= normalize(to_sun + (side * on_disc.x + up * on_disc.y) * radius);

		RayQuery<RAY_FLAG_FORCE_OPAQUE> query;
		query.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, ray);
		query.Proceed();
		if (query.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
		{
			hidden		+= 1;
			blocker		+= query.CommittedRayT();
		}
	}
	raw_out[id.xy]	= float2(hidden / rays, hidden > 0 ? blocker / hidden : 0);
}
