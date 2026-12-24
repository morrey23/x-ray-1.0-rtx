// DX12: a corner of the level, as deffer_base_bump.vs and deffer_base_flat.vs have it. TREE, TREE_HOLES: of a tree, as deffer_tree_*.vs.
// GRASS: of a tuft, as deffer_detail_*_flat.vs.
#include "r5\deferred.h"

ByteAddressBuffer	corners		: register(t0);

struct tuft						// CDetailManager::STuft
{
	float4	to_world[3];
	float4	light;
};
StructuredBuffer<tuft>	tufts	: register(t1);

float4 unpack_color(uint color)		// D3DCOLOR
{
	return float4((color >> 16) & 255, (color >> 8) & 255, color & 255, color >> 24) / 255.0;
}

float2 load_place(uint at)			// two signed shorts
{
	const uint both	= corners.Load(at);
	return float2(int(both << 16) >> 16, int(both) >> 16);
}

float calc_cyclic(float x)		// common_functions.h
{
	const float moment	= frac(x) * sqrt(2.0) - sqrt(0.5);
	return moment * moment * 4 - 1;
}

[RootSignature(ROOT)]
surface_point main(uint number : SV_VertexID, uint copy : SV_InstanceID)
{
	const uint at		= first + number * stride;
	float3 p			= asfloat(corners.Load3(at));
#ifdef GRASS
	const tuft t		= tufts[first_tuft + copy];
	const float3 blade	= asfloat(corners.Load3(at + place_offset));		// the texture, and how high it is on it
	p	= float3(dot(t.to_world[0], float4(p, 1)), dot(t.to_world[1], float4(p, 1)), dot(t.to_world[2], float4(p, 1)));
	const float3 root	= float3(t.to_world[0].w, t.to_world[1].w, t.to_world[2].w);
	if (mode & SWAYS)
		p.xz	+= tuft_wind * (p.y - root.y) * calc_cyclic(tuft_wave.w + dot(p, tuft_wave.xyz)) * blade.z;
	const float3 n		= mul((float3x3)m_view, normalize(p - root + float3(0, 0.75, 0)));		// a tuft is lit as a hill is
	surface_point o;
	o.place			= blade.xy;
	o.light_place	= 0;
	o.to_eye		= float4(mul(m_view, float4(p, 1)).xyz, t.light.w);
	o.right			= float3(0, 0, n.x);
	o.up			= float3(0, 0, n.y);
	o.ahead			= float3(0, 0, n.z);
	o.position		= mul(m_view_project, float4(p, 1));
	return o;
#else
	const uint3 colors	= corners.Load3(at + 12);
	const float4 normal	= unpack_color(colors.x), tangent = unpack_color(colors.y), binormal = unpack_color(colors.z);
	surface_point o;
#if defined(TREE) || defined(TREE_HOLES)
	static const float	QUANT	= 1 / 2048.0;	// FTreeVisual_quant
	p	= float3(dot(to_world[0], float4(p, 1)), dot(to_world[1], float4(p, 1)), dot(to_world[2], float4(p, 1)));
	if (mode & SWAYS)
	{
		// the leaves tremble, all of the tree leans
		const float above	= max(p.y - ground, 0);
		p.xz	+= wind * calc_cyclic(wave.w + dot(p, wave.xyz)) * above * load_place(at + place_offset + 4).x * QUANT + lean * above;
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
#endif
}
