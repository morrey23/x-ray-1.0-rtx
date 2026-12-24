// DX12: a corner of the level, as deffer_base_bump.vs and deffer_base_flat.vs have it.
#include "r5\deferred.h"

ByteAddressBuffer	corners		: register(t0);

float4 unpack_color(uint color)		// D3DCOLOR
{
	return float4((color >> 16) & 255, (color >> 8) & 255, color & 255, color >> 24) / 255.0;
}

float2 load_place(uint at)			// two signed shorts
{
	const uint both	= corners.Load(at);
	return float2(int(both << 16) >> 16, int(both) >> 16);
}

[RootSignature(ROOT)]
surface_point main(uint number : SV_VertexID)
{
	const uint at		= first + number * stride;
	const float3 p		= asfloat(corners.Load3(at));
	const uint3 colors	= corners.Load3(at + 12);
	const float4 normal	= unpack_color(colors.x), tangent = unpack_color(colors.y), binormal = unpack_color(colors.z);
	surface_point o;
	o.position		= mul(m_view_project, float4(p, 1));
	o.to_eye		= float4(mul(m_view, float4(p, 1)).xyz, normal.w);
	o.place			= (load_place(at + place_offset) + float2(tangent.w, binormal.w)) * (32.0 / 32768.0);
	o.light_place	= (mode & LIGHT_MAP) ? load_place(at + light_offset) / 32768.0 : 0;
	const float3 n	= normal.xyz * 2 - 1, t = tangent.xyz * 2 - 1, b = binormal.xyz * 2 - 1;
	const float3x3 to_view	= mul((float3x3)m_view, float3x3(t.x, b.x, n.x, t.y, b.y, n.y, t.z, b.z, n.z));
	o.right			= to_view[0];
	o.up			= to_view[1];
	o.ahead			= to_view[2];
	return o;
}
