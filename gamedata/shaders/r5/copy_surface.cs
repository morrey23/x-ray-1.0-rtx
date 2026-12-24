// DX11: the depth buffer cannot be shared with DX12, a plain texture can. The normals go along, and how much a surface shines.
Texture2D<float>	depth			: register(t0);
Texture2D<float4>	position		: register(t1);	// $user$position: the normal is packed into x and y
Texture2D<float4>	color			: register(t2);	// $user$albedo: the gloss is in w
RWTexture2D<float>	depth_copy		: register(u0);
RWTexture2D<float4>	surface_copy	: register(u1);	// in w the gloss, and 2 more if the surface is polished

cbuffer params : register(b0)
{
	float4	to_world[3];	// rows, from the view
};

// gbuf_unpack_normal in common_functions.h
float3 get_normal(float2 packed)
{
	float3 normal;
	normal.z	= packed.x;
	normal.x	= 2 * abs(packed.y) - 1;
	normal.y	= (packed.y < 0 ? -1 : 1) * sqrt(abs(1 - normal.x * normal.x - normal.z * normal.z));
	return normal;
}

// The last material, CTextureDescrMngr::POLISHED; the bits are those of unpack in surface.h
bool is_polished(float both)
{
	const uint bits	= asuint(both);
	return ((bits >> 21) & 15) == 15 && (bits & 0x80000000);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	depth_copy[id.xy]	= depth[id.xy];
	const float4 packed	= position[id.xy];
	const float3 normal	= get_normal(packed.xy);
	surface_copy[id.xy]	= float4(dot(to_world[0].xyz, normal), dot(to_world[1].xyz, normal), dot(to_world[2].xyz, normal), color[id.xy].w + (is_polished(packed.w) ? 2 : 0));
}
