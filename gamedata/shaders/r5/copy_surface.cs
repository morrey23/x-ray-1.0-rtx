// DX11: the depth buffer cannot be shared with DX12, a plain texture can. The normals go along, and how rough a surface is.
Texture2D<float>	depth			: register(t0);
Texture2D<float4>	position		: register(t1);	// $user$position: the normal is packed into x and y
Texture2D<float4>	color			: register(t2);	// $user$albedo: the gloss is in w
RWTexture2D<float>	depth_copy		: register(u0);
RWTexture2D<float4>	surface_copy	: register(u1);	// in w how rough it is, and 2 more if the surface is polished

cbuffer params : register(b0)
{
	float4	to_world[3];	// rows, from the view
};

#include "r5\surface.h"

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	depth_copy[id.xy]	= depth[id.xy];
	const float4 packed	= position[id.xy];
	const float3 normal	= unpack_normal(packed.xy);
	float hemi;
	uint kind;
	unpack(packed.w, hemi, kind);
	const float rough	= get_rough(get_stuff(kind, color[id.xy]), normal, unpack_normal(position[id.xy + uint2(1, 0)].xy), unpack_normal(position[id.xy + uint2(0, 1)].xy));
	surface_copy[id.xy]	= float4(dot(to_world[0].xyz, normal), dot(to_world[1].xyz, normal), dot(to_world[2].xyz, normal), rough + (kind == POLISHED ? 2 : 0));
}
