// DX12: rays to the sun from every pixel of the frame, each to its own place on the disc of the sun.
#include "rays.hlsli"

static const uint	RAYS	= 8;

float2 get_uv(uint index, float scale)
{
	const int packed	= int(uvs[index]);
	return float2(packed << 16 >> 16, packed >> 16) * scale;
}

// The shadow map cuts the leaves out by the same rule: def_aref in common_defines.h.
bool is_hole(uint mesh, uint triangle_index, float2 place)
{
	const cutout c	= cutouts[mesh];
	const uint first	= c.first_uv + triangle_index * 3;
	const float2 uv	= get_uv(first, c.uv_scale) * (1 - place.x - place.y) + get_uv(first + 1, c.uv_scale) * place.x + get_uv(first + 2, c.uv_scale) * place.y;
	return alphas[NonUniformResourceIndex(c.texture)].SampleLevel(linear_wrap, uv, 0) < 200.0 / 255.0;
}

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

	float hidden = 0, blocker = 0, traced = 0;
	for (uint n = 0; n < rays; ++n)
	{
		// most pixels are all in the light or all in the shade: when half of the rays agree, the rest are not needed
		if (n == RAYS / 2 && (hidden == 0 || hidden == n))
			break;
		++traced;

		// a spiral covers the disc evenly, and its first half taken over one does too
		const uint i		= n * 5 % RAYS;
		const float radius	= sun_size * sqrt((i + 0.5) / rays);
		float2 on_disc;
		sincos(i * 2.3999632 + turn, on_disc.y, on_disc.x);
		ray.Direction	= normalize(to_sun + (side * on_disc.x + up * on_disc.y) * radius);

		RayQuery<RAY_FLAG_NONE> query;
		query.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, ray);
		while (query.Proceed())
			if (!is_hole(query.CandidateInstanceID() + query.CandidateGeometryIndex(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics()))
				query.CommitNonOpaqueTriangleHit();
		if (query.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
		{
			hidden		+= 1;
			blocker		+= query.CommittedRayT();
		}
	}
	raw_out[id.xy]	= float2(hidden / traced, hidden > 0 ? blocker / hidden : 0);
}
