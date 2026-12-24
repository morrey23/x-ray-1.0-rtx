// DX12: the light and the surfaces come together, then the fog. What combine_1.ps does for R4, with the light from around and the
// reflections of the rays, and without anything that shines by itself.
#include "r5\found.h"

static const float	HDR		= 9;			// def_hdr in common_defines.h
static const float	WHITE	= 1.7 * 1.7;	// fWhiteIntensitySQR of tonemap() in common_functions.h

// How a material answers to the light, as in the table $user$material: r4_rendertarget.cpp. x is the light on it, y its shine.
float2 get_answer(uint kind, float along, float half_way)
{
	const float s	= (half_way + 0.0001) * pow(along, 1 / 32.0);
	if (kind == 0)
		return float2(pow(along, 0.75), pow(s, 16) * 0.5);
	if (kind == 1)
		return float2(pow(along, 0.9), pow(s, 24));
	if (kind == 2)
		return float2(along, pow(s * 1.01, 128));
	const float a	= abs(1 - abs(0.05 * sin(33 * along) + along - s));
	const float b	= abs(1 - abs(0.05 * cos(33 * along * s) + along - s));
	const float c	= abs(1 - abs(along - s));
	return float2(along, pow(max(max(a, b), c), 24) * pow(along, 1 / 7.0));
}

float2 get_answer(float material, float along, float half_way)
{
	const float at	= clamp(material * 4 - 0.5, 0, 3);
	along		= saturate(along);
	half_way	= saturate(half_way);
	return saturate(lerp(get_answer(uint(at), along, half_way), get_answer(min(uint(at) + 1, 3), along, half_way), frac(at)));
}

// gbuf_unpack_hemi and gbuf_unpack_mtl in common_functions.h
void unpack(float both, out float hemi, out float material)
{
	const uint bits	= asuint(both);
	hemi		= ((bits >> 13) & 255) / 254.8;
	material	= (((bits >> 21) & 15) + (bits & 0x8000 ? 16 : 0)) / 31.0 * 1.333333333;
}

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
	if (any(id.xy >= uint2(size)) || depth[id.xy] >= 1)		// the sky is drawn already
		return;
	const float3 p			= get_position(id.xy, size);
	const float distance	= length(p - eye);
	const float3 look		= (p - eye) / distance;
	const float3 normal		= normalize(surface_in[id.xy].xyz);
	const float4 colour		= albedo[id.xy];
	const float4 lit		= light_in[id.xy];		// by the sun and the lamps; its shine
	float hemi, material;
	unpack(position_in[id.xy].w, hemi, material);

	// what shines in the surface
	const float4 seen		= mirror_in[id.xy];
	const float puddle		= saturate(seen.a - 1);	// above 1 it is a puddle, not the surface itself
	const float is_mirror	= puddle > 0 ? 0 : saturate(seen.a);
	float3 back				= reflect(look, normal);
	const float half_way	= 0.5 + 0.5 * dot(back, look);
	const float2 answer		= get_answer(material, hemi, half_way);
	back.y					= back.y * 2 - 1;	// fake remapping of hmodel.h
	const float3 sky_light	= get_small_sky(normal) * answer.x + ambient;
	float3 around			= sky_light;
	float3 shine			= lerp(get_small_sky(back) * answer.y, seen.rgb * get_answer(material, max(hemi, 0.8), half_way).y, is_mirror);
	const float4 found		= bounce_in[id.xy];
	if (found.a > 0)
	{
		// the gloss of a surface is made of the light that comes there, not of a sky that may be behind the wall
		shine	*= lerp(saturate(dot(found.rgb, 1) / max(dot(sky_light, 1), 0.001)), 1, is_mirror);
		around	= found.rgb;
	}
	float3 color	= colour.rgb * (lit.rgb + around) + colour.a * lit.a + shine * colour.a;

	if (puddle > 0)
	{
		// the ground is darker under the water, and the flatter one looks, the more it reflects: calc_fresnel in common_functions.h
		const float reflects	= pow(0.04 + 0.96 * pow(1 - saturate(-look.y), 5), 1 / 2.2);
		color	= lerp(color * lerp(1, 0.6, puddle), seen.rgb, reflects * puddle);
	}

	// into the fog, and with it into the sky that is there already
	const float far		= saturate((distance - fog_near) / (fog_far - fog_near));
	color				= lerp(color, fog, far) * exposure[uint2(0, 0)];
	frame_out[id.xy]	= float4(lerp(color * (1 + color / WHITE) / (1 + color), frame_out[id.xy].rgb, far * far), far * far);
	bright_out[id.xy]	= float4(lerp(color / HDR, bright_out[id.xy].rgb, far * far), far * far);
}
