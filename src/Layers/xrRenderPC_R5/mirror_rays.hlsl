// DX12: what is seen in a surface that shines. One ray from every such pixel to where the eye looks after the reflection.
#include "found.hlsli"

static const float	SHINES_FROM	= 0.12;	// gloss: below the surface is dull and keeps the reflection of the sky from its shader
static const float	SHINES_ALL	= 0.25;	// above all that is seen in it comes from the rays
static const float	BRIGHTEST	= 6;

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const float2 size	= get_size();
	if (any(id.xy >= uint2(size)))
		return;
	mirror_out[id.xy]	= 0;
	const float4 surface	= surface_in[id.xy];
	const float share	= saturate((surface.w - SHINES_FROM) / (SHINES_ALL - SHINES_FROM));
	if (depth[id.xy] >= 1 || share <= 0)
		return;
	seed				= uint3(id.xy, frame);

	const float3 p		= get_position(id.xy, size);
	const float3 flat	= get_normal(p, id.xy, size);
	const float3 bumpy	= normalize(surface.xyz);
	const float3 look	= normalize(p - eye);
	// the duller the surface, the wider the rays spread
	const float spread	= 0.12 * saturate(1 - surface.w * 1.5);
	float3 way			= normalize(reflect(look, bumpy) + (get_way(bumpy) - bumpy) * spread);
	const float inside	= dot(way, flat);
	if (inside < 0.02)	// a bump must not send the ray into the surface
		way				= normalize(way + flat * (0.02 - inside));

	float3 light;
	place first, second;
	if (find(get_origin(p, flat), way, 0, first))
	{
		const float distance	= length(first.position - p);
		float3 around;
		if (!recall(first.position, around))
		{
			const float3 further	= get_way(first.normal);
			around	= find(first.position, further, 4, second) ? 0 : get_sky(further);
		}
		light	= (get_light(first) + around + ambient) * first.albedo;
		light	= lerp(light, fog, saturate((distance - fog_near) / (fog_far - fog_near)));
	}
	else
		light	= get_sky(way);
	mirror_out[id.xy]	= float4(min(light, BRIGHTEST), share);
}
