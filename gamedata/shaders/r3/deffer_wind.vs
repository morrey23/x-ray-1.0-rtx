#include "common.h"

// dxWindRender: the normal is in the colour, and in alpha how much of the sky is seen
v2p_flat main ( v_TL I )
{
	v2p_flat	O = (v2p_flat)0;
	float4	C	= I.Color.bgra;
	float4	pos	= float4( I.P.xyz, 1 );

	O.hpos		= mul( m_VP, pos );
	O.N			= mul( (float3x3)m_V, normalize( C.rgb*2 - 1 ) );
	O.position	= float4( mul( m_V, pos ).xyz, C.a );
	O.tcdh.xy	= I.Tex0;

	return O;
}
