// DX12: the light and the surfaces come together, then the fog, and behind it the sky. What combine_1.ps does for R4, with the light from around and the
// reflections of the rays, and without anything that shines by itself.
#include "r5\found.h"
#include "r5\surface.h"
#include "r5\tone.h"

static const float	HDR		= 9;			// def_hdr in common_defines.h
static const uint	LAMPS	= 1;			// in layer: the rays have done them, CRayTracer::Combine
static const uint	SUN		= 2;
static const uint	BOUNCE	= 4;

float3 get_small_sky(float3 way)
{
	const float3 color	= sky_color * lerp(get_sky_colour(sky.x, sky.z, way), get_sky_colour(sky.y, sky.w, way), sky_weight);
	return color * color;
}

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const float2 size	= get_size();
	if (any(id.xy >= uint2(size)))
		return;
	const float3 p			= get_position(id.xy, size);
	const float distance	= length(p - eye);
	const float3 look		= (p - eye) / distance;
	const float3 behind		= get_background(look) * exposure[uint2(0, 0)];
	if (depth[id.xy] >= 1)
	{
		frame_out[id.xy]	= float4(behind, 1);
		bright_out[id.xy]	= float4(behind / HDR, 1);
		return;
	}
	const float3 normal		= normalize(surface_in[id.xy].xyz);
	float4 colour			= albedo[id.xy];
	float hemi, material;
	unpack(position_in[id.xy].w, hemi, material);

	float4 lit				= get_bright(light_in[id.xy]);
	if (layer & LAMPS)
		lit	+= lamp_sum[id.xy] * float4(lamp_share[id.xy].rgb, dot(lamp_share[id.xy].rgb, 0.3333));
	if (layer & SUN)
		lit	+= get_bright(float4(sun_color, get_gloss(sun_color)) * get_answer(material, dot(normal, to_sun), dot(normal, normalize(to_sun - look))).xxxy)
			* (1 - sun_shadow[id.xy]) * get_sunshine(p);

	// what shines in the surface
	const float4 seen		= mirror_in[id.xy].a >= 4 ? 0 : mirror_in[id.xy];	// that is of a glass before it
	const float wet			= max(seen.a - 2, 0);
	const float puddle		= wet > 0 ? 0 : saturate(seen.a - 1);	// above 1 it is a puddle, not the surface itself
	const float is_mirror	= wet > 0 ? get_film(wet, colour.a) : puddle > 0 ? 0 : seen.a;
	colour.rgb				*= lerp(1, 0.5, wet);
	float3 back				= reflect(look, normal);
	const float half_way	= 0.5 + 0.5 * dot(back, look);
	const float2 answer		= get_answer(material, hemi, half_way);
	back.y					= back.y * 2 - 1;	// fake remapping of hmodel.h
	const float3 sky_light	= get_small_sky(normal) * answer.x + ambient;
	float3 around			= sky_light;
	float3 shine			= seen.rgb * get_answer(material, max(hemi, 0.8), half_way).y * is_mirror;
	float3 sheen			= 0;
	if (layer & BOUNCE)
	{
		// the gloss of a surface is made of the light that comes there, not of a sky that may be behind the wall
		const float4 bounce	= bounce_in[id.xy];
		around	= sqrt(bounce.rgb);
		sheen	= bounce.rgb * bounce.a * (0.04 + 2 * colour.a * colour.a) * (1 - is_mirror);
	}
	else
		shine	+= get_small_sky(back) * answer.y * (1 - is_mirror);
	float3 color	= colour.rgb * sqrt(lit.rgb + get_bright(around)) + max(colour.a, wet * 0.4) * sqrt(lit.a) + colour.a * shine;
	color			= sqrt(get_bright(color) + sheen);

	if (puddle > 0)
	{
		// the ground is darker under the water
		color	= lerp(color * lerp(1, 0.6, puddle), seen.rgb, get_reflected(-look.y, FRONT) * puddle);
	}
	else if (is_mirror > 0)
	{
		// tiles, paint and what is wet are a mirror for who looks along them, and hardly one from the front
		const float reflects	= get_reflected(dot(-look, normal), surface_in[id.xy].w >= 2 ? FRONT_GLAZED : FRONT);
		color	= sqrt(lerp(get_bright(color), get_bright(seen.rgb), reflects * reflects * is_mirror));
	}

	// into the fog, and with it into the sky
	const float far		= saturate((distance - fog_near) / (fog_far - fog_near));
	color				= lerp(color, get_fog(look), far) * exposure[uint2(0, 0)];
	frame_out[id.xy]	= float4(lerp(get_pressed(color), behind, far * far), far * far);
	bright_out[id.xy]	= float4(lerp(color / HDR, behind / HDR, far * far), far * far);
}
