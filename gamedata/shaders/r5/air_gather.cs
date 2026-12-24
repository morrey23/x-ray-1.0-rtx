// DX12: the light in the air of this frame, smoothed with what is as far away beside it, joins that of the last frames.
#include "r5\bounce.h"

static const float	NEW	= 0.08;	// share of this frame

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= extent))
		return;
	const float far	= air[id.xy].a;
	float3 result	= 0;
	float weight	= 0;
	for (int y = -2; y <= 2; ++y)
		for (int x = -2; x <= 2; ++x)
		{
			const int2 other	= int2(id.xy) + int2(x, y);
			if (any(other < 0) || any(other >= int2(extent)))
				continue;
			const float4 near	= air[other];
			const float w		= exp(-0.4 * (x * x + y * y)) * saturate(1.1 - abs(near.a - far) / (0.1 * far + 0.1));
			result	+= near.rgb * w;
			weight	+= w;
		}
	result	/= weight;

	// most of it hangs somewhere on the way, so it moves on the screen as the middle of the way does
	const float2 size	= get_size();
	const float3 way	= normalize(get_position(get_air_pixel(id.xy, size), size) - eye);
	const float4 screen	= mul(m_previous, float4(eye + way * far * 0.5, 1));
	const float2 place	= screen.xy / screen.w * float2(0.5, -0.5) + 0.5;
	if (!is_fresh && screen.w > 0 && all(place >= 0) && all(place < 1))
	{
		const float4 before	= air_history[int2(place * extent)];
		if (abs(before.a - far) < far * 0.15 + 0.2)
			result	= lerp(before.rgb, result, NEW);
	}
	air_history_out[id.xy]	= float4(result, far);
}
