// DX12: a corner of the level, as deffer_base_bump.vs and deffer_base_flat.vs have it. TREE, TREE_HOLES: of a tree, as deffer_tree_*.vs.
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
	float3 p			= asfloat(corners.Load3(at));
	const uint3 colors	= corners.Load3(at + 12);
	const float4 normal	= unpack_color(colors.x), tangent = unpack_color(colors.y), binormal = unpack_color(colors.z);
	surface_point o;
#if defined(TREE) || defined(TREE_HOLES)
	static const float	QUANT	= 1 / 2048.0;	// FTreeVisual_quant
	p	= float3(dot(to_world[0], float4(p, 1)), dot(to_world[1], float4(p, 1)), dot(to_world[2], float4(p, 1)));
	if (mode & SWAYS)
	{
		// the leaves tremble, all of the tree leans
		const float moment	= frac(wave.w + dot(p, wave.xyz)) * sqrt(2.0) - sqrt(0.5);	// calc_cyclic
		const float above	= max(p.y - ground, 0);
		p.xz	+= wind * (moment * moment * 4 - 1) * above * load_place(at + place_offset + 4).x * QUANT + lean * above;
	}
	o.place			= load_place(at + place_offset) * QUANT;
	const float sky	= normal.w * hemi.x + hemi.y;
	const float3x3 turned	= mul((float3x3)m_view, float3x3(to_world[0].xyz, to_world[1].xyz, to_world[2].xyz));
#else
	o.place			= (load_place(at + place_offset) + float2(tangent.w, binormal.w)) * (32.0 / 32768.0);
	const float sky	= normal.w;
	const float3x3 turned	= (float3x3)m_view;
#endif
	o.position		= mul(m_view_project, float4(p, 1));
	o.to_eye		= float4(mul(m_view, float4(p, 1)).xyz, sky);
	o.light_place	= (mode & LIGHT_MAP) ? load_place(at + light_offset) / 32768.0 : 0;
	const float3 n	= normal.xyz * 2 - 1, t = tangent.xyz * 2 - 1, b = binormal.xyz * 2 - 1;
	const float3x3 to_view	= mul(turned, float3x3(t.x, b.x, n.x, t.y, b.y, n.y, t.z, b.z, n.z));
	o.right			= to_view[0];
	o.up			= to_view[1];
	o.ahead			= to_view[2];
	return o;
}
