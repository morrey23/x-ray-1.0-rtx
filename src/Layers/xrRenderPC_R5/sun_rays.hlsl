// DX12: one ray to the sun from every pixel of the frame.
#define ROOT "RootConstants(num32BitConstants=24, b0), SRV(t0), DescriptorTable(SRV(t1), UAV(u0))"

cbuffer params : register(b0)
{
	float4x4	m_unproject;	// from the screen to the world; the engine's row vectors arrive here transposed
	float3		to_sun;
	float		ray_length;
	float3		eye;
	float		unused;
};

RaytracingAccelerationStructure	scene	: register(t0);
Texture2D<float>				depth	: register(t1);
RWTexture2D<unorm float>		shadow	: register(u0);

float3 get_position(int2 pixel, float2 size)
{
	pixel		= clamp(pixel, int2(0, 0), int2(size) - 1);
	float2 uv	= (pixel + 0.5) / size;
	float4 p	= mul(m_unproject, float4(uv.x * 2 - 1, 1 - uv.y * 2, depth[pixel], 1));
	return p.xyz / p.w;
}

// The side the neighbour is on that lies on the same surface: the nearer one in depth.
float3 get_slope(float3 p, int2 pixel, int2 step, float2 size)
{
	float3 a	= get_position(pixel + step, size) - p;
	float3 b	= p - get_position(pixel - step, size);
	return (any(a) && dot(a, a) < dot(b, b)) || !any(b) ? a : b;
}

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	float2 size;
	depth.GetDimensions(size.x, size.y);
	if (any(id.xy >= uint2(size)))
		return;
	if (depth[id.xy] >= 1)	// sky
	{
		shadow[id.xy] = 0;
		return;
	}

	float3 p		= get_position(id.xy, size);
	float3 normal	= cross(get_slope(p, id.xy, int2(1, 0), size), get_slope(p, id.xy, int2(0, 1), size));
	float3 to_eye	= eye - p;
	normal			= normalize(normal) * (dot(normal, to_eye) < 0 ? -1 : 1);

	// step off the surface, the further the more: the depth gets coarser with distance
	float distance	= length(to_eye);
	RayDesc ray;
	ray.Origin		= p + normal * (0.01 + distance * 0.0005);
	ray.Direction	= to_sun;
	ray.TMin		= 0.001;
	ray.TMax		= ray_length;

	RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_FORCE_OPAQUE> query;
	query.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, ray);
	query.Proceed();
	shadow[id.xy]	= query.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1 : 0;
}
