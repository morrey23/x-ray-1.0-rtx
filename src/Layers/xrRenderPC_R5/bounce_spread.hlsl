// DX12: from every second pixel to all of them, each takes from those around that lie on its surface.
#include "bounce.hlsli"

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const float2 size	= get_size();
	if (any(id.xy >= uint2(size)))
		return;
	if (depth[id.xy] >= 1)
	{
		bounce_out[id.xy]	= float4(0, 0, 0, 1);
		return;
	}
	const float3 p		= get_position(id.xy, size);
	const float3 normal	= get_normal(p, id.xy, size);
	const float thickness	= 0.03 + pixel_size * length(eye - p) * 2;
	const bool rough	= is_rough(p, normal, id.xy, size);

	float3 sum = 0;
	float weight = 0;
	const int2 middle	= int2(id.xy) / 2;
	for (int y = -1; y <= 1; ++y)
		for (int x = -1; x <= 1; ++x)
		{
			const int2 other	= middle + int2(x, y);
			if (any(other < 0) || any(other >= int2(extent)) || depth[get_pixel(other)] >= 1)
				continue;
			const float2 way	= float2(get_pixel(other) - int2(id.xy));
			const float w	= exp(-0.35 * dot(way, way)) * (get_likeness(get_position(get_pixel(other), size) - p, normal, rough, thickness) + 0.0001);
			sum		+= bounce_b[other].rgb * w;
			weight	+= w;
		}
	bounce_out[id.xy]	= float4(weight > 0 ? sum / weight : 0, 1);
}
