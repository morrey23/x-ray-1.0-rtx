// What a ray finds, and the light there: for the reflected light and for the mirrors.
#include "r5\bounce.h"

static const float	FAR	= 300;

static uint3 seed;
float2 get_random()		// pcg3d
{
	seed	= seed * 1664525u + 1013904223u;
	seed.x	+= seed.y * seed.z;
	seed.y	+= seed.z * seed.x;
	seed.z	+= seed.x * seed.y;
	seed	^= seed >> 16;
	seed.x	+= seed.y * seed.z;
	seed.y	+= seed.z * seed.x;
	seed.z	+= seed.x * seed.y;
	return (seed.xy >> 8) / 16777216.0;
}

// To a side of the surface, the more often the straighter: then every ray counts the same.
float3 get_way(float3 normal)
{
	const float2 random	= get_random();
	const float z		= random.x * 2 - 1;
	float2 around;
	sincos(random.y * 6.2831853, around.y, around.x);
	return normalize(normal * 1.001 + float3(around * sqrt(max(1 - z * z, 0)), z));
}

float3 get_sky_colour(uint index, uint quarters, float3 way)
{
	for (uint i = 0; i < quarters; ++i)
		way.xz	= float2(-way.z, way.x);
	// the box of the sky is two high and stands on the horizon: dxEnvironmentRender.cpp
	const float far		= max(abs(way.x), abs(way.z));
	const float3 place	= way.y <= 2 * far ? float3(way.x, way.y - far, way.z) : float3(way.x * 2, way.y, way.z * 2);
	return skies[NonUniformResourceIndex(index)].SampleLevel(linear_wrap, place, 0).rgb;
}

float3 get_sky(float3 way)
{
	if (way.y <= 0)
		return ground + ambient;
	const float3 color	= sky_color * lerp(get_sky_colour(sky.x, sky.z, way), get_sky_colour(sky.y, sky.w, way), sky_weight);
	return color * color * 1.4 + ambient;	// as hmodel.h does; and what the weather gives to everything comes from there, not from the walls
}

// The sky as it stands behind the level: sky2.ps.
float3 get_view(float3 way)
{
	if (way.y <= 0)
		return fog;
	return sky_view * lerp(get_sky_colour(sky_large.x, sky.z, way), get_sky_colour(sky_large.y, sky.w, way), sky_weight);
}

struct place
{
	float3	position;
	float3	normal;
	float3	albedo;
};

// False if the ray leaves the level. The colour is as blurred as the level of its texture says.
bool find(float3 origin, float3 way, float level, out place found)
{
	RayDesc ray;
	ray.Origin		= origin;
	ray.Direction	= way;
	ray.TMin		= 0.001;
	ray.TMax		= FAR;
	RayQuery<RAY_FLAG_NONE> query;
	query.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, ray);
	while (query.Proceed())
		if (!is_hole(query.CandidateInstanceID() + query.CandidateGeometryIndex(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics()))
			query.CommitNonOpaqueTriangleHit();

	found.position	= origin + way * query.CommittedRayT();
	found.normal	= -way;
	found.albedo	= 0;
	if (query.CommittedStatus() != COMMITTED_TRIANGLE_HIT)
		return false;
	if (query.CommittedInstanceID() >= MODEL)
		found.albedo	= models[min(query.CommittedInstanceID() - MODEL + query.CommittedGeometryIndex(), MAX_MODELS - 1)].rgb;
	else
	{
		const surface s		= surfaces[query.CommittedInstanceID() + query.CommittedGeometryIndex()];
		const int packed	= int(normals[s.first_normal + query.CommittedPrimitiveIndex()]);
		const float2 flat	= float2(packed << 16 >> 16, packed >> 16) / 32767.0;
		float3 normal		= float3(flat, 1 - abs(flat.x) - abs(flat.y));
		if (normal.z < 0)
			normal.xy		= (1 - abs(normal.yx)) * float2(normal.x < 0 ? -1 : 1, normal.y < 0 ? -1 : 1);
		normal				= normalize(mul((float3x3)query.CommittedObjectToWorld3x4(), normal));
		found.normal		= dot(normal, way) > 0 ? -normal : normal;
		found.albedo		= colors[NonUniformResourceIndex(s.color)].SampleLevel(linear_wrap, get_uv(s, query.CommittedPrimitiveIndex(), query.CommittedTriangleBarycentrics()), level).rgb;
	}
	found.position	+= found.normal * 0.01;
	return true;
}

bool is_hidden(float3 origin, float3 way, float length)
{
	return trace(origin, way, length) > 0;
}

// How much of the light goes on in this direction, 1 would be the same to all sides: haze throws most of it forward.
float get_phase(float cosine)
{
	const float g	= 0.5;
	return lerp(1, (1 - g * g) / pow(max(1 + g * g - 2 * g * cosine, 0.01), 1.5), 0.65);
}

// A bulb hangs in the dust of a cellar and shows it; the beam of a headlight goes through the open air.
float get_dust(lamp l)
{
	return clamp(40 / l.core, 1, 12);
}

// What the lamps bring to a place on a surface or, without a normal, in the air, where the eye looks that way. One of them is asked
// whether something stands before it, the brighter it is here, the more often, and stands for all.
float3 get_lamps(float3 position, float3 normal, float3 look)
{
	const bool is_air	= !any(normal);
	float3 chosen	= 0;
	float random	= get_random().x;
	float3 to		= 0;
	float sum		= 0;
	for (uint i = 0; i < lamp_count; ++i)
	{
		const float3 path	= lamps[i].position - position;
		const float squared	= dot(path, path);
		if (squared >= lamps[i].range * lamps[i].range)
			continue;
		const float3 side	= path / sqrt(max(squared, 0.0001));
		const float3 light	= get_beam(lamps[i], side, squared) * (is_air ? get_phase(dot(look, side)) * get_dust(lamps[i]) : saturate(dot(normal, side)));
		const float weight	= dot(light, 0.3333);
		sum	+= weight;
		if (weight <= 0)
			continue;
		const float share	= weight / sum;
		if (random < share)
		{
			chosen	= light / weight;
			to		= path;
			random	/= share;
		}
		else
			random	= (random - share) / (1 - share);
	}
	const float distance	= length(to);
	return sum > 0 && (distance < 0.1 || !is_hidden(position, to / distance, distance - 0.1)) ? chosen * sum : 0;
}

// What the sun and the lamps bring there, each as strong as is said.
float3 get_light(place at, float strong_sun, float strong_lamps)
{
	float3 light	= get_lamps(at.position, at.normal, 0) * strong_lamps;
	const float sun	= dot(at.normal, to_sun);
	if (sun > 0 && any(sun_color > 0) && !is_hidden(at.position, to_sun, 1000))
		light	+= sun_color * sun * strong_sun;
	return light;
}

// All the light around that place, if the last frame saw it: so the light goes on from surface to surface.
bool recall(float3 position, out float3 light)
{
	light	= 0;
	const float4 screen	= mul(m_previous, float4(position, 1));
	const float2 place	= screen.xy / screen.w * float2(0.5, -0.5) + 0.5;
	if (is_fresh || screen.w <= 0 || any(place < 0) || any(place >= 1))
		return false;
	const int2 pixel	= int2(place * extent);
	const float expected	= length(position - eye_previous);
	const float4 before	= history[pixel];
	light	= before.rgb;
	return before.a > 3 && abs(history_distance[pixel] - expected) < 0.05 + expected * 0.02;
}

// What is thrown back from there. The sun is made stronger for that than the eye sees it, lumscale; the lamps less, their light
// goes from wall to wall and does not leave the room.
float3 get_thrown(place at)
{
	return get_light(at, lumscale, 1 + (lumscale - 1) * 0.25) * at.albedo;
}

// The light that comes there from around: known from the last frame, or one more ray brings it, from the sky or from the next surface.
float3 get_around(place at, float level)
{
	float3 around;
	if (recall(at.position, around))
		return around;
	const float3 way	= get_way(at.normal);
	place next;
	return find(at.position, way, level, next) ? get_thrown(next) : get_sky(way);
}
