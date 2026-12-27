// DX12: the light and the surfaces come together, then the fog, and behind it the sky. What combine_1.ps does for R4, with the light from around and the
// reflections of the rays, and without anything that shines by itself.
#include "r5\found.h"
#include "r5\tone.h"
#include "r5\smoke.h"

static const uint	LAMPS	= 1;			// in layer: the rays have done them, CRayTracer::Combine
static const uint	SUN		= 2;
static const uint	BOUNCE	= 4;
static const uint	SMOKE	= 8;

float3 get_small_sky(float3 way)
{
	const float3 color	= sky_color * lerp(get_sky_colour(sky.x, sky.z, way), get_sky_colour(sky.y, sky.w, way), sky_weight);
	return color * color;
}

float get_ahead(int2 pixel)		// along the view
{
	const float ahead	= position_in[pixel].z;
	return ahead > 0 ? ahead : 1000;
}

// Lays the smoke over the picture. Its pixels are larger: of the twenty-five around those count that look as far, or it would hang round every edge. Fewer
// of them would leave the net of get_noise in it.
float3 get_smoked(float3 color, int2 pixel, float2 size)
{
	if (!(layer & SMOKE))
		return color;
	const float2 at		= float2(pixel - get_view_shift()) / VIEW;
	const int2 middle	= int2(round(at));
	const float ahead	= get_ahead(pixel);
	float4 sum		= 0;
	float weight	= 0;
	for (int y = -2; y <= 2; ++y)
		for (int x = -2; x <= 2; ++x)
		{
			const int2 other	= clamp(middle + int2(x, y), 0, int2(size) / int(VIEW) - 1);
			const float2 away	= other - at;
			const float unlike	= get_air_difference(ahead, get_ahead(get_view_pixel(other, size)));
			const float share	= exp(-dot(away, away) * 0.4) / (0.01 + unlike * unlike);
			sum		+= smoke_view[other] * share;
			weight	+= share;
		}
	sum	/= weight;
	return sum.a > 0.998 ? color : get_pressed(sqrt(pow(get_unpressed(color), 2) * sum.a + sum.rgb));
}

// The wind is seen on the land. On a grey day the clouds are thinner here and thicker there, and the light and the dark of them go over the hills. Leaves and
// grass show the gusts by themselves: where one passes they lie down and turn up their pale side. As CEffect_Wind::GetSpeed. hemi: under a roof there is nothing of it
float get_passing(float3 p, uint kind, float hemi)
{
	const float2 at		= p.xz - clouds_way;
	const float thin	= smoothstep(0.25, 0.7, get_hills(at / 38) * 0.65 + get_hills(at.yx / 15 + 9) * 0.35);
	const float gust	= get_hills(at / 30) * 0.65 + get_hills(at / 11 + float2(31, 0)) * 0.35;
	const float light	= lerp(1, lerp(0.5, 1.4, thin), dull) * (kind == LEAVES ? 1 + wind.z * 2.8 * (gust * gust - 0.2) : 1);
	return lerp(1, light, saturate(hemi * 2.5));
}

// A drop on a leaf is a small lens: the sky stands in it on its head, so it is light below, and somewhere on it is the sun. As brightness.
float3 get_drops(float3 p, float3 look, float distance, float3 around, float3 sunshine)
{
	static const float STEP	= 0.014;	// metres from one to the next
	static const float FAR_OFF	= 9;	// where they are too small to be seen
	const float3 at		= p / STEP;
	const float3 cell	= floor(at);
	seed				= uint3(int3(cell));
	const float2 first	= get_random();
	const float2 second	= get_random();
	if (second.y > 0.3 * dew)
		return 0;
	const float3 from	= (at - cell - 0.5 - (float3(first, second.x) - 0.5) * 0.4) / lerp(0.2, 0.42, first.x);
	const float away	= length(from);
	if (away >= 1)
		return 0;
	const float3 normal	= normalize(from - look * sqrt(1 - away * away));
	return (around * lerp(2.4, 0.2, saturate(normal.y * 0.7 + 0.5)) + sunshine * pow(saturate(dot(normal, normalize(to_sun - look))), 90) * 12) * saturate(2 - distance / FAR_OFF * 2);
}

// Under the earth nobody moves the air: motes of dust hang in it, and turn slowly, and flash where a lamp reaches them. Those near the eye, as brightness.
float3 get_motes(float2 place, float3 look, float far)
{
	static const float CELL	= 0.15;	// metres, there is one of them in each at most
	const float3 sinks	= float3(0.013, -0.009, 0.007) * time;
	float sum	= 0;
	for (uint i = 0; i < 14; ++i)
	{
		const float3 cell	= floor((eye + look * (0.3 + i * CELL) - sinks) / CELL);
		seed				= uint3(int3(cell));
		const float2 first	= get_random();
		const float2 second	= get_random();
		if (second.y > mist_color.w)
			continue;
		const float turns	= time * (0.4 + first.x) + first.y * 6.28;
		const float3 to		= (cell + 0.5 + (float3(first, second.x) - 0.5) * 0.5 + 0.15 * float3(sin(turns), cos(turns * 0.7), sin(turns * 1.3))) * CELL + sinks - eye;
		const float along	= dot(to, look);
		if (along < 0.25 || along > far)
			continue;
		const float width	= 0.0002 + along * 0.0009;		// not smaller than a pixel
		sum	+= saturate(1.5 - length(to - look * along) / width) * (0.35 + 0.65 * pow(saturate(sin(turns * 1.9)), 4)) * saturate(2 - along);
	}
	return sum > 0 ? sum * get_bright(get_smoke(smoke_light, linear_wrap, place, 1).rgb) * 0.8 : 0;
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
		frame_out[id.xy]	= float4(get_smoked(behind, id.xy, size), 1);
		return;
	}
	const float3 normal		= normalize(surface_in[id.xy].xyz);
	float hemi;
	stuff s					= get_stuff(id.xy, hemi);
	if (s.kind == LEAVES)		// it is autumn in the Zone, whatever the painter of the grass thought
		s.color				= lerp(s.color, dot(s.color, 0.3333) * float3(1.16, 1.02, 0.68), 0.4);

	// what shines in the surface
	const float4 seen		= mirror_in[id.xy].a >= 4 ? 0 : mirror_in[id.xy];	// that is of a glass before it
	const float wet			= max(seen.a - 2, 0);
	const float puddle		= wet > 0 ? 0 : saturate(seen.a - 1);	// above 1 it is a puddle, not the surface itself
	const float is_mirror	= wet > 0 ? get_film(s.kind, albedo[id.xy].a, wet) : puddle > 0 ? 0 : seen.a;
	// earth, stone, wood and cloth soak the water up: they get darker and their colour deeper. On the others it only lies
	const bool is_porous	= s.falloff < 1;
	s.color					= lerp(s.color, is_porous ? 0.6 * pow(s.color, 1.25) : s.color * 0.85, wet);
	s.rough					= get_rough(s, wet);

	float4 lit				= get_bright(light_in[id.xy]);
	if (layer & LAMPS)
		lit	+= lamp_sum[id.xy] * float4(lamp_share[id.xy].rgb, dot(lamp_share[id.xy].rgb, 0.3333));
	if (layer & SUN)
		lit	+= float4(get_bright(sun_color) * pow(saturate(dot(normal, to_sun)), s.falloff * 2), dot(get_bright(sun_color), 0.3333) * get_shine(s, normal, look, to_sun, 0.005))
			* (1 - sun_shadow[id.xy]) * get_sunshine(p);

	// from all around: to the surface, and from where it mirrors
	float3 around, mirrored;
	if (layer & BOUNCE)
	{
		// not from a sky that may be behind the wall
		around		= bounce_in[id.xy].rgb * get_passing(p, s.kind, hemi);
		mirrored	= around * bounce_in[id.xy].a;
	}
	else
	{
		float3 back	= reflect(look, normal);
		back.y		= back.y * 2 - 1;	// fake remapping of hmodel.h
		around		= get_bright(get_small_sky(normal) * hemi + ambient);
		mirrored	= get_bright(get_small_sky(back)) * hemi;
	}
	if (wet <= 0)
		mirrored	= lerp(mirrored, get_bright(seen.rgb), is_mirror);
	const float3 shine		= s.front * lit.rgb / max(dot(lit.rgb, 0.3333), 0.00001) * lit.a * gloss_factor * gloss_factor;
	if (s.kind == POLISHED)		// the room in a tile is much darker than a lamp in it, and would not be seen beside the light on the tile itself
		s.front				= 0.36;
	float3 reflects	= get_reflected(s, dot(-look, normal));
	mirrored		*= reflects;
	if (wet > 0)
	{
		// the water lies even over the grain, and all around is seen in it. It shows as far as there is any: a surface that soaks it up is no mirror, not even aslant
		s.rough		= 0.05;
		s.front		= max(s.front, 0.05);
		const float3 water	= get_reflected(s, dot(-look, normal));
		mirrored	= lerp(mirrored, water * get_bright(seen.rgb), is_mirror);
		reflects	= lerp(reflects, water, is_mirror);
	}
	const float3 drops	= dew > 0 && s.kind == LEAVES && distance < 9 ? get_drops(p, look, distance, around, layer & SUN ? get_bright(sun_color) * (1 - sun_shadow[id.xy]) : 0) : 0;
	float3 color	= sqrt(get_bright(s.color) * (1 - reflects) * (lit.rgb + around) + shine + mirrored + drops);

	if (puddle > 0)
	{
		// the ground is darker under the water
		color	= lerp(color * lerp(1, 0.45, puddle), seen.rgb, get_reflected(-look.y) * puddle);
	}

	if (mist_color.w > 0)
		color	= sqrt(color * color + get_motes((id.xy + 0.5) / size, look, distance));

	// into the fog, and with it into the sky
	const float far		= saturate((distance - fog_near) / (fog_far - fog_near));
	color				= lerp(color, get_fog(look), far) * exposure[uint2(0, 0)];
	frame_out[id.xy]	= float4(get_smoked(lerp(get_pressed(color), behind, far * far), id.xy, size), far * far);
}
