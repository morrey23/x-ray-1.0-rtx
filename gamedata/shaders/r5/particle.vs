// DX12: a corner of a particle, four of them make one. CForward::AddParticles.
#include "r5\forward.h"

struct corner		// FVF::LIT
{
	float3	position;
	uint	color;
	float2	place;
};
StructuredBuffer<corner>	corners		: register(t0);

[RootSignature(ROOT)]
particle_point main(uint number : SV_VertexID)
{
	static const uint	ORDER[6]	= { 0, 1, 2, 3, 2, 1 };		// of QuadIB
	static const float	HANDS_DEPTH	= 0.02;		// CRender::rmNear
	const corner c		= corners[first + number / 6 * 4 + ORDER[number % 6]];
	particle_point o;
	o.position	= mul((mode & IN_HANDS) ? m_hands_project : m_view_project, float4(c.position, 1));
	o.distance	= o.position.z;
	if (mode & IN_HANDS)
		o.position.z	*= HANDS_DEPTH;
	o.place		= c.place;
	o.color		= unpack_color(c.color);
	return o;
}
