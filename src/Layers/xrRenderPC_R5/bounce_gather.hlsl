// DX12: adds what the rays found in this frame to what they found before at the same place in the world.
#include "bounce.hlsli"

static const float	FRAMES	= 32;	// of memory

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= extent))
		return;
	const int2 pixel	= get_pixel(id.xy);
	float4 result		= bounce_a[id.xy];
	float distance		= 0;
	if (depth[pixel] < 1)
	{
		const float3 p		= get_position(pixel, get_size());
		distance			= length(p - eye);
		const float expected	= length(p - eye_previous);
		const float4 screen	= mul(m_previous, float4(p, 1));
		const float2 place	= (screen.xy / screen.w * float2(0.5, -0.5) + 0.5) * extent - 0.25;	// get_pixel takes the first of two
		const int2 corner	= int2(floor(place));
		const float2 part	= place - corner;
		float4 before = 0;
		float weight = 0;
		for (int i = 0; i < 4 && !is_fresh && screen.w > 0; ++i)
		{
			const int2 step		= int2(i & 1, i >> 1);
			const int2 other	= corner + step;
			if (any(other < 0) || any(other >= int2(extent)))
				continue;
			// another distance means that something else was seen there
			if (abs(history_distance[other] - expected) > 0.03 + expected * 0.02)
				continue;
			const float2 near	= select(step == 1, part, 1 - part);
			const float w		= near.x * near.y + 0.001;
			before	+= history[other] * w;
			weight	+= w;
		}
		if (weight > 0)
		{
			before			/= weight;
			const float count	= min(before.a + 1, FRAMES);
			result			= float4(lerp(before.rgb, result.rgb, 1 / count), count);
		}
	}
	history_out[id.xy]	= result;
	history_distance_out[id.xy]	= distance;
	bounce_b_out[id.xy]	= result;
}
