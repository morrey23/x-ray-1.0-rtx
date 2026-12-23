// What a ray finds, and the light there: for the reflected light and for the mirrors.
#include "bounce.hlsli"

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
		return ground;
	const float3 color	= sky_color * lerp(get_sky_colour(sky.x, sky.z, way), get_sky_colour(sky.y, sky.w, way), sky_weight);
	return color * color;	// as hmodel.h does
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

// What the sun and one of the lamps bring there.
float3 get_light(place at)
{
	float3 light	= 0;
	const float sun	= dot(at.normal, to_sun);
	if (sun > 0 && any(sun_color > 0) && !is_hidden(at.position, to_sun, 1000))
		light	+= sun_color * sun;
	if (lamp_count > 0)
	{
		const lamp l	= lamps[min(uint(get_random().x * lamp_count), lamp_count - 1)];
		float3 way		= l.position - at.position;
		const float distance	= length(way);
		way				/= distance;
		const float falling	= dot(at.normal, way) * saturate(1 - distance * distance / (l.range * l.range));
		if (falling > 0 && dot(-way, l.axis) >= l.cone && !is_hidden(at.position, way, distance - 0.1))
			light		+= l.color * falling * lamp_count;
	}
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

