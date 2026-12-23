// What the passes of CRayTracer share: the bindings and the way back from the depth to the world.
#define ROOT "RootConstants(num32BitConstants=28, b0), SRV(t0), SRV(t4), SRV(t5), " \
	"DescriptorTable(SRV(t1, numDescriptors=3, flags=DATA_VOLATILE), UAV(u0, numDescriptors=3)), " \
	"DescriptorTable(SRV(t0, space=1, numDescriptors=unbounded, flags=DESCRIPTORS_VOLATILE)), " \
	"StaticSampler(s0, filter=FILTER_MIN_MAG_LINEAR_MIP_POINT)"

cbuffer params : register(b0)
{
	float4x4	m_unproject;	// from the screen to the world; the engine's row vectors arrive here transposed
	float3		to_sun;
	float		ray_length;
	float3		eye;
	float		sun_size;		// tangent of the sun's angular radius, 0 is a point
	float		pixel_size;		// of a pixel in the world, one metre away from the eye
	float3		unused;
};

RaytracingAccelerationStructure	scene		: register(t0);
Texture2D<float>				depth		: register(t1);
Texture2D<float2>				raw			: register(t2);	// share of the sun that is hidden, distance to what hides it
Texture2D<float2>				smooth		: register(t3);	// the same after the first pass of the filter
RWTexture2D<float2>				raw_out		: register(u0);
RWTexture2D<float2>				smooth_out	: register(u1);
RWTexture2D<unorm float>		shadow_out	: register(u2);

// A mesh with holes, for example leaves: CRayTracer::SCutout
struct cutout
{
	uint	first_uv;	// three for every triangle
	uint	texture;
	float	uv_scale;
	uint	unused;
};
StructuredBuffer<uint>			uvs			: register(t4);	// two signed shorts
StructuredBuffer<cutout>		cutouts		: register(t5);
Texture2D<float>				alphas[]	: register(t0, space1);
SamplerState					linear_wrap	: register(s0);

float2 get_size()
{
	float2 size;
	depth.GetDimensions(size.x, size.y);
	return size;
}

float3 get_position(int2 pixel, float2 size)
{
	pixel		= clamp(pixel, int2(0, 0), int2(size) - 1);
	float2 uv	= (pixel + 0.5) / size;
	float4 p	= mul(m_unproject, float4(uv.x * 2 - 1, 1 - uv.y * 2, depth[pixel], 1));
	return p.xyz / p.w;
}

// Along the surface: of the two neighbours the nearer one, it lies on the same surface.
float3 get_slope(float3 p, int2 pixel, int2 step, float2 size)
{
	float3 a	= get_position(pixel + step, size) - p;
	float3 b	= p - get_position(pixel - step, size);
	return (any(a) && dot(a, a) < dot(b, b)) || !any(b) ? a : b;
}

// Of the surface itself, not of its bump map; towards the eye.
float3 get_normal(float3 p, int2 pixel, float2 size)
{
	float3 normal	= normalize(cross(get_slope(p, pixel, int2(1, 0), size), get_slope(p, pixel, int2(0, 1), size)));
	return dot(normal, eye - p) < 0 ? -normal : normal;
}

// Interleaved gradient noise: neighbouring pixels get values far from each other, a small filter averages them well.
float get_noise(float2 pixel)
{
	return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715))));
}
