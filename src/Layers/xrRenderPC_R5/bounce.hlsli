// What the passes of the reflected light share. They work on every second pixel both ways, only the last one brings it to all.
#include "rays.hlsli"

struct lamp	// CRayTracer::SLamp
{
	float3	position;
	float	range;
	float3	color;
	float	cone;	// cosine of the angle around the axis, -1 for all sides
	float3	axis;
	float	unused;
};
static const uint	MAX_LAMPS	= 32;
static const uint	MAX_MODELS	= 256;

cbuffer bounce : register(b1)	// CRayTracer::SBounce
{
	float4x4	m_previous;		// from the world to the screen of the last frame
	float3		eye_previous;
	uint		frame;
	float3		to_sun;
	uint		lamp_count;
	float3		sun_color;
	float		sky_weight;		// how much of the second sky there is
	float3		sky_color;
	uint		is_fresh;		// there is no last frame
	float3		ground;			// what a ray sees that misses all and goes down
	float		lumscale;		// of what surfaces give back
	uint4		sky;			// which two of skies, and how many quarters each is turned
	float3		fog;			// what is far away turns into
	float		fog_near;
	float3		ambient;		// that is everywhere
	float		fog_far;
	lamp		lamps[MAX_LAMPS];
	float4		models[MAX_MODELS];	// mean colours, the InstanceID after MODEL and the index of the geometry together say which
};

Texture2D<float4>		bounce_a			: register(t7);		// light that comes to a surface; how many frames it was gathered
Texture2D<float4>		bounce_b			: register(t8);
Texture2D<float4>		history				: register(t9);		// the same of the last frame
Texture2D<float>		history_distance	: register(t10);	// from the eye
Texture2D<float4>		surface_in			: register(t11);	// of every pixel: its normal with the bumps, and how much it shines
Texture2D<float4>		mirror				: register(t12);	// what is seen in it; how much of a mirror it is
Texture2D<float4>		mirror_history		: register(t13);	// the same of the last frame; distance from the eye
RWTexture2D<float4>		bounce_a_out		: register(u4);
RWTexture2D<float4>		bounce_b_out		: register(u5);
RWTexture2D<float4>		history_out			: register(u6);
RWTexture2D<float>		history_distance_out	: register(u7);
RWTexture2D<float4>		bounce_out			: register(u8);		// of the whole frame, for DX11
RWTexture2D<float4>		mirror_out			: register(u9);
RWTexture2D<float4>		mirror_history_out	: register(u10);
RWTexture2D<float4>		mirror_shared_out	: register(u11);	// for DX11
TextureCube<float4>		skies[]				: register(t0, space2);
Texture2D<float4>		colors[]			: register(t0, space3);

int2 get_pixel(uint2 id)
{
	return int2(id) * 2;
}

// Leaves, twigs, grass: the neighbours lie on other surfaces, a normal means nothing here.
bool is_rough(float3 p, float3 normal, int2 pixel, float2 size)
{
	const float thickness	= 0.03 + pixel_size * length(eye - p) * 2;
	uint off	= 0;
	for (int i = 0; i < 4; ++i)
	{
		const int2 step	= i < 2 ? int2(i * 2 - 1, 0) : int2(0, i * 2 - 5);
		off	+= abs(dot(get_position(pixel + step, size) - p, normal)) > thickness;
	}
	return off > 1;
}

// How much the light at another place says about this one: all if it is on the same surface; around leaves, if it is near.
float get_likeness(float3 way, float3 normal, bool rough, float thickness)
{
	return saturate(1 - (rough ? length(way) / (0.8 + thickness * 2) : abs(dot(way, normal)) / thickness));
}
