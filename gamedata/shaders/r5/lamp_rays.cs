// DX12: the lamps, all of them at once. Their light on a pixel is summed up as if nothing stood in the way, that needs no ray and has
// no grain. Then one ray asks for one of them, the more it brings, the more often, whether it is hidden: so comes the share of the
// sum that is really there. lamp_gather and lamp_filter calm it.
#include "r5\found.h"
#include "r5\surface.h"

static const float	HOUSING	= 0.1;	// what is nearer to the lamp than this casts no shadow, as with its shadow map: SMAP_near_plane
static const uint	RAYS_NEW	= 4;	// where nothing is known yet

// What a lamp brings to the surface if nothing is before it, and what of that shines.
float4 get_lamp_light(lamp l, float3 path, float squared, float3 normal, float3 look, stuff s)
{
	const float3 side	= path / sqrt(max(squared, 0.0001));
	const float3 beam	= get_bright(get_beam(l, side, squared));
	const float wide	= (l.pattern == NO_PATTERN ? l.right.x : source_size) / sqrt(max(squared, 0.01));
	return float4(beam * pow(saturate(dot(normal, side)), s.falloff * 2), dot(beam, 0.3333) * get_shine(s, normal, look, side, wide));
}

float get_weight(float4 light, stuff s)
{
	return dot(light.rgb, 0.3333) + light.a * dot(s.front, 0.3333) + 0.00001;
}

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
	float hemi;
	uint kind;
	unpack(position_in[id.xy].w, hemi, kind);
	stuff s					= get_stuff(kind, albedo[id.xy]);
	s.rough					= surface.w % 2;	// without the mark of what is polished
	s.rough					= lerp(s.rough, min(s.rough, 0.5), wetness * saturate(hemi * 2));		// the rain falls where the sky shines
	seed					= uint3(id.xy, frame);

	int2 before;
	const uint rays	= was_seen(id.xy, p, size, before) && lamp_history[before].a >= RAYS_NEW ? 1 : RAYS_NEW;
	float4 random	= float4(get_random(), get_random());	// for each ray the lamp is chosen anew
	uint4 chosen	= 0;
	float4 all		= 0;	// the light, and what of it shines
	float sum		= 0;
	for (uint i = 0; i < lamp_count; ++i)
	{
		const float3 path	= lamps[i].position - p;
		const float squared	= dot(path, path);
		if (squared >= lamps[i].range * lamps[i].range || dot(path, flat) <= 0)
			continue;
		const float4 light	= get_lamp_light(lamps[i], path, squared, normal, look, s);
		if (!any(light > 0))
			continue;
		const float weight	= get_weight(light, s);
		all	+= light;
		sum	+= weight;
		const float share	= weight / sum;
		const bool4 taken	= random < share;
		chosen	= select(taken, i, chosen);
		random	= select(taken, random / share, (random - share) / max(1 - share, 0.00001));
	}
	lamp_sum_out[id.xy]	= all;
	if (sum <= 0)
		return;

	const float3 origin	= get_origin(p, flat);
	float3 share	= 0;
	for (uint k = 0; k < rays; ++k)
	{
		const lamp l		= lamps[chosen[k]];
		const float3 around	= get_way(normalize(p - l.position));		// on the side of the lamp that looks here
		const float3 to		= l.position + around * (l.pattern == NO_PATTERN ? l.right.x : source_size) - p;
		const float far		= length(to);
		if (far > HOUSING && is_hidden(origin, to / far, far - HOUSING, REST | GRASS))
			continue;
		const float3 path	= l.position - p;
		const float4 light	= get_lamp_light(l, path, dot(path, path), normal, look, s);
		share	+= min(light.rgb / max(all.rgb, 0.00001) * sum / get_weight(light, s), 4) * get_clear(p, normalize(path), length(path));
	}
	lamp_share_out[id.xy]	= float4(share / rays, 1);
}
