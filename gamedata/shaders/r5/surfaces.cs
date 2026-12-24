// DX12: the normals of the surfaces in the world, and how much they shine: what copy_surface.cs does if DX11 has drawn some of them.
#include "r5\bounce.h"
#include "r5\surface.h"

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= uint2(get_size())))
		return;
	const float3 right	= normalize(get_way_from_eye(float2(1, 0.5), 0.5) - get_way_from_eye(float2(0, 0.5), 0.5));
	const float3 up		= normalize(get_way_from_eye(float2(0.5, 0), 0.5) - get_way_from_eye(float2(0.5, 1), 0.5));
	const float4 packed	= position_in[id.xy];
	const float3 normal	= unpack_normal(packed.xy);
	surface_out[id.xy]	= float4(right * normal.x + up * normal.y + cross(right, up) * normal.z, albedo[id.xy].w + (is_polished(packed.w) ? 2 : 0));	// in w as surface_in
}
