// DX12: what the rays of this frame have brought to the places of the world joins what is known of them: spots.h.
#include "r5\found.h"

static const float	RAYS_KEPT	= 64;	// of memory: after so many a lamp that went out is forgotten
static const uint	FORGOTTEN	= 300;	// frames: nobody asked for it, others need the line

[RootSignature(ROOT)]
[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const uint spot		= id.x * SPOT_SIZE;
	const uint2 head	= spots.Load2(spot);
	if (!head.x)
		return;
	if (frame - head.y > FORGOTTEN)
	{
		spots.Store4(spot, 0);
		spots.Store4(spot + 16, 0);
		spots.Store2(spot + 32, 0);
		return;
	}
	const uint4 sum		= spots.Load4(spot + 24);
	if (!sum.w)
		return;
	const float4 known	= asfloat(spots.Load4(spot + 8));
	const float count	= min(known.a + sum.w, max(RAYS_KEPT, sum.w));
	spots.Store4(spot + 8, asuint(float4(lerp(known.rgb, sum.rgb / (SPOT_UNIT * sum.w), sum.w / count), min(count, RAYS_KEPT))));
	spots.Store4(spot + 24, 0);
}
