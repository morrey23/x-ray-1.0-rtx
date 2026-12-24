// DX12: the lamps, all of them at once. Their light on a pixel is summed up as if nothing stood in the way, that needs no ray and has
// no grain. Then one ray asks for one of them, the more it brings, the more often, whether it is hidden: so comes the share of the
// sum that is really there. lamp_gather and lamp_filter calm it.
#include "r5\found.h"
#include "r5\surface.h"

static const float	HOUSING	= 0.1;	// what is nearer to the lamp than this casts no shadow, as with its shadow map: SMAP_near_plane

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const float2 size	= get_size();
	if (any(id.xy >= uint2(size)))
		return;
	lamp_sum_out[id.xy]		= 0;
	lamp_share_out[id.xy]	= 1;
	if (depth[id.xy] >= 1)	// sky
		return;
	const float3 p			= get_position(id.xy, size);
	const float3 flat		= get_normal(p, id.xy, size);
	const float3 look		= normalize(p - eye);
	const float4 surface	= surface_in[id.xy];
	const float3 normal		= normalize(surface.xyz);
	float hemi, material;
	unpack(position_in[id.xy].w, hemi, material);
	seed					= uint3(id.xy, frame);

	float random	= get_random().x;
	float4 all		= 0;	// the light, and what of it shines
	float3 chosen	= 0;
	float3 place	= 0;
	float radius	= 0;
	float its		= 0;
	float sum		= 0;
	for (uint i = 0; i < lamp_count; ++i)
	{
		const float3 path	= lamps[i].position - p;
		const float squared	= dot(path, path);
		if (squared >= lamps[i].range * lamps[i].range || dot(path, flat) <= 0)
			continue;
		const float3 side	= path / sqrt(max(squared, 0.0001));
		const float3 beam	= get_beam(lamps[i], side, squared);
		if (!any(beam > 0))
			continue;
		const float half_way	= dot(normal, normalize(side - look));
		float2 answer	= get_answer(material, dot(normal, side), half_way);
		if (material > 0.75)	// the metal of the game shines in rings, and what is wet is metal to it: many lamps would make a zebra of them
			answer.y	= pow(saturate(half_way), 40) * saturate(dot(normal, side) * 8);
		const float mean	= dot(beam, 0.3333);
		const float4 light	= float4(beam * answer.x, gloss_factor * (mean < 1 ? pow(mean, 0.6667) : mean) * answer.y);	// u_diffuse2s
		const float weight	= dot(light.rgb, 0.3333) + light.a * surface.w + 0.00001;
		all	+= light;
		sum	+= weight;
		const float share	= weight / sum;
		if (random < share)
		{
			chosen	= light.rgb;
			place	= lamps[i].position;
			radius	= lamps[i].pattern == NO_PATTERN ? lamps[i].right.x : source_size;
			its		= weight;
			random	/= share;
		}
		else
			random	= (random - share) / (1 - share);
	}
	lamp_sum_out[id.xy]	= all;
	if (sum <= 0)
		return;

	const float3 around	= get_way(normalize(p - place));		// on the side of the lamp that looks here
	const float3 to		= place + around * radius - p;
	const float far		= length(to);
	const bool hidden	= far > HOUSING && is_hidden(get_origin(p, flat), to / far, far - HOUSING);
	lamp_share_out[id.xy]	= hidden ? 0 : float4(min(chosen / max(all.rgb, 0.00001) * sum / its, 4), 1);
}
