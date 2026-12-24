// DX12: where the rain gathers around the eye. GROUND: how high the land lies that it falls on, by rays from above, and as much water on it as
// there can be. Then it sinks, step by step: it lies no higher than beside it, unless the ground does. So it stands level in every hollow, up to
// the place where it runs out, and leaves the slopes.
#include "r5\bounce.h"

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const int2 here		= int2(id.xy);
#ifdef GROUND
	static const float ABOVE = 80, FAR_BELOW = -10000;
	const float2 place	= flood_corner + (here + 0.5) * FLOOD_STEP;
	RayQuery<RAY_FLAG_CULL_NON_OPAQUE> query;		// the crown of a tree holds no water
	query.TraceRayInline(scene, RAY_FLAG_NONE, LEVEL, get_ray(float3(place.x, eye.y + ABOVE, place.y), float3(0, -1, 0), 300));
	query.Proceed();
	const float ground	= query.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? eye.y + ABOVE - query.CommittedRayT() + get_grain(place) : FAR_BELOW;
	ground_out[here]	= ground;
	flood_out[here]		= ground + (any(here == 0) || any(here == FLOOD_SIZE - 1) ? 0 : FLOOD_DEPTH);
#else
	float lowest = flood_out[here];
	for (int y = -1; y <= 1; ++y)
		for (int x = -1; x <= 1; ++x)
			lowest	= min(lowest, flood_out[clamp(here + int2(x, y), 0, FLOOD_SIZE - 1)]);
	flood_out[here]		= max(ground_out[here], lowest);
#endif
}
